#include "dsh.h"
#include "dsh_lex.h"
#include "dsh_parse.h"
#include "text.h"
#include "dsh_heap.h"


#define DSH_REC_WORDS (DSH_S6_MAX_WORDS + 1U)
#define DSH_RUN_WORDS 192U

#define DSH_JOB_STATUS_MASK      0377UL
#define DSH_JOB_STATE_SHIFT      8U
#define DSH_JOB_STATE_MASK       03UL
#define DSH_JOB_TTY_SHIFT       10U
#define DSH_JOB_TTY_MASK         017UL
#define DSH_JOB_TTY_NONE         017U
#define DSH_JOB_SERIAL_SHIFT    14U
#define DSH_JOB_SERIAL_MASK 0777777UL

#define DSH_JOB_RUNNING           0U
#define DSH_JOB_STOPPED           1U
#define DSH_JOB_DONE              2U

static kword_t dsh_run_block[DSH_RUN_WORDS];
/* Path syscalls and RUN consume their input synchronously. A path record
 * is never live while constructing the RUN request (path is an s6 value). */
#define dsh_path_record dsh_run_block
/* AST memory is acquired for the actual parse, not charged to every shell
 * process at EXEC time.  Nested evaluation retains its own live arena. */
static unsigned int dsh_nodes_active;
static struct dsh_script *dsh_script_workspace;

struct dsh_function_store {
        unsigned int used;
        struct dsh_s6 name;
        struct dsh_node *nodes;
        unsigned int root;
        unsigned int used_nodes;
};

static struct dsh_function_store dsh_functions[DSH_MAX_FUNCS];
/* Function definitions are optional: no persistent AST before first DEF. */
static unsigned int dsh_function_nodes_used;

static int dsh_s6_same(const struct dsh_s6 *a, const struct dsh_s6 *b);
static int dsh_s6_from_text(struct dsh_s6 *s, const char *text);
static int dsh_wild_match(const struct dsh_s6 *value,
    const struct dsh_s6 *pattern, const struct dsh_mask *quote_mask);
static int dsh_job_store(struct dsh_state *st, unsigned int pgrp,
    unsigned int last_pid, unsigned int remaining, unsigned int status,
    unsigned int state, unsigned int tty_mode, const struct dsh_s6 *command);
static int dsh_builtin_jobs(struct dsh_state *st, unsigned int argc,
    struct dsh_s6 *argv);
static int dsh_builtin_wait(struct dsh_state *st, unsigned int argc,
    struct dsh_s6 *argv);
static int dsh_builtin_fg(struct dsh_state *st, unsigned int argc,
    struct dsh_s6 *argv);
static int dsh_builtin_bg(struct dsh_state *st, unsigned int argc,
    struct dsh_s6 *argv);
static int dsh_exec_node(struct dsh_state *st,
    const struct dsh_node *nodes, unsigned int node);

static const struct dsh_function_store *
dsh_find_function(const struct dsh_s6 *name)
{
        unsigned int i;

        for (i = 0U; i < DSH_MAX_FUNCS; ++i)
                if (dsh_functions[i].used &&
                    dsh_s6_same(&dsh_functions[i].name, name))
                        return &dsh_functions[i];
        return 0;
}

/* A function owns one allocation: nodes followed by their pointer
 * indices and actual-length packed records. Preflight and copy share
 * the exact same traversal and size computation. */
static struct dsh_node *
dsh_ast_alloc(unsigned int nodes, unsigned int words)
{
        return (struct dsh_node *)dsh_heap_alloc(nodes *
            (sizeof(struct dsh_node) / sizeof(kword_t)) + words);
}

static int
dsh_walk_function_node(struct dsh_node *dst, kword_t *args,
    unsigned int *usedp, unsigned int *wordp, const struct dsh_node *src,
    unsigned int index, unsigned int *out)
{
        unsigned int here, i, start;
        kword_t *record;
        const struct dsh_node *n;
        int rc;

        if (index == DSH_NONE || index >= DSH_PARSE_MAX_NODES ||
            *usedp >= DSH_FUNC_MAX_NODES)
                return DSH_E_OVERFLOW;
        here = (*usedp)++;
        n = &src[index];
        start = *wordp;
        *wordp += n->argc;
        if (dst != 0) {
                dst[here] = *n;
                dst[here].args = (dsh_record *)(args + start);
        }
        for (i = 0U; i < n->argc; ++i) {
                record = dst != 0 ? args + *wordp : 0;
                if (dst != 0)
                        dst[here].args[i] = record;
                *wordp += dsh_record_copy(n->args[i], record);
        }
        for (i = 0U; i < 2U; ++i) {
                if (n->redir[i] == 0)
                        continue;
                record = dst != 0 ? args + *wordp : 0;
                if (dst != 0)
                        dst[here].redir[i] = record;
                *wordp += dsh_record_copy(n->redir[i], record);
        }
        if (n->left != DSH_NONE) {
                rc = dsh_walk_function_node(dst, args, usedp, wordp, src,
                    n->left, dst != 0 ? &dst[here].left : 0);
                if (rc != DSH_OK)
                        return rc;
        }
        if (n->right != DSH_NONE) {
                rc = dsh_walk_function_node(dst, args, usedp, wordp, src,
                    n->right, dst != 0 ? &dst[here].right : 0);
                if (rc != DSH_OK)
                        return rc;
        }
        if (n->extra != DSH_NONE) {
                rc = dsh_walk_function_node(dst, args, usedp, wordp, src,
                    n->extra, dst != 0 ? &dst[here].extra : 0);
                if (rc != DSH_OK)
                        return rc;
        }
        if (out != 0)
                *out = here;
        return DSH_OK;
}

static int
dsh_define_function(struct dsh_state *st, const struct dsh_node *nodes,
    const struct dsh_node *n)
{
        struct dsh_node *body;
        struct dsh_s6 name;
        unsigned int needed, args, used, copied, root;
        unsigned int old_count;
        unsigned int i;
        unsigned int slot;
        int found;
        int rc;

        if (n->argc == 0U || n->left == DSH_NONE)
                return DSH_ERROR;
        (void)dsh_s6_from_counted(&name, n->args[0]);
        found = 0;
        old_count = 0U;
        slot = 0U;
        for (i = 0U; i < DSH_MAX_FUNCS; ++i)
                if (dsh_functions[i].used &&
                    dsh_s6_same(&dsh_functions[i].name, &name)) {
                        slot = i;
                        found = 1;
                        old_count = dsh_functions[i].used_nodes;
                        break;
                }
        needed = args = 0U;
        if (dsh_walk_function_node(0, 0, &needed, &args, nodes,
            n->left, 0) != DSH_OK ||
            dsh_function_nodes_used - old_count + needed >
            DSH_FUNC_MAX_NODES)
                return DSH_ERROR;
        if (found && st->call_depth != 0U)
                return DSH_ERROR;
        if (!found)
                for (i = 0U; i < DSH_MAX_FUNCS; ++i)
                        if (!dsh_functions[i].used) {
                                slot = i;
                                found = 1;
                                break;
                        }
        if (!found)
                return DSH_ERROR;
        body = dsh_ast_alloc(needed, args);
        if (body == 0)
                return DSH_ERROR;
        used = copied = 0U;
        rc = dsh_walk_function_node(body,
            (kword_t *)(body + needed), &used, &copied,
            nodes, n->left, &root);
        if (rc != DSH_OK) {
                dsh_heap_free((kword_t *)body);
                return DSH_ERROR;
        }
        if (old_count != 0U)
                dsh_heap_free((kword_t *)dsh_functions[slot].nodes);
        dsh_functions[slot].name = name;
        dsh_functions[slot].nodes = body;
        dsh_functions[slot].root = root;
        dsh_functions[slot].used_nodes = used;
        dsh_functions[slot].used = 1U;
        dsh_function_nodes_used = dsh_function_nodes_used - old_count + used;
        return 0;
}

static int
dsh_exec_function(struct dsh_state *st, const struct dsh_function_store *fn,
    unsigned int argc, kword_t **argv, const struct dsh_s6 *name)
{
        const struct dsh_s6 *saved_args, *saved_arg0;
        kword_t **saved_counted;
        unsigned int saved_argc;
        int status;

        if (st->call_depth >= DSH_FUNC_MAX_CALLS || argc == 0U)
                return DSH_ERROR;
        saved_argc = st->argc;
        saved_args = st->args;
        saved_counted = st->counted_args;
        saved_arg0 = st->arg0;
        /* The caller owns argv until evaluation returns. SHIFT changes
         * only this view, never the outer argument records. */
        st->arg0 = name;
        st->args = 0;
        st->counted_args = argv + 1U;
        st->argc = argc - 1U;
        ++st->call_depth;
        st->return_requested = 0U;
        st->return_status = 0U;
        status = dsh_exec_node(st, fn->nodes, fn->root);
        if (st->return_requested) {
                status = (int)st->return_status;
                st->return_requested = 0U;
        }
        --st->call_depth;
        st->args = saved_args;
        st->counted_args = saved_counted;
        st->arg0 = saved_arg0;
        st->argc = saved_argc;
        return status;
}

static int
dsh_copy_range(struct dsh_s6 *dst, const struct dsh_s6 *src,
    unsigned int first, unsigned int last)
{
        unsigned int i;

        dsh_s6_clear(dst);
        for (i = first; i < last; ++i)
                if (dsh_s6_append(dst, dsh_s6_get(src, i)) != 0)
                        return -1;
        return 0;
}

static int
dsh_find_equal(const struct dsh_s6 *s)
{
        unsigned int i;

        for (i = 0U; i < s->len; ++i)
                if (dsh_s6_get(s, i) == '=')
                        return (int)i;
        return -1;
}

/* SET, EXPORT, ALIAS and bare assignments use the same split.
 * Callers retain their own policy for empty names and missing '='. */
static int
dsh_split_assignment(const struct dsh_s6 *word, unsigned int eq,
    struct dsh_s6 *name, struct dsh_s6 *value)
{
        if (dsh_copy_range(name, word, 0U, eq) != 0 ||
            dsh_copy_range(value, word, eq + 1U, word->len) != 0)
                return -1;
        return 0;
}

static int
dsh_parse_octal(const struct dsh_s6 *s, unsigned int *vp)
{
        unsigned int i;
        unsigned int v;
        int ch;

        if (s->len == 0U || s->len > 3U)
                return -1;
        v = 0U;
        for (i = 0U; i < s->len; ++i) {
                ch = dsh_s6_get(s, i);
                if (ch < '0' || ch > '7')
                        return -1;
                v = (v << 3) | (unsigned int)(ch - '0');
        }
        *vp = v;
        return 0;
}

static int
dsh_parse_uint(const struct dsh_s6 *s, unsigned int *vp)
{
        unsigned int i;
        unsigned int v;
        int ch;

        if (s->len == 0U)
                return -1;
        v = 0U;
        for (i = 0U; i < s->len; ++i) {
                ch = dsh_s6_get(s, i);
                if (ch < '0' || ch > '9')
                        return -1;
                if (v > 077777U)
                        return -1;
                v = v * 10U + (unsigned int)(ch - '0');
        }
        *vp = v;
        return 0;
}

static int
dsh_builtin_source(struct dsh_state *st, unsigned int argc,
    const struct dsh_s6 *path, kword_t **argv)
{
        const struct dsh_s6 *saved_args;
        kword_t **saved_counted;
        unsigned int savedc;
        int rc;

        if (argc < 2U)
                return 2;
        savedc = st->argc;
        saved_args = st->args;
        saved_counted = st->counted_args;
        /* Without explicit arguments, inherit the caller's view. In
         * either case the caller's complete view is restored on return. */
        if (argc > 2U) {
                st->args = 0;
                st->counted_args = argv + 2U;
                st->argc = argc - 2U;
        }
        rc = dsh_execute_file(st, path);
        st->args = saved_args;
        st->counted_args = saved_counted;
        st->argc = savedc;
        return rc;
}

/* Keep stable slot indices for listing and replacement. */
static unsigned int
dsh_alias_find(const struct dsh_state *st, const struct dsh_s6 *name)
{
        unsigned int i;

        for (i = 0U; i < DSH_MAX_ALIASES; ++i)
                if (st->aliases[i] != 0 &&
                    dsh_s6_same(&st->aliases[i]->name, name))
                        break;
        return i;
}

/* One authoritative builtin-name table, shared by ordinary execution
 * and the pipeline-child admission check. The enum follows table order. */
enum dsh_builtin_id {
        DSH_BI_NONE = -1,
        DSH_BI_EXIT,
        DSH_BI_CD,
        DSH_BI_SET,
        DSH_BI_UNSET,
        DSH_BI_EXPORT,
        DSH_BI_UMASK,
        DSH_BI_SHIFT,
        DSH_BI_READ,
        DSH_BI_SOURCE,
        DSH_BI_DOT,
        DSH_BI_RETURN,
        DSH_BI_JOBS,
        DSH_BI_WAIT,
        DSH_BI_FG,
        DSH_BI_BG,
        DSH_BI_ALIAS,
        DSH_BI_UNALIAS
};

static int
dsh_builtin_id(const struct dsh_s6 *name)
{
        static const char *const names[] = {
                "EXIT",
                "CD",
                "SET",
                "UNSET",
                "EXPORT",
                "UMASK",
                "SHIFT",
                "READ",
                "SOURCE",
                ".",
                "RETURN",
                "JOBS",
                "WAIT",
                "FG",
                "BG",
                "ALIAS",
                "UNALIAS",
        };
        unsigned int i;

        for (i = 0U; i < sizeof(names) / sizeof(names[0]); ++i)
                if (dsh_s6_eq_text(name, names[i]))
                        return (int)i;
        return DSH_BI_NONE;
}

static int
dsh_builtin(struct dsh_state *st, unsigned int argc, struct dsh_s6 *argv,
    int builtin, kword_t **counted)
{
        struct dsh_s6 name;
        struct dsh_s6 value;
        const struct dsh_s6 *v;
        unsigned int i;
        unsigned int mask;
        unsigned int code;
        int eq;

        if (builtin == DSH_BI_EXIT) {
                if (argc > 2U)
                        return 2;
                code = st->status;
                if (argc == 2U && dsh_parse_uint(&argv[1], &code) != 0)
                        return 2;
                st->exit_requested = 1U;
                st->exit_status = code & 0377U;
                return 0;
        }
        if (builtin == DSH_BI_CD) {
                if (argc != 2U || dsh_s6_pack(&argv[1], dsh_path_record,
                    U_PATH_WORDS) != 0 || dsys_chdir(dsh_path_record) != 0)
                        return 1;
                return 0;
        }
        if (builtin == DSH_BI_SET) {
                int listed;

                if (argc == 2U) {
                        eq = dsh_find_equal(&argv[1]);
                        if (eq <= 0 ||
                            dsh_split_assignment(&argv[1], (unsigned int)eq,
                            &name, &value) != 0)
                                return 2;
                        return dsh_var_set(st, &name, &value, 0) != 0;
                }
                if (argc == 3U)
                        return dsh_var_set(st, &argv[1], &argv[2], 0) != 0;
                if (argc != 1U)
                        return 2;
                for (i = 0U; i < DSH_MAX_VARS; ++i) {
                        listed = dsh_var_at(st, i, &name,
                            &value);
                        if (listed < 0)
                                return 1;
                        if (listed == 0)
                                continue;
                        if (dsh_s6_put(1, &name) != 0 ||
                            u_putc(1, '=') != 0 ||
                            dsh_s6_put(1, &value) != 0 ||
                            u_crlf(1) != 0)
                                return 1;
                }
                return 0;
        }
        if (builtin == DSH_BI_UNSET)
                return argc == 2U ? dsh_var_unset(st, &argv[1]) != 0 : 2;
        if (builtin == DSH_BI_EXPORT) {
                if (argc != 2U)
                        return 2;
                eq = dsh_find_equal(&argv[1]);
                if (eq >= 0) {
                        if (dsh_split_assignment(&argv[1], (unsigned int)eq,
                            &name, &value) != 0)
                                return 2;
                        return dsh_var_set(st, &name, &value, 1) != 0;
                }
                v = dsh_var_get(st, &argv[1]);
                dsh_s6_clear(&value);
                if (v != 0)
                        (void)dsh_s6_copy(&value, v);
                return dsh_var_set(st, &argv[1], &value, 1) != 0;
        }
        if (builtin == DSH_BI_UMASK) {
                if (argc == 1U) {
                        int old = dsys_umask(0U);
                        if (old < 0)
                                return 1;
                        (void)dsys_umask((unsigned int)old);
                        return u_put_octal(1, (kword_t)old, 3U) != 0 ||
                            u_crlf(1) != 0;
                }
                if (argc != 2U || dsh_parse_octal(&argv[1], &mask) != 0)
                        return 2;
                return dsys_umask(mask & 0777U) < 0;
        }
        if (builtin == DSH_BI_SHIFT) {
                unsigned int count;

                if (argc > 2U)
                        return 2;
                count = 1U;
                if (argc == 2U && dsh_parse_uint(&argv[1], &count) != 0)
                        return 2;
                if (count > st->argc)
                        return 1;
                if (count != 0U) {
                        if (st->args != 0)
                                st->args += count;
                        else
                                st->counted_args += count;
                        st->argc -= count;
                }
                return 0;
        }
        if (builtin == DSH_BI_READ) {
                int ch;

                if (argc != 2U)
                        return 2;
                dsh_s6_clear(&value);
                for (;;) {
                        ch = dsys_readchar(0);
                        if (ch == -2)
                                continue;
                        if (ch < 0)
                                return 1;
                        if (ch == '\r' || ch == '\n')
                                break;
                        if (ch >= 'a' && ch <= 'z')
                                ch -= 'a' - 'A';
                        if (ch >= 040 && ch <= 0137 &&
                            dsh_s6_append(&value, ch) != 0)
                                return 1;
                }
                return dsh_var_set(st, &argv[1], &value, 0) != 0;
        }
        if (builtin == DSH_BI_SOURCE ||
            builtin == DSH_BI_DOT)
                return dsh_builtin_source(st, argc, &argv[1], counted);
        if (builtin == DSH_BI_RETURN) {
                if (st->call_depth == 0U || argc > 2U)
                        return 2;
                code = st->status;
                if (argc == 2U && dsh_parse_uint(&argv[1], &code) != 0)
                        return 2;
                st->return_requested = 1U;
                st->return_status = code & 0377U;
                return (int)st->return_status;
        }
        if (builtin == DSH_BI_JOBS)
                return dsh_builtin_jobs(st, argc, argv);
        if (builtin == DSH_BI_WAIT)
                return dsh_builtin_wait(st, argc, argv);
        if (builtin == DSH_BI_FG)
                return dsh_builtin_fg(st, argc, argv);
        if (builtin == DSH_BI_BG)
                return dsh_builtin_bg(st, argc, argv);
        if (builtin == DSH_BI_ALIAS) {
                if (argc == 1U) {
                        for (i = 0U; i < DSH_MAX_ALIASES; ++i)
                                if (st->aliases[i]) {
                                        (void)dsh_s6_put(1,
                                            &st->aliases[i]->name);
                                        (void)u_putc(1, '=');
                                        (void)dsh_s6_put(1,
                                            &st->aliases[i]->value);
                                        (void)u_crlf(1);
                                }
                        return 0;
                }
                if (argc != 2U || (eq = dsh_find_equal(&argv[1])) <= 0)
                        return 2;
                if (dsh_split_assignment(&argv[1], (unsigned int)eq,
                    &name, &value) != 0)
                        return 2;
                i = dsh_alias_find(st, &name);
                if (i == DSH_MAX_ALIASES) {
                        for (i = 0U; i < DSH_MAX_ALIASES; ++i)
                                if (st->aliases[i] == 0)
                                        break;
                        if (i == DSH_MAX_ALIASES)
                                return 1;
                        st->aliases[i] = (struct dsh_alias *)dsh_heap_alloc(
                            sizeof(struct dsh_alias) / sizeof(kword_t));
                        if (st->aliases[i] == 0)
                                return 1;
                }
                (void)dsh_s6_copy(&st->aliases[i]->name, &name);
                (void)dsh_s6_copy(&st->aliases[i]->value, &value);
                return 0;
        }
        if (builtin == DSH_BI_UNALIAS) {
                if (argc != 2U)
                        return 2;
                i = dsh_alias_find(st, &argv[1]);
                if (i != DSH_MAX_ALIASES) {
                        dsh_heap_free((kword_t *)st->aliases[i]);
                        st->aliases[i] = 0;
                }
                return 0;
        }
        return -1;
}

static int
dsh_execute_file_with_script(struct dsh_state *st, const struct dsh_s6 *path,
    struct dsh_script *script)
{
        struct u_text_reader reader;
        struct dsh_line line;
        unsigned int need_more;
        int fd;
        int n;
        int rc;
        int status;

        if (dsh_s6_pack(path, dsh_path_record, U_PATH_WORDS) != 0)
                return 1;
        fd = dsys_open(dsh_path_record, SYS_O_RDONLY);
        if (fd < 0)
                return 1;
        if (u_text_open_fd(&reader, fd) != 0) {
                (void)dsys_close(fd);
                return 1;
        }
        dsh_script_init(script);
        rc = 0;
        status = 0;
        for (;;) {
                n = u_text_getpacked(&reader, line.words, DSH_LINE_MAX_WORDS);
                if (n == U_TEXT_EOF)
                        break;
                if (n < 0) {
                        rc = 1;
                        break;
                }
                line.len = (unsigned int)n;
                need_more = 0U;
                rc = dsh_script_feed(st, script, &line, &status,
                    &need_more);
                if (rc != DSH_OK) {
                        rc = DSH_ERROR;
                        break;
                }
                st->status = (unsigned int)status;
                if (st->exit_requested)
                        break;
        }
        if (rc == 0 && !st->exit_requested) {
                rc = dsh_script_finish(st, script, &status);
                if (rc == DSH_OK)
                        rc = status;
                else
                        rc = DSH_ERROR;
        }
        dsh_script_init(script);
        u_text_close(&reader);
        return rc;
}

static int
dsh_execute_file_outer(struct dsh_state *st, const struct dsh_s6 *path)
{
        struct dsh_script script = DSH_SCRIPT_INIT;

        return dsh_execute_file_with_script(st, path, &script);
}

int
dsh_execute_file(struct dsh_state *st, const struct dsh_s6 *path)
{
        /* Parsing is complete before evaluation starts, so an executing
         * script's token arena is free while SOURCE runs.  Reuse that arena
         * for nested SOURCE calls rather than stacking another 32-token
         * workspace on the PDP-6's fixed 02000-word user stack. */
        if (dsh_script_workspace != 0)
                return dsh_execute_file_with_script(st, path,
                    dsh_script_workspace);
        return dsh_execute_file_outer(st, path);
}

void
dsh_script_workspace_set(struct dsh_script *script)
{
        dsh_script_workspace = script;
}

static int
dsh_append_record(kword_t *block, unsigned int *used,
    const struct dsh_s6 *s)
{
        unsigned int n;

        n = 1U + (s->len + 5U) / 6U;
        if (*used + n > DSH_RUN_WORDS)
                return -1;
        if (dsh_s6_pack(s, &block[*used], n) != 0)
                return -1;
        *used += n;
        return 0;
}

/* Append NAME=VALUE directly from the compact variable payload. The
 * packed value is shifted into the name's final word; zero padding is
 * canonical in dsh_var_pdp6.s. Do not shift by a full machine word. */
static int
dsh_append_env_record(kword_t *block, unsigned int *used,
    const struct dsh_var *var)
{
        unsigned int nl, vl, nw, vw, words, i, pos, shift;
        kword_t *dst;
        const kword_t *src;

        nl = (unsigned int)(var->meta & DSH_VAR_LENGTH_MASK);
        vl = (unsigned int)((var->meta >> DSH_VAR_VALUE_SHIFT) &
            DSH_VAR_LENGTH_MASK);
        if (nl > DSH_S6_MAX_CHARS || vl > DSH_S6_MAX_CHARS ||
            nl + 1U + vl > SYS_RUN_ARG_MAX_CHARS ||
            nl + 1U + vl > (U_ARG_WORDS - 1U) * 6U || var->payload == 0)
                return -1;
        words = (nl + 1U + vl + 5U) / 6U;
        if (*used + 1U + words > DSH_RUN_WORDS)
                return -1;
        dst = block + *used + 1U;
        src = var->payload;
        nw = (nl + 5U) / 6U;
        vw = (vl + 5U) / 6U;
        for (i = 0U; i < nw; ++i)
                dst[i] = src[i];
        for (; i < words; ++i)
                dst[i] = 0;
        dst[nl / 6U] |= (kword_t)('=' - 040) << (30U - 6U * (nl % 6U));
        src += nw;
        pos = (nl + 1U) / 6U;
        shift = 6U * ((nl + 1U) % 6U);
        for (i = 0U; i < vw; ++i) {
                dst[pos] |= src[i] >> shift;
                ++pos;
                if (shift != 0U && pos < words)
                        dst[pos] |= (src[i] << (36U - shift)) & 0777777777777UL;
        }
        block[*used] = nl + 1U + vl;
        *used += 1U + words;
        return 0;
}

static int
dsh_launch_path(struct dsh_state *st, const struct dsh_s6 *path,
    unsigned int argc, struct dsh_s6 *argv, kword_t **counted, int infd, int outfd,
    unsigned int pgrp_mode, unsigned int pgrp, int *pidp)
{
        struct sys_run_v2 *run;
        struct vfs_stat statbuf;
        unsigned int used;
        unsigned int envc;
        unsigned int i;
        int pid;

        used = SYS_RUN_V2_FIXED_WORDS;
        if (dsh_append_record(dsh_run_block, &used, path) != 0)
                return DSH_ERROR;
        for (i = 0U; i < argc; ++i) {
                if (counted != 0) {
                        unsigned int n, j;

                        n = 1U + ((unsigned int)counted[i][0] + 5U) / 6U;
                        if (used + n > DSH_RUN_WORDS)
                                return DSH_ERROR;
                        for (j = 0U; j < n; ++j)
                                dsh_run_block[used++] = counted[i][j];
                } else if (dsh_append_record(dsh_run_block, &used, &argv[i]) != 0)
                        return DSH_ERROR;
        }
        envc = 0U;
        for (i = 0U; i < DSH_MAX_VARS; ++i) {
                if ((st->vars[i].meta & DSH_VAR_EXPORTED) == 0UL)
                        continue;
                if (dsh_append_env_record(dsh_run_block, &used,
                    &st->vars[i]) != 0)
                        return DSH_ERROR;
                ++envc;
        }
        if (used + 3U > DSH_RUN_WORDS)
                return DSH_ERROR;
        dsh_run_block[used++] = SYS_RUN_FD_MAP(0U, (unsigned int)infd);
        dsh_run_block[used++] = SYS_RUN_FD_MAP(1U, (unsigned int)outfd);
        dsh_run_block[used++] = SYS_RUN_FD_MAP(2U, 2U);
        run = (struct sys_run_v2 *)dsh_run_block;
        run->version_words = SYS_RUN_HEADER(SYS_RUN_VERSION_2, used);
        run->flags = pgrp_mode;
        run->pgrp = (kword_t)pgrp;
        run->fdmap_count = 3UL;
        run->argc = argc;
        run->envc = envc;
        pid = dsys_run(run);
        if (pid < 0) {
                /* RUN deliberately has one compact failure return.  Preserve
                 * the shell's 127=not-found / 126=found-but-not-runnable
                 * distinction by checking namespace existence only on this
                 * slow failure path. */
                if (dsh_s6_pack(path, dsh_path_record, U_PATH_WORDS) == 0 &&
                    dsys_stat(dsh_path_record, &statbuf) == 0)
                        return 126;
                return DSH_NOT_FOUND;
        }
        if (pidp != 0)
                *pidp = pid;
        return 0;
}

static int
dsh_make_path(struct dsh_s6 *out, const struct dsh_s6 *dirs,
    unsigned int first, unsigned int last, const struct dsh_s6 *cmd)
{
        unsigned int i;

        if (dsh_copy_range(out, dirs, first, last) != 0)
                return -1;
        if (out->len != 0U && dsh_s6_get(out, out->len - 1U) != '/' &&
            dsh_s6_append(out, '/') != 0)
                return -1;
        for (i = 0U; i < cmd->len; ++i)
                if (dsh_s6_append(out, dsh_s6_get(cmd, i)) != 0)
                        return -1;
        return 0;
}

static const struct dsh_s6 *
dsh_path_value(const struct dsh_state *st)
{
        struct dsh_s6 name;

        if (dsh_s6_from_text(&name, "PATH") != 0)
                return 0;
        return dsh_var_get(st, &name);
}

static int
dsh_launch_path_search(struct dsh_state *st, const struct dsh_s6 *pval,
    unsigned int argc, kword_t **argv, const struct dsh_s6 *name, int infd, int outfd,
    unsigned int pgrp_mode, unsigned int pgrp, int *pidp)
{
        struct dsh_s6 path;
        unsigned int i;
        unsigned int start;
        int rc;

        start = 0U;
        for (i = 0U; i <= pval->len; ++i) {
                if (i != pval->len && dsh_s6_get(pval, i) != ':')
                        continue;
                if (dsh_make_path(&path, pval, start, i, name) != 0)
                        return DSH_ERROR;
                rc = dsh_launch_path(st, &path, argc, 0, argv, infd, outfd,
                    pgrp_mode, pgrp, pidp);
                if (rc != DSH_NOT_FOUND)
                        return rc;
                start = i + 1U;
        }
        return DSH_NOT_FOUND;
}

static int
dsh_launch_external(struct dsh_state *st, unsigned int argc,
    kword_t **argv, const struct dsh_s6 *name, int infd, int outfd, unsigned int pgrp_mode,
    unsigned int pgrp, int *pidp)
{
        const struct dsh_s6 *pval;
        unsigned int i;
        int rc;

        for (i = 0U; i < name->len; ++i)
                if (dsh_s6_get(name, i) == '/') {
                        rc = dsh_launch_path(st, name, argc, 0, argv,
                            infd, outfd, pgrp_mode, pgrp, pidp);
                        return rc;
                }
        pval = dsh_path_value(st);
        if (pval == 0)
                return DSH_NOT_FOUND;
        rc = dsh_launch_path_search(st, pval, argc, argv, name, infd, outfd,
            pgrp_mode, pgrp, pidp);
        return rc;
}

static int
dsh_run_external(struct dsh_state *st, unsigned int argc,
    kword_t **argv, const struct dsh_s6 *name, int infd, int outfd)
{
        kword_t status;
        unsigned int tty_mode;
        unsigned int kind;
        int mode;
        int pid;
        int rc;

        rc = dsh_launch_external(st, argc, argv, name, infd, outfd,
            SYS_RUN_PGRP_NEW, 0U, &pid);
        if (rc != 0)
                return rc;
        if (st->interactive)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE,
                    SYS_TTY_MODE_COOKED);
        /* Pipe-fed/background DSH workers inherit a controlling TTY but
         * must never claim its foreground process group. */
        if (st->interactive && st->tty_attached)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETFG,
                    (unsigned int)pid);
        rc = dsys_wait((unsigned int)pid, &status, 0U);
        tty_mode = DSH_JOB_TTY_NONE;
        if (rc == pid && st->tty_attached) {
                mode = dsys_procctl(SYS_PROCCTL_TTY_GETMODE, 0U);
                if (mode >= 0)
                        tty_mode = (unsigned int)mode & 07U;
        }
        if (st->interactive && st->tty_attached)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETFG,
                    st->shell_pgrp);
        if (st->interactive)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE,
                    SYS_TTY_MODE_RAW);
        if (rc != pid)
                return DSH_ERROR;
        kind = SYS_WAIT_STATUS_KIND(status);
        if (kind == SYS_WAIT_EXITED)
                return (int)SYS_WAIT_STATUS_VALUE(status);
        if (kind == SYS_WAIT_STOPPED) {
                if (dsh_job_store(st, (unsigned int)pid, (unsigned int)pid,
                    1U, 0U, DSH_JOB_STOPPED, tty_mode, name) < 0)
                        return DSH_ERROR;
                return 1;
        }
        return DSH_ERROR;
}

#if DSH_ENABLE_COMPLETION
int
dsh_complete_external(struct dsh_state *st, int mode,
    const struct dsh_s6 *word, struct dsh_s6 *match)
{
        struct dsh_s6 path;
        struct dsh_s6 argv[3];
        kword_t rec[DSH_REC_WORDS];
        kword_t pair;
        kword_t status;
        unsigned int chars;
        unsigned int words;
        int readfd;
        int writefd;
        int pid;
        int n;
        int rc;

        (void)dsh_s6_from_text(&path, "/SYSTEM/LIBEXEC/DSHCOMP");
        (void)dsh_s6_from_text(&argv[0], "DSHCOMP");
        dsh_s6_clear(&argv[1]);
        (void)dsh_s6_append(&argv[1], mode);
        (void)dsh_s6_copy(&argv[2], word);
        if (mode == 'A' || mode == 'L') {
                rc = dsh_launch_path(st, &path, 3U, argv, 0, 0, 1,
                    SYS_RUN_PGRP_INHERIT, 0U, &pid);
                if (rc != 0)
                        return 0;
                if (dsys_wait((unsigned int)pid, &status, 0U) != pid ||
                    SYS_WAIT_STATUS_KIND(status) != SYS_WAIT_EXITED ||
                    SYS_WAIT_STATUS_VALUE(status) != 0U)
                        return 0;
                return 1;
        }
        pair = dsys_pipe();
        if (pair == (kword_t)-1)
                return 0;
        readfd = (int)((pair >> 18U) & 0777777UL);
        writefd = (int)(pair & 0777777UL);
        rc = dsh_launch_path(st, &path, 3U, argv, 0, 0, writefd,
            SYS_RUN_PGRP_INHERIT, 0U, &pid);
        (void)dsys_close(writefd);
        if (rc != 0)
                goto failed;
        if (dsys_wait((unsigned int)pid, &status, 0U) != pid ||
            SYS_WAIT_STATUS_KIND(status) != SYS_WAIT_EXITED ||
            SYS_WAIT_STATUS_VALUE(status) != 0U)
                goto failed;
        n = dsys_read_words(readfd, rec, DSH_REC_WORDS);
        if (n < 2)
                goto failed;
        chars = (unsigned int)(rec[0] & 0777777UL);
        words = 1U + (chars + 5U) / 6U;
        if (chars == 0U || chars > DSH_S6_MAX_CHARS ||
            words != (unsigned int)n)
                goto failed;
        (void)dsys_close(readfd);
        return dsh_s6_from_counted(match, rec) == 0 ? 1 : 0;
failed:
        (void)dsys_close(readfd);
        return 0;
}
#endif

static int
dsh_s6_same(const struct dsh_s6 *a, const struct dsh_s6 *b)
{
        unsigned int i;

        if (a == 0 || b == 0 || a->len != b->len)
                return 0;
        for (i = 0U; i < a->len; ++i)
                if (dsh_s6_get(a, i) != dsh_s6_get(b, i))
                        return 0;
        return 1;
}

/* Match the deliberately small DSH wildcard language.  A quote-mask bit
 * suppresses wildcard meaning for the corresponding pattern character. */
static int
dsh_wild_match(const struct dsh_s6 *value, const struct dsh_s6 *pattern,
    const struct dsh_mask *quote_mask)
{
        unsigned int vi;
        unsigned int pi;
        unsigned int star;
        unsigned int retry;
        int pc;

        vi = 0U;
        pi = 0U;
        star = DSH_NONE;
        retry = 0U;
        while (vi < value->len) {
                if (pi < pattern->len) {
                        pc = dsh_s6_get(pattern, pi);
                        if (!dsh_mask_test(quote_mask, pi) &&
                            pc == '*') {
                                star = pi++;
                                retry = vi;
                                continue;
                        }
                        if ((!dsh_mask_test(quote_mask, pi) &&
                            pc == '?') || pc == dsh_s6_get(value, vi)) {
                                ++pi;
                                ++vi;
                                continue;
                        }
                }
                if (star == DSH_NONE)
                        return 0;
                pi = star + 1U;
                vi = ++retry;
        }
        while (pi < pattern->len && dsh_s6_get(pattern, pi) == '*' &&
            !dsh_mask_test(quote_mask, pi))
                ++pi;
        return pi == pattern->len;
}

#define DSH_ARGV_LOCAL_WORDS 24U
struct dsh_argv {
        kword_t *data;
        unsigned int used, capacity, argc;
        kword_t *index[DSH_MAX_ARGS];
        kword_t local[DSH_ARGV_LOCAL_WORDS];
};

static void
dsh_argv_init(struct dsh_argv *v)
{
        unsigned int i;

        v->data = v->local;
        v->used = v->argc = 0U;
        v->capacity = DSH_ARGV_LOCAL_WORDS;
        for (i = 0U; i < DSH_MAX_ARGS; ++i)
                v->index[i] = 0;
}

static int
dsh_argv_store(struct dsh_argv *v, unsigned int slot,
    const struct dsh_s6 *word)
{
        unsigned int n, need, i;
        kword_t *p;

        n = 1U + (word->len + 5U) / 6U;
        need = v->used + n;
        if (need > v->capacity) {
                need = (need + 15U) & ~15U;
                if (v->data != v->local && dsh_heap_grow(v->data, need))
                        v->capacity = need;
                else {
                        p = dsh_heap_alloc(need);
                        if (!p)
                                return -1;
                        for (i = 0U; i < v->used; ++i)
                                p[i] = v->data[i];
                        for (i = 0U; i < DSH_MAX_ARGS; ++i)
                                if (v->index[i])
                                        v->index[i] = p + (v->index[i] - v->data);
                        if (v->data != v->local)
                                dsh_heap_free(v->data);
                        v->data = p;
                        v->capacity = need;
                }
        }
        p = v->data + v->used;
        if (dsh_s6_pack(word, p, n) != 0)
                return -1;
        v->index[slot] = p;
        v->used += n;
        return 0;
}

/* Insert a result at its native traversal position. The whole arena is
 * discarded on failure; no partially expanded command can execute. */
static int
dsh_argv_insert(struct dsh_argv *v, unsigned int slot,
    const struct dsh_s6 *word)
{
        unsigned int i;

        if (v->argc >= DSH_MAX_ARGS)
                return -1;
        for (i = v->argc; i > slot; --i)
                v->index[i] = v->index[i - 1U];
        v->index[slot] = 0;
        ++v->argc;
        return dsh_argv_store(v, slot, word);
}

/* Remove a record from both the logical vector and packed storage.
 * All index pointers are internal until expansion completes. */
static void
dsh_argv_erase(struct dsh_argv *v, unsigned int slot)
{
        kword_t *p, *q, *end;
        unsigned int i, n;

        p = v->index[slot];
        n = 1U + ((unsigned int)p[0] + 5U) / 6U;
        end = v->data + v->used;
        for (q = p; q < end - n; ++q)
                *q = q[n];
        v->used -= n;
        for (i = slot + 1U; i < v->argc; ++i)
                v->index[i - 1U] = v->index[i];
        v->index[--v->argc] = 0;
        for (i = 0U; i < v->argc; ++i)
                if (v->index[i] > p)
                        v->index[i] -= n;
}

static int
dsh_alias_expand(struct dsh_state *st, struct dsh_argv *v,
    struct dsh_mask *quote_masks)
{
        const struct dsh_s6 *value;
        struct dsh_s6 word;
        unsigned int i, p, first, replc, rest, in_word;

        if (v->argc == 0U)
                return 0;
        (void)dsh_s6_from_counted(&word, v->index[0]);
        if (dsh_s6_eq_text(&word, "ALIAS"))
                return 0;
        i = dsh_alias_find(st, &word);
        if (i == DSH_MAX_ALIASES)
                return 0;
        value = &st->aliases[i]->value;
        replc = in_word = 0U;
        for (p = 0U; p < value->len; ++p) {
                if (dsh_s6_get(value, p) == ' ')
                        in_word = 0U;
                else if (in_word == 0U) {
                        ++replc;
                        in_word = 1U;
                }
        }
        if (replc == 0U || replc + v->argc - 1U > DSH_MAX_ARGS)
                return -1;
        dsh_argv_erase(v, 0U);
        rest = v->argc;
        while (rest != 0U) {
                --rest;
                v->index[replc + rest] = v->index[rest];
                quote_masks[replc + rest] = quote_masks[rest + 1U];
        }
        v->argc += replc;
        for (i = 0U; i < replc; ++i)
                v->index[i] = 0;
        i = p = 0U;
        while (p < value->len) {
                while (p < value->len && dsh_s6_get(value, p) == ' ')
                        ++p;
                first = p;
                while (p < value->len && dsh_s6_get(value, p) != ' ')
                        ++p;
                if (first == p)
                        break;
                if (dsh_copy_range(&word, value, first, p) != 0 ||
                    dsh_argv_store(v, i, &word) != 0)
                        return -1;
                dsh_mask_clear(&quote_masks[i++]);
        }
        return 0;
}

static int
dsh_has_wild(const struct dsh_s6 *s, const struct dsh_mask *quote_mask)
{
        unsigned int i;
        int ch;

        for (i = 0U; i < s->len; ++i) {
                ch = dsh_s6_get(s, i);
                if ((ch == '*' || ch == '?') &&
                    !dsh_mask_test(quote_mask, i))
                        return 1;
        }
        return 0;
}

static int
dsh_path_join(struct dsh_s6 *out, const struct dsh_s6 *prefix,
    const struct dsh_s6 *name)
{
        unsigned int i;

        if (out != prefix)
                *out = *prefix;
        if (prefix->len != 0U &&
            !(prefix->len == 1U && dsh_s6_get(prefix, 0U) == '/') &&
            dsh_s6_append(out, '/') != 0)
                return -1;
        for (i = 0U; i < name->len; ++i)
                if (dsh_s6_append(out, dsh_s6_get(name, i)) != 0)
                        return -1;
        return 0;
}

static int
dsh_glob_walk(const struct dsh_s6 *pattern, const struct dsh_mask *quote_mask,
    unsigned int pos, const struct dsh_s6 *prefix, int saw_wild,
    struct dsh_argv *out, unsigned int *countp)
{
        struct dsh_s6 component;
        struct dsh_s6 next;
        struct dsh_s6 name;
        struct dsh_s6 dir;
        struct vfs_dirent ent;
        struct vfs_stat stbuf;
        struct dsh_mask component_mask;
        kword_t record[U_PATH_WORDS];
        unsigned int bit;
        int wildcard;
        int fd;
        int rc;

        dir = *prefix;
        prefix = &dir;
next_component:
        while (pos < pattern->len && dsh_s6_get(pattern, pos) == '/')
                ++pos;
        if (pos >= pattern->len) {
                if (saw_wild) {
                        if (dsh_s6_pack(prefix, record, U_PATH_WORDS) != 0 ||
                            dsys_stat(record, &stbuf) != 0)
                                return 0;
                }
                if (dsh_argv_insert(out, *countp, prefix) != 0)
                        return -1;
                ++*countp;
                return 0;
        }

        dsh_s6_clear(&component);
        dsh_mask_clear(&component_mask);
        bit = 0U;
        while (pos < pattern->len && dsh_s6_get(pattern, pos) != '/') {
                if (dsh_s6_append(&component,
                    dsh_s6_get(pattern, pos)) != 0)
                        return -1;
                if (dsh_mask_test(quote_mask, pos))
                        dsh_mask_set(&component_mask, bit);
                ++bit;
                ++pos;
        }
        wildcard = dsh_has_wild(&component, &component_mask);
        if (!wildcard) {
                if (dsh_path_join(&dir, &dir, &component) != 0)
                        return -1;
                goto next_component;
        }

        if (prefix->len == 0U) {
                dsh_s6_clear(&next);
                if (dsh_s6_append(&next, '.') != 0 ||
                    dsh_s6_pack(&next, record, U_PATH_WORDS) != 0)
                        return -1;
        } else if (dsh_s6_pack(prefix, record, U_PATH_WORDS) != 0)
                return 0;
        fd = dsys_open(record, SYS_O_RDONLY);
        if (fd < 0)
                return 0;
        for (;;) {
                rc = dsys_dirread(fd, &ent);
                if (rc <= 0)
                        break;
                if (u_s6_from_dirent(record, U_PATH_WORDS, &ent) != 0 ||
                    dsh_s6_from_counted(&name, record) != 0)
                        continue;
                if (!dsh_wild_match(&name, &component, &component_mask))
                        continue;
                if (dsh_path_join(&next, prefix, &name) != 0 ||
                    dsh_glob_walk(pattern, quote_mask, pos, &next, 1,
                    out, countp) != 0) {
                        (void)dsys_close(fd);
                        return -1;
                }
        }
        (void)dsys_close(fd);
        return 0;
}

static int
dsh_glob_argv(struct dsh_argv *v, const struct dsh_mask *quote_masks)
{
        struct dsh_s6 pattern, prefix;
        unsigned int i, j, pos, matches, original;

        original = v->argc;
        pos = 0U;
        for (i = 0U; i < original; ++i) {
                (void)dsh_s6_from_counted(&pattern, v->index[pos]);
                if (!dsh_has_wild(&pattern, &quote_masks[i])) {
                        ++pos;
                        continue;
                }
                dsh_argv_erase(v, pos);
                dsh_s6_clear(&prefix);
                j = 0U;
                if (pattern.len != 0U && dsh_s6_get(&pattern, 0U) == '/') {
                        if (dsh_s6_append(&prefix, '/') != 0)
                                return -1;
                        j = 1U;
                }
                matches = pos;
                if (dsh_glob_walk(&pattern, &quote_masks[i], j, &prefix, 0,
                    v, &pos) != 0)
                        return -1;
                if (pos == matches) {
                        if (dsh_argv_insert(v, pos, &pattern) != 0)
                                return -1;
                        ++pos;
                }
        }
        return 0;
}

static void
dsh_builtin_fds_restore(int savein, int saveout)
{
        if (savein >= 0) {
                (void)dsys_dup2(savein, 0);
                (void)dsys_close(savein);
        }
        if (saveout >= 0) {
                (void)dsys_dup2(saveout, 1);
                (void)dsys_close(saveout);
        }
}

static int
dsh_builtin_fds(int infd, int outfd, int *saveinp, int *saveoutp)
{
        *saveinp = -1;
        *saveoutp = -1;
        if (infd != 0) {
                *saveinp = dsys_dup(0);
                if (*saveinp < 0 || dsys_dup2(infd, 0) < 0)
                        goto bad;
        }
        if (outfd != 1) {
                *saveoutp = dsys_dup(1);
                if (*saveoutp < 0 || dsys_dup2(outfd, 1) < 0)
                        goto bad;
        }
        return 0;
bad:
        dsh_builtin_fds_restore(*saveinp, *saveoutp);
        *saveinp = *saveoutp = -1;
        return -1;
}

/* Convert a packed token path to the plain counted syscall format. */
static void
dsh_record_path(const kword_t *record)
{
        unsigned int i, n;

        dsh_path_record[0] = DSH_RECORD_LEN(record);
        n = (DSH_RECORD_LEN(record) + 5U) / 6U;
        for (i = 1U; i <= n; ++i)
                dsh_path_record[i] = record[i];
}

static int
dsh_open_node_fds(const struct dsh_node *n, int basein, int baseout,
    int *infdp, int *outfdp)
{
        int infd;
        int outfd;

        infd = basein;
        outfd = baseout;
        if ((n->flags & DSH_REDIR_IN) != 0U) {
                dsh_record_path(n->redir[DSH_PATH_IN]);
                infd = dsys_open(dsh_path_record, SYS_O_RDONLY);
                if (infd < 0)
                        return -1;
        }
        if ((n->flags & DSH_REDIR_OUT) != 0U) {
                dsh_record_path(n->redir[DSH_PATH_OUT]);
                outfd = dsys_open(dsh_path_record, SYS_O_WRONLY |
                    SYS_O_CREAT |
                    ((n->flags & DSH_REDIR_APPEND) != 0U ?
                    SYS_O_APPEND : SYS_O_TRUNC));
                if (outfd < 0) {
                        if (infd != basein)
                                (void)dsys_close(infd);
                        return -1;
                }
        }
        *infdp = infd;
        *outfdp = outfd;
        return 0;
}

static void
dsh_close_node_fds(const struct dsh_node *n, int basein, int baseout,
    int infd, int outfd)
{
        if ((n->flags & DSH_REDIR_IN) != 0U && infd != basein)
                (void)dsys_close(infd);
        if ((n->flags & DSH_REDIR_OUT) != 0U && outfd != baseout)
                (void)dsys_close(outfd);
}

/* Read while the worker runs: waiting before draining can deadlock a full
 * pipe.  Do not retain excess output, but always consume through EOF. */
static int
dsh_capture_subst(struct dsh_state *st, const struct dsh_s6 *command,
    struct dsh_s6 *result)
{
        struct u_text_reader reader;
        struct dsh_s6 path;
        struct dsh_s6 argv[3];
        kword_t rec[DSH_REC_WORDS];
        kword_t pair;
        kword_t status;
        unsigned int used;
        unsigned int trim;
        int readfd;
        int writefd;
        int pid;
        int n;
        int rc;
        int overflow;

        if (dsh_s6_from_text(&path, "/SYSTEM/EXEC/DSH") != 0 ||
            dsh_s6_from_text(&argv[0], "DSH") != 0 ||
            dsh_s6_from_text(&argv[1], "-S") != 0 ||
            dsh_s6_copy(&argv[2], command) != 0)
                return DSH_ERROR;
        pair = dsys_pipe();
        if (pair == (kword_t)-1)
                return DSH_ERROR;
        readfd = (int)((pair >> 18U) & 0777777UL);
        writefd = (int)(pair & 0777777UL);
        rc = dsh_launch_path(st, &path, 3U, argv, 0, 0, writefd,
            SYS_RUN_PGRP_NEW, 0U, &pid);
        (void)dsys_close(writefd);
        if (rc != 0) {
                (void)dsys_close(readfd);
                return rc;
        }
        dsh_s6_clear(result);
        overflow = 0;
        used = 0U;
        trim = 0U;
        (void)u_text_open_fd(&reader, readfd);
        while ((n = u_text_gets6(&reader, rec,
            DSH_REC_WORDS)) >= 0) {
                unsigned int i;

                while (trim != 0U) {
                        if (used >= DSH_S6_MAX_CHARS ||
                            (!overflow && dsh_s6_append(result, ' ') != 0))
                                overflow = 1;
                        ++used;
                        --trim;
                }
                for (i = 0U; i < (unsigned int)n; ++i) {
                        unsigned int shift;
                        int ch;

                        shift = 30U - (i % 6U) * 6U;
                        ch = (int)((rec[1U + i / 6U] >> shift) & 077UL) + 040;
                        if (used >= DSH_S6_MAX_CHARS ||
                            (!overflow && dsh_s6_append(result, ch) != 0))
                                overflow = 1;
                        ++used;
                }
                ++trim;
        }
        if (n != U_TEXT_EOF)
                overflow = 1;
        u_text_close(&reader);
        rc = dsys_wait((unsigned int)pid, &status, 0U);
        if (rc != pid || overflow ||
            SYS_WAIT_STATUS_KIND(status) != SYS_WAIT_EXITED ||
            SYS_WAIT_STATUS_VALUE(status) != 0U)
                return DSH_ERROR;
        return 0;
}

/* Each expansion is evaluated exactly once into one scratch word. */
static int
dsh_expand_node_argv(struct dsh_state *st, const struct dsh_node *n,
    struct dsh_argv *v)
{
        struct dsh_mask quote_masks[DSH_MAX_ARGS];
        struct dsh_s6 word;
        struct dsh_token arg;
        unsigned int i;

        if (n->argc > DSH_MAX_ARGS)
                return -1;
        for (i = 0U; i < n->argc; ++i) {
                dsh_record_unpack(n->args[i], &arg);
                if ((n->flags & DSH_SUBST_ARG) != 0U &&
                    i == DSH_SUBST_INDEX(n->flags)) {
                        if (dsh_capture_subst(st, &arg.text, &word) != 0)
                                return -1;
                        dsh_mask_clear(&quote_masks[i]);
                } else if (dsh_expand_quoted(st, &arg.text,
                    &arg.literal_mask, &arg.quote_mask,
                    &word, &quote_masks[i]) != 0)
                        return -1;
                if (dsh_argv_insert(v, v->argc, &word) != 0)
                        return -1;
        }
        if (dsh_alias_expand(st, v, quote_masks) != 0)
                return -1;
        return dsh_glob_argv(v, quote_masks);
}

static int
dsh_exec_assignment(struct dsh_state *st, const struct dsh_s6 *word,
    unsigned int eq, int launch_only)
{
        struct dsh_s6 name;
        struct dsh_s6 value;

        if (launch_only)
                return 126;
        if (dsh_split_assignment(word, eq, &name, &value) != 0)
                return DSH_ERROR;
        return dsh_var_set(st, &name, &value, 0) != 0;
}

static int
dsh_builtin_counted(struct dsh_state *st, unsigned int argc,
    kword_t **argv, int builtin)
{
        struct dsh_s6 local[3];
        unsigned int i;

        for (i = 0U; i < argc && i < 3U; ++i)
                if (dsh_s6_from_counted(&local[i], argv[i]) != 0)
                        return DSH_ERROR;
        return dsh_builtin(st, argc, local, builtin, argv);
}

static int
dsh_exec_simple_expanded(struct dsh_state *st, const struct dsh_node *n,
    unsigned int argc, kword_t **argv,
    int basein, int baseout, int launch_only, unsigned int pgrp_mode,
    unsigned int pgrp, int *pidp)
{
        struct dsh_s6 name;
        int infd;
        int outfd;
        int savein;
        int saveout;
        int eq;
        int builtin;
        int rc;
        const struct dsh_function_store *fn;

        if (argc == 0U)
                return launch_only ? 126 : 0;
        if (dsh_s6_from_counted(&name, argv[0]) != 0)
                return DSH_ERROR;
        fn = dsh_find_function(&name);
        if (fn != 0) {
                if (launch_only)
                        return 126;
                return dsh_exec_function(st, fn, argc, argv, &name);
        }
        if (argc == 1U && (eq = dsh_find_equal(&name)) > 0) {
                return dsh_exec_assignment(st, &name, (unsigned int)eq,
                    launch_only);
        }
        if (dsh_open_node_fds(n, basein, baseout, &infd, &outfd) != 0)
                return 1;
        builtin = dsh_builtin_id(&name);
        if (launch_only) {
                if (builtin != DSH_BI_NONE)
                        rc = 126;
                else
                        rc = dsh_launch_external(st, argc, argv, &name, infd, outfd,
                            pgrp_mode, pgrp, pidp);
        } else {
                if (dsh_builtin_fds(infd, outfd, &savein, &saveout) != 0)
                        rc = DSH_ERROR;
                else {
                        if (builtin == DSH_BI_NONE)
                                rc = -1;
                        else
                                rc = dsh_builtin_counted(st, argc, argv, builtin);
                        dsh_builtin_fds_restore(savein, saveout);
                }
                if (rc < 0)
                        rc = dsh_run_external(st, argc, argv, &name, infd, outfd);
        }
        dsh_close_node_fds(n, basein, baseout, infd, outfd);
        if (rc == DSH_NOT_FOUND) {
                (void)u_puts(2, "DSH: NOT FOUND: ");
                (void)dsh_s6_put(2, &name);
                (void)u_crlf(2);
        }
        return rc;
}

/* Only builtins materialize operands; no builtin reads beyond slot 2.
 * SOURCE borrows its complete counted positional view. */
static int
dsh_exec_simple_node(struct dsh_state *st, const struct dsh_node *n,
    int basein, int baseout, int launch_only, unsigned int pgrp_mode,
    unsigned int pgrp, int *pidp)
{
        struct dsh_argv v;
        int rc;

        dsh_argv_init(&v);
        if (dsh_expand_node_argv(st, n, &v) != 0)
                rc = DSH_ERROR;
        else {
                if (v.data != v.local)
                        dsh_heap_trim(v.data, v.used);
                rc = dsh_exec_simple_expanded(st, n, v.argc, v.index,
                    basein, baseout, launch_only, pgrp_mode, pgrp, pidp);
        }
        if (v.data != v.local)
                dsh_heap_free(v.data);
        return rc;
}

static unsigned int
dsh_job_status(const struct dsh_job *job)
{
        return (unsigned int)(job->meta & DSH_JOB_STATUS_MASK);
}

static unsigned int
dsh_job_state(const struct dsh_job *job)
{
        return (unsigned int)((job->meta >> DSH_JOB_STATE_SHIFT) &
            DSH_JOB_STATE_MASK);
}

static unsigned int
dsh_job_tty_mode(const struct dsh_job *job)
{
        return (unsigned int)((job->meta >> DSH_JOB_TTY_SHIFT) &
            DSH_JOB_TTY_MASK);
}

static unsigned int
dsh_job_serial(const struct dsh_job *job)
{
        return (unsigned int)((job->meta >> DSH_JOB_SERIAL_SHIFT) &
            DSH_JOB_SERIAL_MASK);
}

static void
dsh_job_meta_set(struct dsh_job *job, unsigned int status,
    unsigned int state, unsigned int tty_mode, unsigned int serial)
{
        job->meta = (kword_t)(status & DSH_JOB_STATUS_MASK) |
            ((kword_t)(state & DSH_JOB_STATE_MASK) << DSH_JOB_STATE_SHIFT) |
            ((kword_t)(tty_mode & DSH_JOB_TTY_MASK) << DSH_JOB_TTY_SHIFT) |
            ((kword_t)(serial & DSH_JOB_SERIAL_MASK) << DSH_JOB_SERIAL_SHIFT);
}

static void
dsh_job_set_state(struct dsh_job *job, unsigned int state)
{
        job->meta &= ~((kword_t)DSH_JOB_STATE_MASK << DSH_JOB_STATE_SHIFT);
        job->meta |= (kword_t)(state & DSH_JOB_STATE_MASK) <<
            DSH_JOB_STATE_SHIFT;
}

static void
dsh_job_set_status(struct dsh_job *job, unsigned int status)
{
        job->meta &= ~(kword_t)DSH_JOB_STATUS_MASK;
        job->meta |= (kword_t)(status & DSH_JOB_STATUS_MASK);
}

static void
dsh_job_set_tty(struct dsh_job *job, unsigned int tty_mode)
{
        job->meta &= ~((kword_t)DSH_JOB_TTY_MASK << DSH_JOB_TTY_SHIFT);
        job->meta |= (kword_t)(tty_mode & DSH_JOB_TTY_MASK) <<
            DSH_JOB_TTY_SHIFT;
}

static void
dsh_job_release(struct dsh_state *st, unsigned int slot)
{
        dsh_heap_free((kword_t *)st->jobs[slot]);
        st->jobs[slot] = 0;
}

static int
dsh_job_store(struct dsh_state *st, unsigned int pgrp,
    unsigned int last_pid, unsigned int remaining, unsigned int status,
    unsigned int state, unsigned int tty_mode, const struct dsh_s6 *command)
{
        unsigned int i;
        unsigned int serial;
        int was_used;

        for (i = 0U; i < DSH_MAX_JOBS; ++i)
                if (st->jobs[i] && st->jobs[i]->pgrp == pgrp)
                        break;
        if (i == DSH_MAX_JOBS)
                for (i = 0U; i < DSH_MAX_JOBS; ++i)
                        if (!st->jobs[i])
                                break;
        if (i == DSH_MAX_JOBS)
                return -1;
        was_used = st->jobs[i] != 0;
        if (!was_used) {
                st->jobs[i] = (struct dsh_job *)dsh_heap_alloc(
                    sizeof(struct dsh_job) / sizeof(kword_t));
                if (st->jobs[i] == 0)
                        return -1;
        }
        serial = was_used ? dsh_job_serial(st->jobs[i]) :
            (++st->job_serial & DSH_JOB_SERIAL_MASK);
        if (serial == 0U)
                serial = ++st->job_serial & DSH_JOB_SERIAL_MASK;
        st->jobs[i]->pgrp = pgrp;
        st->jobs[i]->last_pid = last_pid;
        st->jobs[i]->remaining = remaining;
        dsh_job_meta_set(st->jobs[i], status, state, tty_mode, serial);
        if (command != 0)
                (void)dsh_s6_copy(&st->jobs[i]->command, command);
        else if (!was_used)
                dsh_s6_clear(&st->jobs[i]->command);
        return (int)i;
}

static int
dsh_wait_pgrp(struct dsh_state *st, unsigned int pgrp,
    unsigned int last_pid, unsigned int remaining, unsigned int last_status,
    int save_stopped)
{
        kword_t status;
        int pid;
        unsigned int kind;

        while (remaining != 0U) {
                pid = dsys_wait(SYS_WAIT_PGRP_FLAG | pgrp, &status, 0U);
                if (pid < 0)
                        return DSH_ERROR;
                kind = SYS_WAIT_STATUS_KIND(status);
                if (kind == SYS_WAIT_EXITED) {
                        --remaining;
                        if ((unsigned int)pid == last_pid)
                                last_status = SYS_WAIT_STATUS_VALUE(status);
                        continue;
                }
                if (kind == SYS_WAIT_STOPPED) {
                        if (save_stopped &&
                            dsh_job_store(st, pgrp, last_pid, remaining,
                            last_status, DSH_JOB_STOPPED, DSH_JOB_TTY_NONE,
                            0) < 0)
                                return DSH_ERROR;
                        return 1;
                }
        }
        return (int)last_status;
}

static int
dsh_job_number_arg(const struct dsh_s6 *arg, unsigned int first,
    unsigned int *valuep)
{
        struct dsh_s6 number;
        unsigned int i;

        if (arg == 0 || first >= arg->len)
                return -1;
        dsh_s6_clear(&number);
        for (i = first; i < arg->len; ++i)
                if (dsh_s6_append(&number, dsh_s6_get(arg, i)) != 0)
                        return -1;
        return dsh_parse_uint(&number, valuep);
}

static int
dsh_job_find(struct dsh_state *st, unsigned int argc, struct dsh_s6 *argv,
    int stopped_only, int include_done)
{
        unsigned int best_serial;
        unsigned int number;
        unsigned int pgrp;
        unsigned int state;
        int i;
        int best;

        if (argc > 2U)
                return -2;
        if (argc == 2U) {
                if (dsh_s6_get(&argv[1], 0U) == '%') {
                        if (dsh_job_number_arg(&argv[1], 1U, &number) != 0 ||
                            number == 0U || number > DSH_MAX_JOBS)
                                return -2;
                        i = (int)number - 1;
                        if (!st->jobs[i])
                                return -1;
                        state = dsh_job_state(st->jobs[i]);
                        if ((!include_done && state == DSH_JOB_DONE) ||
                            (stopped_only && state != DSH_JOB_STOPPED))
                                return -1;
                        return i;
                }
                if (dsh_job_number_arg(&argv[1], 0U, &pgrp) != 0)
                        return -2;
                for (i = 0; i < (int)DSH_MAX_JOBS; ++i) {
                        if (!st->jobs[i] || st->jobs[i]->pgrp != pgrp)
                                continue;
                        state = dsh_job_state(st->jobs[i]);
                        if ((!include_done && state == DSH_JOB_DONE) ||
                            (stopped_only && state != DSH_JOB_STOPPED))
                                return -1;
                        return i;
                }
                return -1;
        }
        best = -1;
        best_serial = 0U;
        for (i = 0; i < (int)DSH_MAX_JOBS; ++i) {
                if (!st->jobs[i])
                        continue;
                state = dsh_job_state(st->jobs[i]);
                if ((!include_done && state == DSH_JOB_DONE) ||
                    (stopped_only && state != DSH_JOB_STOPPED))
                        continue;
                if (best < 0 || dsh_job_serial(st->jobs[i]) > best_serial) {
                        best = i;
                        best_serial = dsh_job_serial(st->jobs[i]);
                }
        }
        return best;
}

static void
dsh_job_poll_one(struct dsh_state *st, unsigned int slot)
{
        struct dsh_job *job;
        kword_t status;
        int pid;
        unsigned int kind;

        job = st->jobs[slot];
        if (job == 0)
                return;
        for (;;) {
                pid = dsys_wait(SYS_WAIT_PGRP_FLAG | job->pgrp, &status,
                    SYS_WAIT_NOHANG);
                if (pid <= 0)
                        return;
                kind = SYS_WAIT_STATUS_KIND(status);
                if (kind == SYS_WAIT_EXITED) {
                        if (job->remaining != 0U)
                                --job->remaining;
                        if ((unsigned int)pid == job->last_pid)
                                dsh_job_set_status(job,
                                    SYS_WAIT_STATUS_VALUE(status));
                        if (job->remaining == 0U) {
                                dsh_job_set_state(job, DSH_JOB_DONE);
                                return;
                        }
                } else if (kind == SYS_WAIT_STOPPED)
                        dsh_job_set_state(job, DSH_JOB_STOPPED);
                else if (kind == SYS_WAIT_CONTINUED)
                        dsh_job_set_state(job, DSH_JOB_RUNNING);
        }
}

static int
dsh_builtin_jobs(struct dsh_state *st, unsigned int argc,
    struct dsh_s6 *argv)
{
        unsigned int i;
        unsigned int state;

        (void)argv;
        if (argc != 1U)
                return 2;
        for (i = 0U; i < DSH_MAX_JOBS; ++i)
                dsh_job_poll_one(st, i);
        for (i = 0U; i < DSH_MAX_JOBS; ++i) {
                if (!st->jobs[i])
                        continue;
                state = dsh_job_state(st->jobs[i]);
                (void)u_putc(1, '%');
                (void)u_put_uint(1, (kword_t)(i + 1U));
                (void)u_putc(1, ' ');
                (void)u_puts(1, state == DSH_JOB_STOPPED ? "STOPPED" :
                    state == DSH_JOB_DONE ? "DONE" : "RUNNING");
                if (state == DSH_JOB_DONE) {
                        (void)u_putc(1, ' ');
                        (void)u_put_uint(1,
                            (kword_t)dsh_job_status(st->jobs[i]));
                }
                if (st->jobs[i]->command.len != 0U) {
                        (void)u_putc(1, ' ');
                        (void)dsh_s6_put(1, &st->jobs[i]->command);
                }
                (void)u_crlf(1);
                if (state == DSH_JOB_DONE)
                        dsh_job_release(st, i);
        }
        return 0;
}

static int
dsh_wait_job_slot(struct dsh_state *st, unsigned int slot, int foreground)
{
        struct dsh_job *job;
        int rc;

        job = st->jobs[slot];
        if (job == 0)
                return 0;
        dsh_job_poll_one(st, slot);
        if (job == 0)
                return 0;
        if (dsh_job_state(job) == DSH_JOB_DONE) {
                rc = (int)dsh_job_status(job);
                dsh_job_release(st, slot);
                return rc;
        }
        if (foreground && st->tty_attached) {
                /* TTY_SETMODE is permitted only to the current foreground
                 * process group.  Restore the stopped job's terminal-global
                 * mode while DSH still owns the TTY, then hand foreground
                 * ownership to the job before CONT. */
                if (dsh_job_tty_mode(job) != DSH_JOB_TTY_NONE)
                        (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE,
                            dsh_job_tty_mode(job));
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETFG, job->pgrp);
        }
        if (dsh_job_state(job) == DSH_JOB_STOPPED && !foreground)
                return 1;
        if (dsh_job_state(job) == DSH_JOB_STOPPED) {
                if (dsys_procctl(SYS_PROCCTL_EVENT_PGRP,
                    SYS_EVENT_ARG(job->pgrp, SYS_EVENT_CONT)) < 0) {
                        if (foreground && st->tty_attached)
                                (void)dsys_procctl(SYS_PROCCTL_TTY_SETFG,
                                    st->shell_pgrp);
                        return 1;
                }
                dsh_job_set_state(job, DSH_JOB_RUNNING);
        }
        rc = dsh_wait_pgrp(st, job->pgrp, job->last_pid,
            job->remaining, dsh_job_status(job), 1);
        if (foreground && st->tty_attached) {
                int mode;

                mode = dsys_procctl(SYS_PROCCTL_TTY_GETMODE, 0U);
                if (mode >= 0 && job != 0 &&
                    dsh_job_state(job) == DSH_JOB_STOPPED)
                        dsh_job_set_tty(job, (unsigned int)mode & 07U);
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETFG, st->shell_pgrp);
                if (st->interactive)
                        (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE,
                            SYS_TTY_MODE_RAW);
        }
        if (rc != 1 || dsh_job_state(job) != DSH_JOB_STOPPED)
                dsh_job_release(st, slot);
        return rc;
}

static int
dsh_builtin_wait(struct dsh_state *st, unsigned int argc,
    struct dsh_s6 *argv)
{
        unsigned int i;
        int slot;
        int status;

        if (argc > 2U)
                return 2;
        if (argc == 2U) {
                slot = dsh_job_find(st, argc, argv, 0, 1);
                if (slot == -2)
                        return 2;
                if (slot < 0)
                        return 1;
                return dsh_wait_job_slot(st, (unsigned int)slot, 0);
        }
        status = 0;
        for (i = 0U; i < DSH_MAX_JOBS; ++i)
                if (st->jobs[i])
                        status = dsh_wait_job_slot(st, i, 0);
        return status;
}

static int
dsh_builtin_fg(struct dsh_state *st, unsigned int argc, struct dsh_s6 *argv)
{
        int slot;

        slot = dsh_job_find(st, argc, argv, 0, 0);
        if (slot == -2)
                return 2;
        if (slot < 0)
                return 1;
        return dsh_wait_job_slot(st, (unsigned int)slot, 1);
}

static int
dsh_builtin_bg(struct dsh_state *st, unsigned int argc, struct dsh_s6 *argv)
{
        struct dsh_job *job;
        int slot;

        slot = dsh_job_find(st, argc, argv, 1, 0);
        if (slot == -2)
                return 2;
        if (slot < 0)
                return 1;
        job = st->jobs[slot];
        if (dsys_procctl(SYS_PROCCTL_EVENT_PGRP,
            SYS_EVENT_ARG(job->pgrp, SYS_EVENT_CONT)) < 0)
                return 1;
        dsh_job_set_state(job, DSH_JOB_RUNNING);
        return 0;
}

static int
dsh_pipeline_collect(const struct dsh_node *nodes, unsigned int node,
    unsigned int *stages, unsigned int *countp)
{
        const struct dsh_node *n;

        n = &nodes[node];
        if (n->type == DSH_N_PIPE) {
                if (dsh_pipeline_collect(nodes, n->left, stages, countp) != 0 ||
                    dsh_pipeline_collect(nodes, n->right, stages, countp) != 0)
                        return -1;
                return 0;
        }
        if (n->type != DSH_N_SIMPLE || *countp >= DSH_MAX_ARGS)
                return -1;
        stages[(*countp)++] = node;
        return 0;
}

static void
dsh_pipeline_label(const struct dsh_node *nodes, const unsigned int *stages,
    unsigned int count, struct dsh_s6 *label)
{
        struct dsh_s6 value;
        const struct dsh_s6 *word = &value;
        unsigned int i;
        unsigned int j;

        dsh_s6_clear(label);
        for (i = 0U; i < count && label->len < DSH_S6_MAX_CHARS; ++i) {
                if (i != 0U) {
                        if (dsh_s6_append(label, ' ') != 0 ||
                            dsh_s6_append(label, '!') != 0 ||
                            dsh_s6_append(label, ' ') != 0)
                                return;
                }
                (void)dsh_s6_from_counted(&value, nodes[stages[i]].args[0]);
                for (j = 0U; j < word->len; ++j)
                        if (dsh_s6_append(label, dsh_s6_get(word, j)) != 0)
                                return;
        }
}

struct dsh_emit {
        int fd;
        unsigned int chars;
};

static int
dsh_emit_char(struct dsh_emit *out, int ch)
{
        if (ch < 040 || ch > 0137 || out->chars >= DSH_LINE_MAX_CHARS)
                return -1;
        if (u_putc(out->fd, ch) != 0)
                return -1;
        ++out->chars;
        return 0;
}

static int
dsh_emit_text(struct dsh_emit *out, const char *text)
{
        unsigned int i;

        for (i = 0U; text[i] != 0; ++i)
                if (dsh_emit_char(out, (unsigned char)text[i]) != 0)
                        return -1;
        return 0;
}

static int
dsh_emit_record(struct dsh_emit *out)
{
        if (u_crlf(out->fd) != 0)
                return -1;
        out->chars = 0U;
        return 0;
}

/* Recreate one parsed word without changing expansion or wildcard semantics.
 * literal_mask characters are escaped.  quote_mask-only runs are emitted in
 * double quotes so variables still expand while wildcard/space meaning stays
 * suppressed.  Empty words are explicitly quoted. */
static int
dsh_emit_word(struct dsh_emit *out, const struct dsh_s6 *word,
    const struct dsh_mask *literal_mask, const struct dsh_mask *quote_mask)
{
        unsigned int i;
        int quoted;
        int ch;

        if (word->len == 0U)
                return dsh_emit_text(out, "''");
        if ((quote_mask->bits[0] & DSH_MASK_EMPTY_QUOTE) != 0UL &&
            dsh_emit_text(out, "''") != 0)
                return -1;
        quoted = 0;
        for (i = 0U; i < word->len; ++i) {
                ch = dsh_s6_get(word, i);
                if (dsh_mask_test(literal_mask, i)) {
                        if (quoted) {
                                if (dsh_emit_char(out, '"') != 0)
                                        return -1;
                                quoted = 0;
                        }
                        if (dsh_emit_char(out, '\\') != 0 ||
                            dsh_emit_char(out, ch) != 0)
                                return -1;
                        continue;
                }
                if (dsh_mask_test(quote_mask, i)) {
                        if (!quoted) {
                                if (dsh_emit_char(out, '"') != 0)
                                        return -1;
                                quoted = 1;
                        }
                        if (dsh_emit_char(out, ch) != 0)
                                return -1;
                        continue;
                }
                if (quoted) {
                        if (dsh_emit_char(out, '"') != 0)
                                return -1;
                        quoted = 0;
                }
                if (dsh_emit_char(out, ch) != 0)
                        return -1;
        }
        if (quoted && dsh_emit_char(out, '"') != 0)
                return -1;
        return 0;
}

/* Redirection paths are currently literal in the executor.  Quote the whole
 * path so reparsing in the worker cannot introduce variable/glob semantics. */
static int
dsh_emit_literal_word(struct dsh_emit *out, const struct dsh_s6 *word)
{
        unsigned int i;
        int ch;

        if (dsh_emit_char(out, '\'') != 0)
                return -1;
        for (i = 0U; i < word->len; ++i) {
                ch = dsh_s6_get(word, i);
                if (ch == '\'') {
                        if (dsh_emit_char(out, '\'') != 0 ||
                            dsh_emit_char(out, '\\') != 0 ||
                            dsh_emit_char(out, '\'') != 0 ||
                            dsh_emit_char(out, '\'') != 0)
                                return -1;
                } else if (dsh_emit_char(out, ch) != 0) {
                        return -1;
                }
        }
        return dsh_emit_char(out, '\'');
}

static int dsh_emit_node(struct dsh_emit *out, const struct dsh_node *nodes,
    unsigned int node);

static int
dsh_emit_record_word(struct dsh_emit *out, const kword_t *record)
{
        struct dsh_token arg;

        dsh_record_unpack(record, &arg);
        return dsh_emit_word(out, &arg.text, &arg.literal_mask, &arg.quote_mask);
}

static int
dsh_emit_record_path(struct dsh_emit *out, const kword_t *record)
{
        struct dsh_s6 path;

        (void)dsh_s6_from_counted(&path, record);
        return dsh_emit_literal_word(out, &path);
}

static int
dsh_emit_simple(struct dsh_emit *out, const struct dsh_node *n)
{
        unsigned int i, j;
        struct dsh_s6 value;
        const struct dsh_s6 *word = &value;

        for (i = 0U; i < n->argc; ++i) {
                if (i != 0U && dsh_emit_char(out, ' ') != 0)
                        return -1;
                (void)dsh_s6_from_counted(&value, n->args[i]);
                if ((n->flags & DSH_SUBST_ARG) != 0U &&
                    i == DSH_SUBST_INDEX(n->flags)) {
                        /* The parser stores a bounded worker command, not
                         * a literal argument. Retain the substitution syntax. */
                        if (dsh_emit_text(out, "$(") != 0)
                                return -1;
                        for (j = 0U; j < word->len; ++j)
                                if (dsh_emit_char(out, dsh_s6_get(word, j)) != 0)
                                        return -1;
                        if (dsh_emit_char(out, ')') != 0)
                                return -1;
                } else if (dsh_emit_record_word(out, n->args[i]) != 0)
                        return -1;
        }
        if ((n->flags & DSH_REDIR_IN) != 0U) {
                if (dsh_emit_text(out, " < ") != 0 ||
                    dsh_emit_record_path(out, n->redir[DSH_PATH_IN]) != 0)
                        return -1;
        }
        if ((n->flags & DSH_REDIR_OUT) != 0U) {
                if (dsh_emit_text(out,
                    (n->flags & DSH_REDIR_APPEND) != 0U ? " >> " : " > ") !=
                    0 || dsh_emit_record_path(out, n->redir[DSH_PATH_OUT]) != 0)
                        return -1;
        }
        return 0;
}

static int
dsh_emit_case(struct dsh_emit *out, const struct dsh_node *nodes,
    const struct dsh_node *n)
{
        const struct dsh_node *arm;
        unsigned int index;
        unsigned int i;

        if (dsh_emit_text(out, "CASE ") != 0 ||
            dsh_emit_record_word(out, n->args[0]) != 0 || dsh_emit_text(out, " IN ") != 0)
                return -1;
        index = n->left;
        while (index != DSH_NONE) {
                arm = &nodes[index];
                if (arm->type != DSH_N_CASE_ARM ||
                    dsh_emit_text(out, "WHEN ") != 0)
                        return -1;
                for (i = 0U; i < arm->argc; ++i) {
                        if (i != 0U && dsh_emit_char(out, ' ') != 0)
                                return -1;
                        if (dsh_emit_record_word(out, arm->args[i]) != 0)
                                return -1;
                }
                if (dsh_emit_text(out, " DO ") != 0 ||
                    dsh_emit_node(out, nodes, arm->left) != 0 ||
                    dsh_emit_char(out, ' ') != 0)
                        return -1;
                index = arm->right;
        }
        return dsh_emit_text(out, "ESAC");
}

/* Tiny source-emission programs share the grammar's structural shapes.
 * Printable bytes are literal output. Control bytes visit a child, emit
 * arguments, or end a record. Simple commands and CASE keep their special
 * handlers; unsupported nodes still fail exactly as before. This is an
 * emitter format, not a second evaluator or a serialized AST ABI. */
static int
dsh_emit_node(struct dsh_emit *out, const struct dsh_node *nodes,
    unsigned int node)
{
        static const char *const forms[] = {
                "TRUE",                         /* EMPTY */
                0,                              /* SIMPLE */
                "\001;\006\002",                 /* LIST */
                "\001 AND \002",                 /* AND */
                "\001 OR \002",                  /* OR */
                "\001 ! \002",                   /* PIPE */
                "NOT \001",                     /* NOT */
                "IF \001 THEN \002\003 FI",       /* IF */
                "FOR \004 IN\005 DO \001 DONE",   /* FOR */
                "WHILE \001 DO \002 DONE",        /* WHILE */
                "UNTIL \001 DO \002 DONE",        /* UNTIL */
                "\001 &",                       /* BG */
                0,                              /* SUBST (unsupported) */
                "DEF \004 DO \001 DONE",          /* DEF */
                0,                              /* CASE */
                0,                              /* CASE_ARM */
                "BEGIN \001 END"                 /* GROUP */
        };
        const struct dsh_node *n;
        const char *form;
        unsigned int i;
        int ch;

        if (node == DSH_NONE)
                return -1;
        n = &nodes[node];
        if (n->type == DSH_N_SIMPLE)
                return dsh_emit_simple(out, n);
        if (n->type == DSH_N_CASE)
                return dsh_emit_case(out, nodes, n);
        if ((unsigned int)n->type >= sizeof(forms) / sizeof(forms[0]))
                return -1;
        form = forms[n->type];
        if (form == 0)
                return -1;
        while ((ch = *form++) != 0) {
                switch (ch) {
                case 1:
                case 2:
                        if (dsh_emit_node(out, nodes,
                            ch == 1 ? n->left : n->right) != 0)
                                return -1;
                        break;
                case 3:
                        if (n->extra != DSH_NONE &&
                            (dsh_emit_text(out, " ELSE ") != 0 ||
                            dsh_emit_node(out, nodes, n->extra) != 0))
                                return -1;
                        break;
                case 4:
                        if (dsh_emit_record_word(out, n->args[0]) != 0)
                                return -1;
                        break;
                case 5:
                        for (i = 1U; i < n->argc; ++i) {
                                if (dsh_emit_char(out, ' ') != 0 ||
                                    dsh_emit_record_word(out, n->args[i]) != 0)
                                        return -1;
                        }
                        break;
                case 6:
                        if (dsh_emit_record(out) != 0)
                                return -1;
                        break;
                default:
                        if (dsh_emit_char(out, ch) != 0)
                                return -1;
                        break;
                }
        }
        return 0;
}

static int
dsh_s6_from_text(struct dsh_s6 *s, const char *text)
{
        unsigned int i;

        dsh_s6_clear(s);
        for (i = 0U; text[i] != 0; ++i)
                if (dsh_s6_append(s, (unsigned char)text[i]) != 0)
                        return -1;
        return 0;
}

/* A launched group must be reaped if it cannot be published as a job. */
static void
dsh_cancel_group(struct dsh_state *st, unsigned int pgrp,
    unsigned int last_pid, unsigned int count)
{
        (void)dsys_procctl(SYS_PROCCTL_EVENT_PGRP,
            SYS_EVENT_ARG(pgrp, SYS_EVENT_TERM));
        (void)dsh_wait_pgrp(st, pgrp, last_pid, count, 0U, 0);
}

static int
dsh_publish_background(struct dsh_state *st, unsigned int pgrp,
    unsigned int last_pid, unsigned int count, const struct dsh_s6 *label)
{
        int slot;

        slot = dsh_job_store(st, pgrp, last_pid, count, 0U,
            DSH_JOB_RUNNING, DSH_JOB_TTY_NONE, label);
        if (slot < 0) {
                (void)u_puts(2, "DSH: JOB TABLE FULL");
                (void)u_crlf(2);
                dsh_cancel_group(st, pgrp, last_pid, count);
                return DSH_ERROR;
        }
        (void)u_putc(1, '%');
        (void)u_put_uint(1, (kword_t)((unsigned int)slot + 1U));
        (void)u_crlf(1);
        return 0;
}

static int
dsh_exec_background_group(struct dsh_state *st, const struct dsh_node *nodes,
    const struct dsh_node *group)
{
        struct dsh_s6 path;
        struct dsh_s6 argv[1];
        struct dsh_s6 label;
        struct dsh_emit out;
        kword_t pair;
        int read_fd;
        int write_fd;
        int pid;
        int rc;

        if (dsh_s6_from_text(&path, "/SYSTEM/EXEC/DSH") != 0 ||
            dsh_s6_from_text(&argv[0], "DSH") != 0 ||
            dsh_s6_from_text(&label, "BEGIN") != 0)
                return DSH_ERROR;
        pair = dsys_pipe();
        if (pair == (kword_t)-1)
                return DSH_ERROR;
        read_fd = (int)((pair >> 18U) & 0777777UL);
        write_fd = (int)(pair & 0777777UL);
        rc = dsh_launch_path(st, &path, 1U, argv, 0, read_fd, 1,
            SYS_RUN_PGRP_NEW, 0U, &pid);
        (void)dsys_close(read_fd);
        if (rc != 0) {
                (void)dsys_close(write_fd);
                return rc;
        }
        out.fd = write_fd;
        out.chars = 0U;
        rc = u_text_sink_attach(write_fd);
        if (rc == 0) {
                rc = dsh_emit_node(&out, nodes, group->left);
                if (rc == 0)
                        rc = dsh_emit_record(&out);
                if (u_text_sink_detach() != 0)
                        rc = -1;
        }
        (void)dsys_close(write_fd);
        if (rc != 0) {
                dsh_cancel_group(st, (unsigned int)pid, (unsigned int)pid, 1U);
                return DSH_ERROR;
        }
        return dsh_publish_background(st, (unsigned int)pid,
            (unsigned int)pid, 1U, &label);
}

static int
dsh_exec_pipeline(struct dsh_state *st, const struct dsh_node *nodes,
    unsigned int root, int background)
{
        struct dsh_s6 label;
        unsigned int stages[DSH_MAX_ARGS];
        unsigned int count;
        unsigned int i;
        unsigned int pgrp;
        int prev_read;
        int next_read;
        int next_write;
        int pid;
        int last_pid;
        int rc;
        kword_t pair;

        count = 0U;
        if (dsh_pipeline_collect(nodes, root, stages, &count) != 0 ||
            count == 0U)
                return 126;
        dsh_pipeline_label(nodes, stages, count, &label);
        pgrp = 0U;
        last_pid = -1;
        prev_read = -1;
        for (i = 0U; i < count; ++i) {
                int infd;
                int outfd;
                unsigned int mode = i == 0U ?
                    SYS_RUN_PGRP_NEW : SYS_RUN_PGRP_JOIN;

                next_read = -1;
                next_write = -1;
                if (i + 1U < count) {
                        pair = dsys_pipe();
                        if (pair == (kword_t)-1) {
                                rc = DSH_ERROR;
                                goto pipeline_launch_fail;
                        }
                        next_read = (int)((pair >> 18U) & 0777777UL);
                        next_write = (int)(pair & 0777777UL);
                }
                infd = prev_read >= 0 ? prev_read : 0;
                outfd = next_write >= 0 ? next_write : 1;
                rc = dsh_exec_simple_node(st, &nodes[stages[i]], infd,
                    outfd, 1, mode, pgrp, &pid);
                if (rc != 0) {
                        goto pipeline_launch_fail;
                }
                if (prev_read >= 0)
                        (void)dsys_close(prev_read);
                if (next_write >= 0)
                        (void)dsys_close(next_write);
                prev_read = next_read;
                if (i == 0U) {
                        pgrp = (unsigned int)pid;
                        /* Noninteractive group workers cannot steal the
                         * original shell's foreground TTY ownership. */
                        if (!background && st->interactive &&
                            st->tty_attached) {
                                /* As with FG, mode must be changed while DSH
                                 * is still the foreground owner. */
                                if (st->interactive)
                                        (void)dsys_procctl(
                                            SYS_PROCCTL_TTY_SETMODE,
                                            SYS_TTY_MODE_COOKED);
                                (void)dsys_procctl(SYS_PROCCTL_TTY_SETFG,
                                    pgrp);
                        }
                }
                last_pid = pid;
        }
        if (background)
                return dsh_publish_background(st, pgrp,
                    (unsigned int)last_pid, count, &label);
        rc = dsh_wait_pgrp(st, pgrp, (unsigned int)last_pid, count, 0U, 1);
        if (rc == 1) {
                for (i = 0U; i < DSH_MAX_JOBS; ++i)
                        if (st->jobs[i] && st->jobs[i]->pgrp == pgrp) {
                                (void)dsh_s6_copy(&st->jobs[i]->command,
                                    &label);
                                if (st->interactive && st->tty_attached) {
                                        int mode;

                                        mode = dsys_procctl(
                                            SYS_PROCCTL_TTY_GETMODE, 0U);
                                        if (mode >= 0)
                                                dsh_job_set_tty(st->jobs[i],
                                                    (unsigned int)mode & 07U);
                                }
                                break;
                        }
        }
        if (st->interactive && st->tty_attached)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETFG, st->shell_pgrp);
        if (st->interactive)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE,
                    SYS_TTY_MODE_RAW);
        return rc;

pipeline_launch_fail:
        if (prev_read >= 0)
                (void)dsys_close(prev_read);
        if (next_read >= 0)
                (void)dsys_close(next_read);
        if (next_write >= 0)
                (void)dsys_close(next_write);
        if (pgrp != 0U) {
                /* TERM releases children and their descriptors, but their
                 * process slots remain occupied until their parent WAITs.
                 * Reap all stages that started before the failed launch;
                 * preserve the original launch error in rc.
                 */
                dsh_cancel_group(st, pgrp, (unsigned int)last_pid, i);
        }
        if (!background && st->interactive && st->tty_attached)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETFG,
                    st->shell_pgrp);
        return rc;
}

static int
dsh_exec_loop(struct dsh_state *st, const struct dsh_node *nodes,
    const struct dsh_node *n, int until)
{
        int cond;
        int status;

        status = 0;
        for (;;) {
                cond = dsh_exec_node(st, nodes, n->left);
                if ((!until && cond != 0) || (until && cond == 0))
                        return status;
                status = dsh_exec_node(st, nodes, n->right);
                if (st->exit_requested || st->return_requested)
                        return status;
        }
}

/* Keep expansion scratch out of ordinary structural evaluation frames. */
static int
dsh_expand_record(struct dsh_state *st, const kword_t *record,
    struct dsh_s6 *out, struct dsh_mask *quote)
{
        struct dsh_token arg;

        dsh_record_unpack(record, &arg);
        if (quote != 0)
                return dsh_expand_quoted(st, &arg.text, &arg.literal_mask,
                    &arg.quote_mask, out, quote);
        return dsh_expand_mask(st, &arg.text, &arg.literal_mask, out);
}

static int
dsh_exec_for(struct dsh_state *st, const struct dsh_node *nodes,
    const struct dsh_node *n)
{
        struct dsh_s6 value, name;
        unsigned int i;
        int status;

        (void)dsh_s6_from_counted(&name, n->args[0]);
        status = 0;
        for (i = 1U; i < n->argc; ++i) {
                if (dsh_expand_record(st, n->args[i], &value, 0) != 0 ||
                    dsh_var_set(st, &name, &value, 0) != 0)
                        return DSH_ERROR;
                status = dsh_exec_node(st, nodes, n->left);
                if (st->exit_requested || st->return_requested)
                        return status;
        }
        return status;
}

/* Return the selected arm's body, DSH_NONE for no match, or -1 on
 * expansion failure. Scratch dies before the selected body executes. */
static int
dsh_case_select(struct dsh_state *st, const struct dsh_node *nodes,
    const struct dsh_node *n)
{
        struct dsh_s6 value, pattern;
        struct dsh_mask pattern_quote;
        unsigned int arm, i;

        if (n->argc != 1U ||
            dsh_expand_record(st, n->args[0], &value, 0) != 0)
                return -1;
        arm = n->left;
        while (arm != DSH_NONE) {
                const struct dsh_node *a;

                a = &nodes[arm];
                if (a->type != DSH_N_CASE_ARM)
                        return -1;
                for (i = 0U; i < a->argc; ++i) {
                        if (dsh_expand_record(st, a->args[i], &pattern, &pattern_quote) != 0)
                                return -1;
                        if (dsh_wild_match(&value, &pattern,
                            &pattern_quote))
                                return (int)a->left;
                }
                arm = a->right;
        }
        return (int)DSH_NONE;
}

/* Tail transitions reuse this evaluator frame. Only evaluations whose
 * result must be inspected (conditions and non-final list elements)
 * recurse through the status-publishing boundary. */
static int
dsh_exec_node_raw(struct dsh_state *st, const struct dsh_node *nodes,
    unsigned int node)
{
        const struct dsh_node *n;
        int status;

        for (;;) {
                if (node == DSH_NONE)
                        return DSH_ERROR;
                n = &nodes[node];
                switch (n->type) {
                case DSH_N_EMPTY:
                        return 0;
                case DSH_N_SIMPLE:
                        return dsh_exec_simple_node(st, n, 0, 1, 0,
                            SYS_RUN_PGRP_INHERIT, 0U, 0);
                case DSH_N_LIST:
                case DSH_N_AND:
                case DSH_N_OR:
                case DSH_N_IF:
                        status = dsh_exec_node(st, nodes, n->left);
                        if (st->exit_requested || st->return_requested)
                                return status;
                        if (n->type == DSH_N_AND && status != 0)
                                return status;
                        if (n->type == DSH_N_OR && status == 0)
                                return status;
                        if (n->type == DSH_N_IF && status != 0) {
                                if (n->extra == DSH_NONE)
                                        return 0;
                                node = n->extra;
                        } else
                                node = n->right;
                        break;
                case DSH_N_NOT:
                        return dsh_exec_node(st, nodes, n->left) == 0 ? 1 : 0;
                case DSH_N_FOR:
                        return dsh_exec_for(st, nodes, n);
                case DSH_N_WHILE:
                case DSH_N_UNTIL:
                        return dsh_exec_loop(st, nodes, n,
                            n->type == DSH_N_UNTIL);
                case DSH_N_CASE:
                        status = dsh_case_select(st, nodes, n);
                        if (status < 0)
                                return DSH_ERROR;
                        if ((unsigned int)status == DSH_NONE)
                                return 0;
                        node = (unsigned int)status;
                        break;
                case DSH_N_GROUP:
                        node = n->left;
                        break;
                case DSH_N_PIPE:
                        return dsh_exec_pipeline(st, nodes, node, 0);
                case DSH_N_BG:
                        if (nodes[n->left].type == DSH_N_PIPE ||
                            nodes[n->left].type == DSH_N_SIMPLE)
                                return dsh_exec_pipeline(st, nodes, n->left, 1);
                        if (nodes[n->left].type == DSH_N_GROUP)
                                return dsh_exec_background_group(st, nodes,
                                    &nodes[n->left]);
                        return 126;
                case DSH_N_DEF:
                        return dsh_define_function(st, nodes, n);
                case DSH_N_SUBST:
                        return 126;
                default:
                        return DSH_ERROR;
                }
        }
}

/* $? is the status of the most recently executed command, not merely the
 * status of the last complete input record.  Keep the update at the evaluator
 * boundary so LIST/AND/OR/loop/function recursion all observe the immediately
 * preceding command without duplicating status assignments in every AST case. */
static int
dsh_exec_node(struct dsh_state *st, const struct dsh_node *nodes,
    unsigned int node)
{
        int status;

        status = dsh_exec_node_raw(st, nodes, node);
        st->status = (unsigned int)status;
        return status;
}

static int
dsh_script_depth(struct dsh_script *script, const dsh_record *tokens,
    unsigned int ntokens)
{
        unsigned int i;
        int depth;

        depth = (int)script->depth;
        for (i = 0U; i < ntokens; ++i) {
                unsigned int kw = dsh_record_kw(tokens[i]);
                if (kw >= DSH_K_IF && kw <= DSH_K_BEGIN)
                        ++depth;
                else if (kw >= DSH_K_FI && kw <= DSH_K_END) {
                        --depth;
                        if (depth < 0)
                                return DSH_E_SYNTAX;
                }
        }
        script->depth = (unsigned int)depth;
        return DSH_OK;
}

void
dsh_script_init(struct dsh_script *script)
{
        if (script == 0)
                return;
        dsh_heap_free((kword_t *)script->tokens);
        script->tokens = 0;
        script->words = 0U;
        script->ntokens = 0U;
        script->depth = 0U;
}

/* Count with the same lexer used to fill the arena. Only actual tokens
 * plus the inter-line separator are allocated. The count pass uses a
 * single temporary token and no I/O. Preserve unfinished source on error. */
static int
dsh_script_append(struct dsh_script *script, const struct dsh_line *line)
{
        dsh_record *tokens;
        kword_t *payload, *old;
        unsigned int base, count, actual, i, words, actual_words, total;
        int rc;

        base = script->ntokens;
        if (base != 0U) {
                if (base >= DSH_SCRIPT_MAX_TOKENS)
                        return DSH_E_OVERFLOW;
                ++base;
        }
        rc = dsh_lex_s6_line(line, 0, DSH_SCRIPT_MAX_TOKENS - base,
            &count, 0, 0, &words);
        if (rc != DSH_OK || count == 0U)
                return rc;
        total = script->words + words + (base != 0U);
        tokens = script->tokens;
        if (!dsh_heap_grow((kword_t *)tokens, base + count + total)) {
                tokens = (dsh_record *)dsh_heap_alloc(base + count + total);
                if (tokens == 0)
                        return DSH_E_OVERFLOW;
        }
        payload = (kword_t *)(tokens + base + count);
        old = 0;
        if (base != 0U) {
                old = (kword_t *)(script->tokens + script->ntokens);
                /* Copy backwards: index growth moves the old payload
                 * upwards if the allocation stayed at the same address. */
                i = script->words;
                while (i != 0U) {
                        --i;
                        payload[i] = old[i];
                }
                for (i = 0U; i < script->ntokens; ++i)
                        tokens[i] = payload + (script->tokens[i] - old);
                tokens[base - 1U] = payload + script->words;
                *tokens[base - 1U] = (kword_t)DSH_T_SEMI << DSH_RECORD_TYPE_SHIFT;
        }
        rc = dsh_lex_s6_line(line, tokens + base, count, &actual, 0,
            payload + script->words + (base != 0U), &actual_words);
        if (rc != DSH_OK || actual != count || actual_words != words) {
                if (tokens != script->tokens)
                        dsh_heap_free((kword_t *)tokens);
                else {
                        /* Restore the old index and payload on fill error. */
                        for (i = 0U; i < script->ntokens; ++i)
                                tokens[i] = old + (tokens[i] - payload);
                        for (i = 0U; i < script->words; ++i)
                                old[i] = payload[i];
                        dsh_heap_trim((kword_t *)tokens,
                            script->ntokens + script->words);
                }
                return rc != DSH_OK ? rc : DSH_E_ARG;
        }
        if (tokens != script->tokens)
                dsh_heap_free((kword_t *)script->tokens);
        script->tokens = tokens;
        script->ntokens = base + count;
        script->words = total;
        return DSH_OK;
}

/* Compact live payload in address order. All argv indices occupy the
 * consumed prefix, while redirections refer directly to their records.
 * Each source record belongs to exactly one argument or redirection.
 * Move only downwards, and never move the index prefix. At most 32
 * references are examined per pass, no extra array or allocation. */
static void
dsh_trim_records(dsh_record *tokens, unsigned int count,
    unsigned int arg_used, struct dsh_node *nodes, unsigned int used)
{
        kword_t *read, *write, *p;
        dsh_record *ref, *candidate;
        unsigned int i, j, n;

        read = (kword_t *)(tokens + count);
        write = (kword_t *)(tokens + arg_used);
        for (;;) {
                ref = 0;
                for (i = 0U; i < arg_used; ++i)
                        if (tokens[i] >= read &&
                            (ref == 0 || tokens[i] < *ref))
                                ref = &tokens[i];
                for (i = 0U; i < used; ++i)
                        for (j = 0U; j < 2U; ++j) {
                                candidate = &nodes[i].redir[j];
                                if (*candidate != 0 && *candidate >= read &&
                                    (ref == 0 || *candidate < *ref))
                                        ref = candidate;
                        }
                if (ref == 0)
                        break;
                p = *ref;
                n = dsh_record_copy(p, write);
                *ref = write;
                read = p + n;
                write += n;
        }
        dsh_heap_trim((kword_t *)tokens,
            (unsigned int)(write - (kword_t *)tokens));
}

static int
dsh_script_execute(struct dsh_state *st, struct dsh_script *script,
    int *status)
{
        struct dsh_script *saved_workspace;
        struct dsh_node *arena;
        dsh_record *tokens;
        unsigned int base, root, used, arg_used, capacity, remaining, count;
        int rc;

        if (script->ntokens == 0U) {
                dsh_script_init(script);
                *status = 0;
                return DSH_OK;
        }
        base = dsh_nodes_active;
        if (base >= DSH_PARSE_MAX_NODES)
                return DSH_E_OVERFLOW;
        remaining = DSH_PARSE_MAX_NODES - base;
        /* A separator can produce a background and a list node. Twice
         * the token count is a safe upper bound; the global node limit
         * remains unchanged. One argument record per token suffices.
         */
        capacity = script->ntokens * 2U;
        if (capacity > remaining)
                capacity = remaining;
        arena = dsh_ast_alloc(capacity, 0U);
        if (arena == 0)
                return DSH_E_OVERFLOW;
        /* Transfer the input arena to the AST. Nested execution can use
         * the emptied script descriptor without touching live arguments. */
        tokens = script->tokens;
        count = script->ntokens;
        rc = dsh_parse_tokens(tokens, count, arena,
            capacity, tokens, &root, &used, &arg_used);
        script->tokens = 0;
        dsh_script_init(script);
        if (rc == DSH_OK) {
                /* Reclaim dead syntax and node slack before expansion.
                 * The index remains stable; compact record pointers are
                 * adjusted before any nested execution can borrow them. */
                dsh_heap_trim((kword_t *)arena, used *
                    (sizeof(*arena) / sizeof(kword_t)));
                dsh_trim_records(tokens, count, arg_used, arena, used);
                dsh_nodes_active = base + used;
                saved_workspace = dsh_script_workspace;
                dsh_script_workspace = script;
                *status = dsh_exec_node(st, arena, root);
                dsh_script_workspace = saved_workspace;
                dsh_nodes_active = base;
                st->status = (unsigned int)*status;
        }
        dsh_heap_free((kword_t *)arena);
        dsh_heap_free((kword_t *)tokens);
        return rc;
}

int
dsh_script_feed(struct dsh_state *st, struct dsh_script *script,
    const struct dsh_line *line, int *status, unsigned int *need_more)
{
        unsigned int old, base;
        int rc;

        if (st == 0 || script == 0 || line == 0 || status == 0 ||
            need_more == 0)
                return DSH_E_ARG;
        *need_more = 0U;
        *status = (int)st->status;
        old = script->ntokens;
        rc = dsh_script_append(script, line);
        if (rc != DSH_OK)
                return rc;
        if (old == script->ntokens) {
                *need_more = script->depth != 0U;
                return DSH_OK;
        }
        base = old + (old != 0U);
        rc = dsh_script_depth(script, &script->tokens[base],
            script->ntokens - base);
        if (rc != DSH_OK)
                return rc;
        if (script->depth != 0U) {
                *need_more = 1U;
                return DSH_OK;
        }
        rc = dsh_script_execute(st, script, status);
        return rc;
}

int
dsh_script_finish(struct dsh_state *st, struct dsh_script *script,
    int *status)
{
        if (st == 0 || script == 0 || status == 0)
                return DSH_E_ARG;
        if (script->depth != 0U)
                return DSH_E_SYNTAX;
        return dsh_script_execute(st, script, status);
}

/* -C and -S share the interactive script's one token arena and the
 * same AST allocator. No second 32-token array on the user stack. */
int
dsh_execute_line(struct dsh_state *st, const struct dsh_line *line,
    struct dsh_script *script)
{
        int status;
        int rc;

        dsh_script_init(script);
        rc = dsh_script_append(script, line);
        if (rc == DSH_OK)
                rc = dsh_script_execute(st, script, &status);
        dsh_script_init(script);
        if (rc == DSH_OK)
                return status;
        (void)u_puts(2, "DSH: SYNTAX");
        (void)u_crlf(2);
        return DSH_ERROR;
}
