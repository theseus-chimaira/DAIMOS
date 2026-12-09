#include "dsh.h"
#include "dsh_lex.h"
#include "dsh_postfix_v197.h"
#if !DSH_MINIMAL_PROFILE
static int dsh_here_valid(const kword_t *);
#endif
#include "dsh_pipe_ir_v140.h"
#include "text.h"
#include "dsh_heap.h"
#include "s6_getopt-v1.h"


#define DSH_REC_WORDS (DSH_S6_MAX_WORDS + 1U)
#define DSH_RUN_WORDS 192U
/* Internal launch mode; never sent as a RUN process-group flag. */
#define DSH_REPLACE 3U
#define DSH_PIPE_MAX_STAGES ((DSH_PARSE_MAX_NODES + 1U) / 2U)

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

/* Short requests and synchronous path operations share fixed scratch.
 * Wide RUN requests allocate only their preflight size, never 192 words
 * unconditionally. No nested shell evaluation occurs while it is live. */
#define dsh_run_block (dsh_transient_v43.run)
/* Path syscalls and RUN consume their input synchronously. A path record
 * is never live while constructing the RUN request (path is an s6 value). */
#define dsh_path_record dsh_run_block
/* AST memory is acquired for the actual parse, not charged to every shell
 * process at EXEC time.  Nested evaluation retains its own live arena. */
static unsigned int dsh_nodes_active;
static unsigned int dsh_pipeline_worker_active;
#if DSH_MINIMAL_PROFILE
/* Top-level background group worker: separate from pipeline TTY rules. */
static unsigned int dsh_background_group_active;
#endif
static int dsh_launch_pipeline_worker(struct dsh_state *,unsigned int,
    kword_t **,unsigned int,unsigned int,int *,int,const kword_t *,unsigned int);
static struct dsh_script *dsh_script_workspace;

/* Low 16 bits track executor-owned FILEs, not inherited descriptors.
 * A failed standard-stream rollback sets the spare bit. The evaluator
 * then terminates instead of executing another command with damaged FDs. */
#define DSH_FD_BROKEN 0200000U
static unsigned int dsh_owned_fds;

static int
dsh_fd_own(int fd)
{
        if (fd >= 0)
                dsh_owned_fds |= 1U << fd;
        return fd;
}

int
dsh_fd_close(int fd)
{
        int rc = dsys_close(fd);
        if (rc == 0)
                dsh_owned_fds &= ~(1U << fd);
        else if (fd < 3)
                dsh_owned_fds |= DSH_FD_BROKEN;
        return rc;
}

/* OPEN/DUP/PIPE use the lowest free slot. Keep private descriptors
 * above stderr even when the caller inherited a closed standard stream.
 * DUP2(fd,fd) is a nonmutating descriptor-presence check. The shell is
 * single-threaded, so an absent slot remains absent until our DUP2. */
static int
dsh_fd_private(int fd)
{
        int dest;

        dsh_fd_own(fd);
        if (fd < 0 || fd >= 3)
                return fd;
        for (dest = 3; dest < 16; ++dest)
                if (dsys_dup2(dest, dest) < 0)
                        break;
        if (dest < 16 && dsys_dup2(fd, dest) == dest) {
                dsh_fd_own(dest);
                if (dsh_fd_close(fd) == 0)
                        return dest;
                (void)dsh_fd_close(dest);
        } else
                (void)dsh_fd_close(fd);
        return -1;
}

int
dsh_fd_open(kword_t *path, unsigned int flags)
{
        if (dsh_owned_fds & DSH_FD_BROKEN)
                return -1;
        return dsh_fd_private(dsys_open(path, flags));
}

static int
dsh_fd_dup(int fd)
{
        return dsh_fd_private(dsys_dup(fd));
}

static kword_t
dsh_fd_pipe(void)
{
        kword_t pair;
        int r, w;
        if (dsh_owned_fds & DSH_FD_BROKEN)
                return (kword_t)-1;
        pair = dsys_pipe();
        if (pair == (kword_t)-1)
                return pair;
        r = (int)(pair >> 18U);
        w = (int)(pair & 0777777UL);
        dsh_fd_own(w);
        r = dsh_fd_private(r);
        if (r < 0) {
                (void)dsh_fd_close(w);
                return (kword_t)-1;
        }
        w = dsh_fd_private(w);
        if (w < 0) {
                (void)dsh_fd_close(r);
                return (kword_t)-1;
        }
        return ((kword_t)r << 18U) | (kword_t)w;
}

int
dsh_fd_status(struct dsh_state *st, int rc)
{
        if (dsh_owned_fds & DSH_FD_BROKEN) {
                st->exit_requested = 1U;
                st->exit_status = DSH_ERROR;
                return DSH_ERROR;
        }
        return rc;
}


static const kword_t *
ir58_arg(const kword_t *node, unsigned int i)
{
        node=PF62_START(node);
        while(i--)
                node += dsh_record_words(node);
        return node;
}

struct dsh_function_store {
        /* Counted name follows the postfix root. Null means free.
         * The preceding root owns the span and node count, so neither
         * a second allocation pointer nor a cached count is needed. */
        const kword_t *name;
};

static struct dsh_function_store dsh_functions[DSH_MAX_FUNCS];
/* Function definitions are optional: no persistent IR before first DEF. */
static unsigned int dsh_function_nodes_used;

static int dsh_s6_from_text(struct dsh_s6 *s, const char *text);
static int dsh_wild_match(const struct dsh_s6 *value,
    const struct dsh_s6 *pattern, const struct dsh_mask *quote_mask);
static int dsh_job_store(struct dsh_state *st,
    const struct dsh_job_progress *progress,const struct dsh_s6 *command);
static int dsh_builtin_jobs(struct dsh_state *st, unsigned int argc);
static int dsh_builtin_wait(struct dsh_state *st, unsigned int argc, kword_t **argv);
static int dsh_builtin_fg(struct dsh_state *st, unsigned int argc, kword_t **argv);
static int dsh_builtin_bg(struct dsh_state *st, unsigned int argc, kword_t **argv);
static int dsh_execute_counted_file(struct dsh_state *st, kword_t *path);
static int dsh_exec_node(struct dsh_state *st,
    const kword_t *root);

/* Definitions fill the first vacant slot and never delete a slot.
 * Replacement publishes only after successful allocation and copy.
 * The occupied slots therefore form a dense prefix. Return a match
 * or its vacant insertion slot; lookup-only callers check the name. */
static struct dsh_function_store *
dsh_find_function(const struct dsh_s6 *name)
{
        struct dsh_function_store *slot;
        for (slot = dsh_functions; slot != dsh_functions+DSH_MAX_FUNCS; ++slot) {
                if (!slot->name)
                        return slot;
                if (dsh_s6_equal_record(name, slot->name))
                        return slot;
        }
        return 0;
}

/* Both definitions and admitted worker functions own exactly one
 * postfix body plus a plain counted name. Publish only after copying. */
static int
dsh_store_function_v213(struct dsh_function_store *slot,
    const kword_t *root,const kword_t *name)
{
        int words=PF62_SPAN(*root), needed=PF62_COUNT(*root);
        int old=slot->name?PF62_COUNT(slot->name[-1]):0;
        const kword_t *start=PF62_START(root);
        kword_t *body;
        int i;

        if((int)dsh_function_nodes_used-old+needed>DSH_FUNC_MAX_NODES)
                return DSH_ERROR;
        body=dsh_heap_alloc(words+dsh_record_words(name));
        if(!body) return DSH_ERROR;
        for(i=0;i<words;++i) body[i]=start[i];
        (void)dsh_record_copy(name,body+words);
        if(old) dsh_heap_free((kword_t *)PF62_START(slot->name-1));
        slot->name=body+words;
        dsh_function_nodes_used=dsh_function_nodes_used-old+needed;
        return 0;
}

static int
dsh_define_function(struct dsh_state *st,const kword_t *n)
{
        struct dsh_s6 name;
        const kword_t *root;
        struct dsh_function_store *slot;
        if(!PF62_ARGC(*n) || !(root=pf62_child(n,0U)) ||
            dsh_s6_from_counted(&name,ir58_arg(n,0))) return DSH_ERROR;
        slot=dsh_find_function(&name);
        if(!slot || (slot->name && st->call_depth)) return DSH_ERROR;
        return dsh_store_function_v213(slot,root,(const kword_t *)&name);
}

/* Loop control is local to the active script/function frame. A positive
 * request breaks N loops; a negative request continues the Nth loop.
 * Every crossed loop consumes exactly one level. No nonlocal jump can
 * bypass an evaluator's FILE, argv, or script cleanup. */
static unsigned int dsh_loop_depth;
static int dsh_loop_request;

static int
dsh_flow_pending(const struct dsh_state *st)
{
        return st->exit_requested || st->return_requested || dsh_loop_request;
}

/* 0: ordinary evaluation, 1: continue this loop, -1: leave this loop. */
static int
dsh_loop_flow(const struct dsh_state *st)
{
        if (st->exit_requested || st->return_requested)
                return -1;
        if (dsh_loop_request < 0)
                return ++dsh_loop_request == 0 ? 1 : -1;
        if (dsh_loop_request > 0) {
                --dsh_loop_request;
                return -1;
        }
        return 0;
}

/* Four explicit locals per function frame; saved descriptors own their
 * original payloads until unwind. An unset local reserves its slot and
 * name, so restoration never allocates and cannot fail under pressure. */
#define DSH_LOCAL_MAX 4U
struct dsh_local_save {
        unsigned int slot;
        struct dsh_var old;
        unsigned int opt_offset;
};
struct dsh_local_frame {
        unsigned int used;
        struct dsh_local_save saved[DSH_LOCAL_MAX];
};
static struct dsh_local_frame *dsh_local_frame;
static unsigned int dsh_opt_offset;

static void
dsh_local_restore(struct dsh_state *st, struct dsh_local_frame *frame)
{
        struct dsh_local_save *save;
        struct dsh_var *var;
        while (frame->used != 0U) {
                save = &frame->saved[--frame->used];
                var = &st->vars[save->slot];
                dsh_heap_free(DSH_VAR_PAYLOAD(var));
                *var = save->old;
                if (save->opt_offset != (unsigned int)-1)
                        dsh_opt_offset = save->opt_offset;
        }
}

/* READ, GETOPTS and LOCAL admit the same named-variable grammar.
 * Bare assignment/export retain their existing separate name contract. */
static int
dsh_name_valid_v208(const struct dsh_s6 *name)
{
        unsigned int i;
        int ch;
        if (!name->len) return 0;
        for (i=0U;i<name->len;++i) {
                ch=dsh_s6_get(name,i);
                if (!(ch>='A' && ch<='Z') && ch!='_' &&
                    !(i && ch>='0' && ch<='9')) return 0;
        }
        return 1;
}

static int
dsh_local_set(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        struct dsh_local_frame *frame=dsh_local_frame;
        struct dsh_local_save *save;
        struct dsh_var *var;
        struct dsh_s6 name,value;
        unsigned int i,slot;

        if (!frame || frame->used>=DSH_LOCAL_MAX || argc<2U || argc>3U ||
            dsh_s6_from_counted(&name,argv[1]) || !dsh_name_valid_v208(&name))
                return DSH_ERROR;
        dsh_s6_clear(&value);
        if (argc==3U && dsh_s6_from_counted(&value,argv[2]))
                return DSH_ERROR;
        var=dsh_var_slot_v208(st,&name);
        if (!var) return DSH_ERROR;
        slot=(unsigned int)(var-st->vars);
        for (i=0U;i<frame->used;++i)
                if (frame->saved[i].slot==slot) return DSH_ERROR;
        save=&frame->saved[frame->used];
        save->slot=slot;
        save->old=*var;
        if (dsh_var_shadow_v208(var,&name,&value)) return DSH_ERROR;
        ++frame->used;
        save->opt_offset=(unsigned int)-1;
        if (dsh_s6_eq_text(&name,"OPTIND")) {
                save->opt_offset=dsh_opt_offset;
                dsh_opt_offset=0U;
        }
        return 0;
}

static int
dsh_exec_function(struct dsh_state *st, const struct dsh_function_store *fn,
    unsigned int argc, kword_t **argv)
{
        kword_t **saved_counted;
        unsigned int saved_argc;
        int status;
        unsigned int saved_depth;
        struct dsh_local_frame frame;
        struct dsh_local_frame *saved_frame;

        if (st->call_depth >= DSH_FUNC_MAX_CALLS || argc == 0U)
                return DSH_ERROR;
        saved_argc = st->argc;
        saved_counted = st->counted_args;
        /* The caller owns argv until evaluation returns. SHIFT changes
         * only this view, never the outer argument records. $0 retains
         * the shell or script identity across function calls. */
        st->counted_args = argv + 1U;
        st->argc = argc - 1U;
        frame.used = 0U;
        saved_frame = dsh_local_frame;
        dsh_local_frame = &frame;
        ++st->call_depth;
        st->return_requested = 0U;
        st->return_status = 0U;
        saved_depth = dsh_loop_depth;
        dsh_loop_depth = 0U;
        status = dsh_exec_node(st, fn->name-1U);
        dsh_loop_depth = saved_depth;
        if (st->return_requested) {
                status = (int)st->return_status;
                st->return_requested = 0U;
        }
        dsh_local_restore(st, &frame);
        dsh_local_frame = saved_frame;
        --st->call_depth;
        st->counted_args = saved_counted;
        st->argc = saved_argc;
        return status;
}

/* Stable function slots, three bits per handler (0 = default). No copied
 * handler body and no asynchronous user callback. Pending events coalesce. */
static unsigned int dsh_trap_slots, dsh_trap_mask, dsh_trap_pending;
#define DSH_TRAP_BUSY 010U
#define DSH_WAIT_INTERRUPTED (-3)

static unsigned int
dsh_trap_mode(unsigned int mask)
{
        return mask & 1U ? SYS_TTY_MODE_SIGNALS : SYS_TTY_MODE_RAW;
}

/* Drain only when registered; GETEVENTS also returns nonfatal job notices,
 * which DSH observes through WAIT, not through the event bitmap. */
int
dsh_trap_collect(void)
{
        int events;
        if (dsh_trap_mask == 0U)
                return 0;
        events = dsys_procctl(SYS_PROCCTL_GETEVENTS, 0U);
        if (events < 0)
                return 0;
        events &= (int)dsh_trap_mask;
        dsh_trap_pending |= (unsigned int)events;
        return events != 0;
}

static int
dsh_trap_set(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        struct dsh_s6 name;
        const struct dsh_function_store *fn;
        unsigned int event, slot = 0U, mask, shift, oldmode, newmode;

        if (argc != 3U || dsh_s6_from_counted(&name, argv[1]) != 0)
                return DSH_ERROR;
        if (dsh_s6_eq_text(&name, "INT")) event = 0U;
        else if (dsh_s6_eq_text(&name, "TERM")) event = 1U;
        else if (dsh_s6_eq_text(&name, "HUP")) event = 2U;
        else if (dsh_s6_eq_text(&name, "EXIT")) event = 3U;
        else return DSH_ERROR;
        if (dsh_s6_from_counted(&name, argv[2]) != 0)
                return DSH_ERROR;
        if (!dsh_s6_eq_text(&name, "-")) {
                fn = dsh_find_function(&name);
                if (fn == 0 || !fn->name)
                        return DSH_ERROR;
                slot = (unsigned int)(fn - dsh_functions) + 1U;
        }
        if (event < 3U) {
                mask = dsh_trap_mask & ~(1U << event);
                if (slot) mask |= 1U << event;
                oldmode = dsh_trap_mode(dsh_trap_mask);
                newmode = dsh_trap_mode(mask);
                if (st->interactive && oldmode != newmode &&
                    dsys_procctl(SYS_PROCCTL_TTY_SETMODE,newmode) != (int)newmode)
                        return DSH_ERROR;
                if (dsys_procctl(SYS_PROCCTL_EVENTMASK,mask) < 0) {
                        if (st->interactive && oldmode != newmode)
                                (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE,oldmode);
                        return DSH_ERROR;
                }
                dsh_trap_mask = mask;
                if (!slot) dsh_trap_pending &= ~(1U << event);
        }
        shift = 3U * event;
        dsh_trap_slots = (dsh_trap_slots & ~(7U << shift)) | (slot << shift);
        return 0;
}

/* Execute with an empty positional view. Preserve $? and loop/function
 * ownership; EXIT requested by a handler remains an explicit shell exit. */
static void
dsh_trap_call(struct dsh_state *st, unsigned int event)
{
        unsigned int slot, status = st->status;
        kword_t *argv[1];
        slot = (dsh_trap_slots >> (3U * event)) & 7U;
        if (slot == 0U) return;
        argv[0] = (kword_t *)dsh_functions[slot - 1U].name;
        (void)dsh_exec_function(st, &dsh_functions[slot - 1U], 1U, argv);
        st->status = status;
}

int
dsh_trap_poll(struct dsh_state *st)
{
        unsigned int todo, event;
        (void)dsh_trap_collect();
        if ((dsh_trap_pending & DSH_TRAP_BUSY) || dsh_flow_pending(st) ||
            st->call_depth >= DSH_FUNC_MAX_CALLS)
                return 0;
        todo = dsh_trap_pending & 7U;
        if (!todo) return 0;
        dsh_trap_pending |= DSH_TRAP_BUSY;
        /* HUP, INT, TERM in native priority order; one batch per boundary. */
        for (event = 3U; event != 0U && !st->exit_requested; --event) {
                unsigned int e = event == 3U ? 2U : 2U - event;
                if (todo & (1U << e)) {
                        dsh_trap_pending &= ~(1U << e);
                        dsh_trap_call(st,e);
                }
        }
        dsh_trap_pending &= ~DSH_TRAP_BUSY;
        return 1;
}

int
dsh_trap_finish(struct dsh_state *st, int status)
{
        if (st->exit_requested) status = (int)st->exit_status;
        st->exit_requested = 0U;
        st->status = (unsigned int)status;
        (void)dsh_trap_poll(st);
        if (st->exit_requested) status = (int)st->exit_status;
        st->exit_requested = 0U;
        st->status = (unsigned int)status;
        dsh_trap_pending |= DSH_TRAP_BUSY;
        dsh_trap_call(st,3U);
        dsh_trap_slots &= 0777U; /* EXIT is one-shot, including re-registration. */
        dsh_trap_pending &= ~DSH_TRAP_BUSY;
        return st->exit_requested ? (int)st->exit_status : status;
}

/* Both fixed strings and packed alias records expose raw SIXBIT words.
 * Callers bound the range to the source length; destination is disjoint. */
static int
dsh_copy_range_v200(struct dsh_s6 *dst, const kword_t *words,
    unsigned int first, unsigned int last)
{
        if (first>last || last>DSH_S6_MAX_CHARS)
                return -1;
        dsh_s6_clear(dst);
        dst->len=last-first;
        u_s6_slice(dst->words,words,first,dst->len);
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

/* All shell assignments of OPTIND, including an assignment of its current
 * value, reset the partial-option cursor. The scanner itself owns no state. */


int
dsh_assign_var(struct dsh_state *st, const struct dsh_s6 *name,
    const struct dsh_s6 *value, int exported)
{
        int rc = dsh_var_set(st, name, value, exported);
        if (rc == 0 && dsh_s6_eq_text(name, "OPTIND"))
                dsh_opt_offset = 0U;
        return rc;
}

static int
dsh_unset_var(struct dsh_state *st, const struct dsh_s6 *name)
{
        int rc = dsh_var_unset(st, name);
        if (rc == 0 && dsh_s6_eq_text(name, "OPTIND"))
                dsh_opt_offset = 0U;
        return rc;
}

/* Adapt the borrowed shell argument view without copying any payload. */
static const struct s6opt_word *
dsh_opt_word(kword_t **args, unsigned int count,
    unsigned int index, struct s6opt_word *word)
{
        if (index >= count)
                return 0;
        word->len = (unsigned int)args[index][0];
        word->words = args[index] + 1U;
        return word;
}

/* GETOPTS is a shell adapter, not another option scanner. Only publication
 * and diagnostics depend on shell variables and native standard streams. */
/* Emit one complete diagnostic record. Native regular files and word
 * pipes do not accept terminal WRITECHAR text as an S6REC line. */
static void
dsh_diagnostic(const char *prefix,const struct dsh_s6 *suffix)
{
        kword_t rec[1U+(DSH_S6_MAX_CHARS+32U+5U)/6U];
        unsigned int i,n=0U;
        int ch;
        if (dsys_isatty(2)>=0) {
                (void)u_puts(2,prefix);
                (void)dsh_s6_put(2,suffix);
                (void)u_crlf(2);
                return;
        }
        (void)u_text_sink_flush();
        for (i=0U;i<sizeof(rec)/sizeof(rec[0]);++i) rec[i]=0;
        for (i=0U;prefix[i];++i,++n)
                rec[1U+n/6U]|=(kword_t)(prefix[i]-040)<<(30U-6U*(n%6U));
        for (i=0U;i<suffix->len;++i,++n) {
                ch=dsh_s6_get(suffix,i);
                rec[1U+n/6U]|=(kword_t)(ch-040)<<(30U-6U*(n%6U));
        }
        rec[0]=(1UL<<30U)|n;
        (void)u_write_words_all(2,rec,1U+(n+5U)/6U);
}

static int
dsh_getopts(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        struct dsh_s6 name, value, special;
        struct s6opt_word spec, word, next;
        struct s6opt_result r;
        const kword_t *v;
        unsigned int vlen;
        kword_t **args;
        unsigned int count, index;
        int ch, kind;

        if (argc < 3U || dsh_s6_from_counted(&name, argv[2]) != 0 ||
            !dsh_name_valid_v208(&name) || dsh_s6_eq_text(&name, "OPTIND") ||
            dsh_s6_eq_text(&name, "OPTARG"))
                return 2;
        /* Both special names fit in one packed word. */
        dsh_s6_clear(&special);
        special.len = 6U;
        special.words[0] = 0576064515644UL;
        v = dsh_var_view_v209(st, &special, &vlen);
        index = 1U;
        if (v != 0) {
                ch = u_s6_uint(v, vlen, 0U, 10U, DSH_MAX_ARGS + 1U);
                if (ch <= 0)
                        return 2;
                index = (unsigned int)ch;
        }
        args = argc > 3U ? argv + 3U : st->counted_args;
        count = argc > 3U ? argc - 3U : st->argc;
        spec.words = argv[1] + 1U;
        spec.len = (unsigned int)argv[1][0];
        r.offset = v == 0 ? 0U : dsh_opt_offset;
        kind = s6_getopt_v1(&spec,
            dsh_opt_word(args, count, index - 1U, &word),
            dsh_opt_word(args, count, index, &next), &r);
        if (kind == S6OPT_BAD)
                return 2;
        index += r.advance;
        dsh_s6_clear(&value);
        if (r.arg.words != 0) {
                value.len = r.arg.len;
                u_s6_slice(value.words, r.arg.words, r.first, r.arg.len);
        } else if (kind == S6OPT_UNKNOWN || kind == S6OPT_MISSING) {
                if (r.silent)
                        (void)dsh_s6_append(&value, r.option);
                else {
                        (void)dsh_s6_append(&value,r.option);
                        dsh_diagnostic(kind == S6OPT_UNKNOWN ?
                            "GETOPTS: UNKNOWN OPTION: " : "GETOPTS: MISSING ARGUMENT: ",&value);
                }
                r.option = r.silent && kind == S6OPT_MISSING ? ':' : '?';
        }
        /* A present but empty option value is not an unset OPTARG. */
        special.words[0] = 0576064416247UL;
        if (r.arg.words != 0 || (r.silent && kind >= S6OPT_UNKNOWN)) {
                if (dsh_var_set(st, &special, &value, -1) != 0)
                        return 2;
        } else if (dsh_var_unset(st, &special) != 0)
                return 2;
        dsh_s6_clear(&value);
        (void)dsh_s6_append(&value, r.option);
        if (dsh_var_set(st, &name, &value, -1) != 0)
                return 2;
        special.words[0] = 0576064515644UL;
        dsh_s6_clear(&value);
        if (index >= 10U)
                (void)dsh_s6_append(&value, '0' + (int)(index / 10U));
        (void)dsh_s6_append(&value, '0' + (int)(index % 10U));
        if (dsh_var_set(st, &special, &value, -1) != 0)
                return 2;
        dsh_opt_offset = r.offset;
        return kind == S6OPT_END;
}

/* EXPORT, ALIAS and bare assignments use the same split.
 * Callers retain their own policy for empty names and missing '='. */
static int
dsh_split_assignment(const struct dsh_s6 *word, unsigned int eq,
    struct dsh_s6 *name, struct dsh_s6 *value)
{
        if (dsh_copy_range_v200(name, word->words, 0U, eq) != 0 ||
            dsh_copy_range_v200(value, word->words, eq + 1U, word->len) != 0)
                return -1;
        return 0;
}

/* Numeric builtins borrow a validated plain counted argv record. */
static int
dsh_parse_octal(const kword_t *s, unsigned int *vp)
{
        int v;
        if (s[0] > 3U)
                return -1;
        v = u_s6_uint(s+1, (unsigned int)s[0], 0U, 8U, 0777U);
        if (v < 0)
                return -1;
        *vp = (unsigned int)v;
        return 0;
}

static int
dsh_parse_uint(const kword_t *s, unsigned int first, unsigned int *vp)
{
        int v;
        /* Preserve the former prefix guard, including the final digit. */
        v = u_s6_uint(s+1, (unsigned int)s[0], first, 10U, 077777U * 10U + 9U);
        if (v < 0)
                return -1;
        *vp = (unsigned int)v;
        return 0;
}

static int
dsh_builtin_source(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        kword_t **saved_counted;
        unsigned int savedc;
        int rc;
        unsigned int saved_depth;

        if (argc < 2U)
                return 2;
        savedc = st->argc;
        saved_counted = st->counted_args;
        /* Without explicit arguments, inherit the caller's view. In
         * either case the caller's complete view is restored on return. */
        if (argc > 2U) {
                st->counted_args = argv + 2U;
                st->argc = argc - 2U;
        }
        saved_depth = dsh_loop_depth;
        dsh_loop_depth = 0U;
        rc = dsh_execute_counted_file(st, argv[1]);
        dsh_loop_depth = saved_depth;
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
                    dsh_s6_equal_record(name, st->aliases[i]))
                        break;
        return i;
}

/* Plain counted alias records have no quote-mask words. */
static const kword_t *
dsh_alias_value_v200(const kword_t *pair)
{
        return pair+1U+((int)pair[0]+5)/6;
}

static void
dsh_alias_store_v213(kword_t *pair,const kword_t *name,
    const kword_t *value)
{
        unsigned int words=dsh_record_copy(name,pair);
        (void)dsh_record_copy(value,pair+words);
}

/* One authoritative builtin-name table, shared by ordinary execution
 * and the pipeline-child admission check. The enum follows table order. */
enum dsh_builtin_id {
        DSH_BI_NONE = -1,
        DSH_BI_EXIT,
        DSH_BI_CD,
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
        DSH_BI_EXEC,
        DSH_BI_WHENCE,
        DSH_BI_UNALIAS,
        DSH_BI_COMMAND,
        DSH_BI_GETOPTS,
        DSH_BI_BREAK,
        DSH_BI_CONTINUE,
        DSH_BI_TRAP,
        DSH_BI_LOCAL
};

static int
dsh_builtin_id(const struct dsh_s6 *name)
{
        static const char *const names[] = {
                "EXIT",
                "CD",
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
                "EXEC",
                "WHENCE",
                "UNALIAS",
                "COMMAND",
                "GETOPTS",
                "BREAK",
                "CONTINUE",
                "TRAP",
                "LOCAL",
        };
        unsigned int i;

        for (i = 0U; i < sizeof(names) / sizeof(names[0]); ++i)
                if (dsh_s6_eq_text(name, names[i]))
                        return (int)i;
        return DSH_BI_NONE;
}

/* READ consumes one bounded record, never reads ahead on shared stdin.
 * Validate every destination before consuming input. A single destination
 * receives the original line; multiple destinations split on SIXBIT space.
 * A nonempty terminal partial EOF is assigned with status 1. */
static int
dsh_read_builtin(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        struct dsh_s6 name, line, value;
        unsigned int i, pos, end;
        int ch, status = 0, overflow = 0;

        if (argc < 2U || argc > DSH_MAX_ARGS)
                return DSH_ERROR;
        for (i = 1U; i < argc; ++i) {
                if (dsh_s6_from_counted(&name,argv[i]) ||
                    !dsh_name_valid_v208(&name)) return DSH_ERROR;
        }
        if (dsys_isatty(0) < 0) {
                ch = u_text_getpacked_fd(0,line.words,DSH_S6_MAX_WORDS);
                if (ch < 0)
                        return dsh_trap_collect() ? DSH_ERROR : 1;
                if (ch > (int)DSH_S6_MAX_CHARS) return 1;
                line.len = (unsigned int)ch;
        } else {
                dsh_s6_clear(&line);
                for (;;) {
                        ch = dsys_readchar(0);
                        if (ch < 0 || ch == 004) {
                                if (dsh_trap_collect()) return DSH_ERROR;
                                if ((ch != -2 && ch != 004) || !line.len)
                                        return 1;
                                status = 1;
                                break;
                        }
                        if (ch == '\r' || ch == '\n') break;
                        if (ch >= 'a' && ch <= 'z') ch -= 'a' - 'A';
                        if (ch >= 040 && ch <= 0137 && !overflow &&
                            dsh_s6_append(&line,ch) != 0) overflow = 1;
                }
                /* Drain oversized terminal lines, including their boundary. */
                if (overflow) return 1;
        }
        if (argc == 2U) {
                (void)dsh_s6_from_counted(&name,argv[1]);
                if (dsh_assign_var(st,&name,&line,0) != 0) return 1;
                return status;
        }
        pos = 0U;
        end = line.len;
        while (end && dsh_s6_get(&line,end-1U) == ' ') --end;
        for (i = 1U; i < argc; ++i) {
                (void)dsh_s6_from_counted(&name,argv[i]);
                dsh_s6_clear(&value);
                while (pos < end && dsh_s6_get(&line,pos) == ' ') ++pos;
                while (pos < end) {
                        ch = dsh_s6_get(&line,pos);
                        if (i+1U < argc && ch == ' ') break;
                        (void)dsh_s6_append(&value,ch);
                        ++pos;
                }
                /* A failed store cannot undo earlier successful stores. */
                if (dsh_assign_var(st,&name,&value,0) != 0) return 1;
        }
        return status;
}

/* Fixed strings are materialized only for the existing mutable
 * variable/alias API, never for numeric or job-control builtins. */
static int
dsh_builtin_variables_v201(struct dsh_state *st, unsigned int argc,
    kword_t **argv, int builtin)
{
        struct dsh_s6 name, value, word;
        const kword_t *v;
        unsigned int vlen;
        unsigned int i;
        int eq;

        if (argc > 1U && dsh_s6_from_counted(&word,argv[1]) != 0)
                return DSH_ERROR;
        if (builtin == DSH_BI_UNSET)
                return argc == 2U ? dsh_unset_var(st, &word) != 0 : 2;
        if (builtin == DSH_BI_EXPORT) {
                if (argc != 2U)
                        return 2;
                eq = dsh_find_equal(&word);
                if (eq >= 0) {
                        if (dsh_split_assignment(&word, (unsigned int)eq,
                            &name, &value) != 0)
                                return 2;
                        return dsh_assign_var(st, &name, &value, 1) != 0;
                }
                v = dsh_var_view_v209(st, &word, &vlen);
                dsh_s6_clear(&value);
                if (v != 0)
                        (void)dsh_s6_append_words_v209(&value, vlen, v);
                return dsh_assign_var(st, &word, &value, 1) != 0;
        }
        if (builtin == DSH_BI_ALIAS) {
                if (argc == 1U) {
                        for (i = 0U; i < DSH_MAX_ALIASES; ++i)
                                if (st->aliases[i]) {
                                        (void)u_put_s6(1,st->aliases[i]);
                                        (void)u_putc(1, '=');
                                        (void)u_put_s6(1,dsh_alias_value_v200(st->aliases[i]));
                                        (void)u_crlf(1);
                                }
                        return 0;
                }
                if (argc != 2U || (eq = dsh_find_equal(&word)) <= 0)
                        return 2;
                if (dsh_split_assignment(&word, (unsigned int)eq,
                    &name, &value) != 0)
                        return 2;
                i = dsh_alias_find(st, &name);
                if (i == DSH_MAX_ALIASES) {
                        for (i = 0U; i < DSH_MAX_ALIASES; ++i)
                                if (st->aliases[i] == 0)
                                        break;
                        if (i == DSH_MAX_ALIASES)
                                return 1;
                        st->aliases[i] = dsh_heap_alloc(DSH_ALIAS_PAIR_WORDS);
                        if (st->aliases[i] == 0)
                                return 1;
                }
                dsh_alias_store_v213(st->aliases[i],(const kword_t *)&name,
                    (const kword_t *)&value);
                return 0;
        }
        if (builtin == DSH_BI_UNALIAS) {
                if (argc != 2U)
                        return 2;
                i = dsh_alias_find(st, &word);
                if (i != DSH_MAX_ALIASES) {
                        dsh_heap_free(st->aliases[i]);
                        st->aliases[i] = 0;
                }
                return 0;
        }
        return -1;
}


/* All records are validated by the expansion or worker admission path. */
static int
dsh_exec_replace(struct dsh_state *,unsigned int,kword_t **,struct dsh_s6 *);
static int dsh_whence(struct dsh_state *,unsigned int,kword_t **);

static int
dsh_umask_v212(unsigned int argc,kword_t **argv)
{
        unsigned int mask;
        if (argc == 1U) {
                int old = dsys_umask(0U);
                if (old < 0)
                        return 1;
                (void)dsys_umask((unsigned int)old);
                return u_put_octal(1, (kword_t)old, 3U) != 0 ||
                    u_crlf(1) != 0;
        }
        if (argc != 2U || dsh_parse_octal(argv[1], &mask) != 0)
                return 2;
        return dsys_umask(mask & 0777U) < 0;
}

/* Shared numeric admission and native builtin dispatch. The V212
 * resident micro-operation variants cost more than this native path. */
static int
dsh_operations_v212(struct dsh_state *st,unsigned int argc,
    kword_t **argv,int builtin,struct dsh_s6 *name)
{
        unsigned int code;
        switch(builtin) {
        case DSH_BI_EXIT: case DSH_BI_RETURN: case DSH_BI_SHIFT:
        case DSH_BI_BREAK: case DSH_BI_CONTINUE:
                if(argc>2U || (builtin==DSH_BI_RETURN && !st->call_depth))
                        return 2;
                code=(builtin==DSH_BI_EXIT || builtin==DSH_BI_RETURN)?
                    st->status:1U;
                if(argc==2U && dsh_parse_uint(argv[1],0U,&code)) return 2;
                if(builtin==DSH_BI_EXIT) {
                        st->exit_requested=1;
                        st->exit_status=code&0377U;
                        return 0;
                }
                if(builtin==DSH_BI_RETURN) {
                        st->return_requested=1;
                        st->return_status=code&0377U;
                        return (int)st->return_status;
                }
                if(builtin==DSH_BI_SHIFT) {
                        if(code>st->argc) return 1;
                        if(code) {st->counted_args+=code;st->argc-=code;}
                        return 0;
                }
                if(!code || code>dsh_loop_depth) return 2;
                dsh_loop_request=builtin==DSH_BI_BREAK?(int)code:-(int)code;
                return 0;
        case DSH_BI_CD: return argc!=2U || dsys_chdir(argv[1])!=0;
        case DSH_BI_UMASK: return dsh_umask_v212(argc,argv);
        case DSH_BI_UNSET: case DSH_BI_EXPORT:
        case DSH_BI_ALIAS: case DSH_BI_UNALIAS:
                return dsh_builtin_variables_v201(st,argc,argv,builtin);
        case DSH_BI_READ: return dsh_read_builtin(st,argc,argv);
        case DSH_BI_SOURCE: case DSH_BI_DOT: return dsh_builtin_source(st,argc,argv);
        case DSH_BI_JOBS: return dsh_builtin_jobs(st,argc);
        case DSH_BI_WAIT: return dsh_builtin_wait(st,argc,argv);
        case DSH_BI_FG: return dsh_builtin_fg(st,argc,argv);
        case DSH_BI_BG: return dsh_builtin_bg(st,argc,argv);
        case DSH_BI_EXEC: return dsh_exec_replace(st,argc,argv,name);
        case DSH_BI_WHENCE: return dsh_whence(st,argc,argv);
        case DSH_BI_GETOPTS: return dsh_getopts(st,argc,argv);
        case DSH_BI_TRAP: return dsh_trap_set(st,argc,argv);
        case DSH_BI_LOCAL: return dsh_local_set(st,argc,argv);
        default: return -1;
        }
}

static int
dsh_execute_file_with_script(struct dsh_state *st, kword_t *path,
    struct dsh_script *script)
{
        struct u_text_reader reader;
        unsigned int need_more;
        int fd;
        int n;
        int rc;
        int status;

        fd = dsh_fd_open(path, SYS_O_RDONLY);
        if (fd < 0)
                return dsh_fd_status(st, 1);
        if (u_text_open_fd(&reader, fd) != 0) {
                (void)dsh_fd_close(fd);
                return 1;
        }
        dsh_script_init(script);
        rc = 0;
        status = 0;
        for (;;) {
                /* Feed copies the line into the token arena before any
                 * evaluation. Nested SOURCE may reuse this input scratch. */
                n = dsh_read_line(&reader);
                if (n == U_TEXT_EOF)
                        break;
                if (n < 0) {
                        rc = dsh_trap_collect() ? DSH_ERROR : 1;
                        break;
                }
                need_more = 0U;
                rc = dsh_script_feed(st, script, &dsh_input_line, &status,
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
                /* A completed script has no pending tokens. Its last
                 * command status must survive EOF, including SOURCE. */
                if (script->ntokens != 0U &&
                    dsh_script_finish(st, script, &status) != DSH_OK)
                        rc = DSH_ERROR;
                else
                        rc = status;
        }
        dsh_script_init(script);
        if (dsh_fd_close(reader.fd) != 0 && rc == 0)
                rc = DSH_ERROR;
        return rc;
}

static int
dsh_execute_file_outer(struct dsh_state *st, kword_t *path)
{
        struct dsh_script script = DSH_SCRIPT_INIT;

        return dsh_execute_file_with_script(st, path, &script);
}

static int
dsh_execute_counted_file(struct dsh_state *st, kword_t *path)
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

int
dsh_execute_file(struct dsh_state *st, const struct dsh_s6 *path)
{
        if (dsh_s6_pack(path, dsh_path_record, U_PATH_WORDS) != 0)
                return 1;
        return dsh_execute_counted_file(st, dsh_path_record);
}

void
dsh_script_workspace_set(struct dsh_script *script)
{
        dsh_script_workspace = script;
}

#ifdef DSH_NATIVE_RUN_V202
/* V65 native leaves consume canonical plain counted records and the
 * one-word native variable descriptor. No lexer masks or host pointers. */
extern int dsh_append_record_v65(kword_t *,unsigned int,unsigned int *,
    const kword_t *);
extern int dsh_append_path_v65(kword_t *,unsigned int,unsigned int *,
    const struct dsh_s6 *);
extern int dsh_append_env_record_v65(kword_t *,unsigned int,unsigned int *,
    const struct dsh_var *);
#define dsh_append_record dsh_append_record_v65
#define dsh_append_path dsh_append_path_v65
#define dsh_append_env_record dsh_append_env_record_v65
#else
/* Append a plain counted record. Both ordinary commands and private
 * DSH workers use the same argument representation. */
static int
dsh_append_record(kword_t *block, unsigned int limit, unsigned int *used,
    const kword_t *record)
{
        unsigned int n;

        /* Records are already validated, plain counted SIXBIT values;
         * the shared native copy uses BLT rather than a C word loop. */
        n = dsh_record_words(record);
        if (*used + n > DSH_RUN_WORDS)
                return -1;
        if (*used + n <= limit)
                (void)dsh_record_copy(record, block + *used);
        *used += n;
        return 0;
}

/* A normal pathname is already a bounded SIXBIT value. Pack it directly
 * into RUN, avoiding a second pathname buffer on the caller's stack. */
static int
dsh_append_path(kword_t *block, unsigned int limit, unsigned int *used,
    const struct dsh_s6 *path)
{
        unsigned int n;

        n = 1U + (unsigned int)(((int)path->len + 5) / 6);
        if (*used + n > DSH_RUN_WORDS)
                return -1;
        if (*used + n <= limit && dsh_s6_pack(path, block + *used, n) != 0)
                return -1;
        *used += n;
        return 0;
}

/* Append NAME=VALUE directly from the compact variable payload. The
 * packed value is shifted into the name's final word; zero padding is
 * canonical in dsh_var_pdp6.s. Do not shift by a full machine word. */
static int
dsh_append_env_record(kword_t *block, unsigned int limit, unsigned int *used,
    const struct dsh_var *var)
{
        unsigned int nl, vl, nw, vw, words, i, pos, shift;
        kword_t *dst;
        const kword_t *src;

        nl = (unsigned int)((var->meta >> DSH_VAR_NAME_SHIFT) &
            DSH_VAR_LENGTH_MASK);
        vl = (unsigned int)((var->meta >> DSH_VAR_VALUE_SHIFT) &
            DSH_VAR_LENGTH_MASK);
        if (nl > DSH_S6_MAX_CHARS || vl > DSH_S6_MAX_CHARS ||
            nl + 1U + vl > SYS_RUN_ARG_MAX_CHARS ||
            nl + 1U + vl > (U_ARG_WORDS - 1U) * 6U || DSH_VAR_PAYLOAD(var) == 0)
                return -1;
        /* The validated lengths fit signed int; no full-word unsigned
         * division is needed for these nonnegative word counts. */
        words = (unsigned int)(((int)nl + (int)vl + 6) / 6);
        if (*used + 1U + words > DSH_RUN_WORDS)
                return -1;
        if (*used + 1U + words > limit) {
                *used += 1U + words;
                return 0;
        }
        dst = block + *used + 1U;
        src = DSH_VAR_PAYLOAD(var);
        nw = (unsigned int)(((int)nl + 5) / 6);
        vw = (unsigned int)(((int)vl + 5) / 6);
        for (i = 0U; i < nw; ++i)
                dst[i] = src[i];
        for (; i < words; ++i)
                dst[i] = 0;
        dst[nl / 6U] |= (kword_t)('=' - 040) << (30U - 6U * (nl % 6U));
        src += nw;
        pos = (unsigned int)(((int)nl + 1) / 6);
        shift = 6U * (unsigned int)(((int)nl + 1) % 6);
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

#endif

/* One admission/footer path for ordinary RUN and opaque worker RUN.
 * Count-only or short capacity leaves the header/maps untouched. */
static unsigned int
dsh_run_map_count_v202(unsigned int mask)
{
        return (mask&1U)+((mask>>1U)&1U)+(mask>>2U);
}

static unsigned int
dsh_run_fdmask_v202(int infd,int outfd)
{
        unsigned int mask=7U;
        if (infd==0 && dsys_dup2(0,0)<0) mask&=~1U;
        if (outfd==1 && dsys_dup2(1,1)<0) mask&=~2U;
        if (dsys_dup2(2,2)<0) mask&=~4U;
        return mask;
}

static int
dsh_run_finish_v202(kword_t *block,unsigned int limit,unsigned int used,
    unsigned int argc,unsigned int envc,int infd,int outfd,
    unsigned int mask,unsigned int mode,unsigned int pgrp)
{
        struct sys_run_v2 *run;
        unsigned int maps=dsh_run_map_count_v202(mask);
        if (used+maps>DSH_RUN_WORDS) return -1;
        if (used+maps>limit) return (int)(used+maps);
        if (mask&1U) block[used++]=SYS_RUN_FD_MAP(0U,(unsigned int)infd);
        if (mask&2U) block[used++]=SYS_RUN_FD_MAP(1U,(unsigned int)outfd);
        if (mask&4U) block[used++]=SYS_RUN_FD_MAP(2U,2U);
        run=(struct sys_run_v2 *)block;
        run->version_words=SYS_RUN_HEADER(SYS_RUN_VERSION_2,used);
        run->flags=mode;
        run->pgrp=pgrp;
        run->fdmap_count=maps;
        run->argc=argc;
        run->envc=envc;
        return (int)used;
}

static int
dsh_build_run(kword_t *block, unsigned int limit, struct dsh_state *st, const struct dsh_s6 *path,
    unsigned int argc, kword_t **counted, int infd, int outfd,
    unsigned int fdmask, unsigned int pgrp_mode, unsigned int pgrp)
{
        unsigned int used;
        unsigned int envc;
        unsigned int i;

        used = pgrp_mode == DSH_REPLACE ? SYS_EXEC_V1_FIXED_WORDS :
            SYS_RUN_V2_FIXED_WORDS;
        if (dsh_append_path(block, limit, &used, path) != 0)
                return -1;
        for (i = 0U; i < argc; ++i)
                if (dsh_append_record(block, limit, &used, counted[i]) != 0)
                        return -1;
        envc = 0U;
        for (i = 0U; i < DSH_MAX_VARS; ++i) {
                if ((st->vars[i].meta & DSH_VAR_EXPORTED) == 0UL)
                        continue;
                if (dsh_append_env_record(block, limit, &used,
                    &st->vars[i]) != 0)
                        return -1;
                ++envc;
        }
        /* Both launch ABIs use the same counted path/argv/env stream.
         * EXEC needs neither a process-group request nor fd mappings. */
        if (pgrp_mode == DSH_REPLACE) {
                if (used <= limit) {
                        block[0] = SYS_RUN_HEADER(SYS_EXEC_VERSION_2, used);
                        block[1] = SYS_EXEC_V2_ARGC(argc, dsh_owned_fds & SYS_EXEC_V2_FD_MASK);
                        block[2] = envc;
                }
                return (int)used;
        }
        return dsh_run_finish_v202(block,limit,used,argc,envc,infd,outfd,
            fdmask,pgrp_mode,pgrp);
}

/* Namespace presence is the same stopping rule used after failed RUN.
 * Lookup reports the candidate, not an assertion that its DXR is valid. */
static int
dsh_path_exists(const struct dsh_s6 *path)
{
        struct vfs_stat statbuf;

        return dsh_s6_pack(path, dsh_path_record, U_PATH_WORDS) == 0 &&
            dsys_stat(dsh_path_record, &statbuf) == 0;
}

static int
dsh_query_path(const struct dsh_s6 *path)
{
        if (!dsh_path_exists(path))
                return DSH_NOT_FOUND;
        return dsh_s6_put(1, path) != 0 || u_crlf(1) != 0;
}

static int
dsh_launch_path(struct dsh_state *st, const struct dsh_s6 *path,
    unsigned int argc, kword_t **counted, int infd, int outfd,
    unsigned int pgrp_mode, unsigned int pgrp, int *pidp)
{
        kword_t *block;
        int words, pid;
        unsigned int fdmask = 7U;

        /* Explicit redirections are live private descriptors. Only the
         * inherited standard slots can be absent. Probe them once, not
         * again when the counted request needs a larger allocation. */
        if (pgrp_mode != DSH_REPLACE)
                fdmask=dsh_run_fdmask_v202(infd,outfd);

        /* Pack into the short scratch in one pass. Once the running
         * length exceeds its capacity, the builder only counts. The
         * partial block is never submitted. A wide request is then
         * packed exactly once into the full-sized allocation. */
        block = dsh_run_block;
        words = dsh_build_run(block, DSH_RUN_LOCAL_WORDS, st, path,
            argc, counted, infd, outfd, fdmask, pgrp_mode, pgrp);
        if (words < 0)
                return DSH_ERROR;
        if ((unsigned int)words > DSH_RUN_LOCAL_WORDS) {
                block = dsh_heap_alloc((unsigned int)words);
                if (block == 0)
                        return DSH_ERROR;
                if (dsh_build_run(block, (unsigned int)words, st, path,
                    argc, counted, infd, outfd, fdmask, pgrp_mode, pgrp) != words) {
                        dsh_heap_free(block);
                        return DSH_ERROR;
                }
        }
        /* RUN returns a PID. Successful EXEC never returns to this image. */
        if (pgrp_mode == DSH_REPLACE)
                pid = dsys_exec((struct sys_exec_v1 *)block);
        else
                pid = dsys_run((struct sys_run_v2 *)block);
        if (block != dsh_run_block)
                dsh_heap_free(block);
        if (pgrp_mode == DSH_REPLACE || pid < 0) {
                /* RUN/EXEC deliberately has one compact failure return.  Preserve
                 * the shell's 127=not-found / 126=found-but-not-runnable
                 * distinction by checking namespace existence only on this
                 * slow failure path. */
                if (dsh_path_exists(path))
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
        if (dsh_copy_range_v200(out, dirs->words, first, last) != 0)
                return -1;
        if (out->len != 0U && dsh_s6_get(out, out->len - 1U) != '/' &&
            dsh_s6_append(out, '/') != 0)
                return -1;
        return dsh_s6_append_s6(out,cmd);
}

static int
dsh_path_value(struct dsh_state *st, struct dsh_s6 *out)
{
        struct dsh_s6 name;
        const kword_t *words;
        unsigned int len;
        if (dsh_s6_from_text(&name,"PATH")) return -1;
        words=dsh_var_view_v209(st,&name,&len);
        if (!words) return -1;
        dsh_s6_clear(out);
        return dsh_s6_append_words_v209(out,len,words);
}

/* Ordinary commands have already installed their standard FDs.
 * Only the streamed worker transport needs explicit RUN FD maps.
 * Lookup and launch share a single candidate operation. */
static int
dsh_launch_candidate_v211(struct dsh_state *st,const struct dsh_s6 *path,
    unsigned int argc,kword_t **argv,unsigned int mode,unsigned int pgrp,
    int *pidp)
{
        if(!argc) return dsh_query_path(path);
        return dsh_launch_path(st,path,argc,argv,0,1,mode,pgrp,pidp);
}

static int
dsh_launch_external(struct dsh_state *st,unsigned int argc,
    kword_t **argv,const struct dsh_s6 *name,unsigned int mode,
    unsigned int pgrp,int *pidp)
{
        struct dsh_s6 pval,path;
        unsigned int i,start=0;
        int rc;

        for(i=0U;i<name->len;++i)
                if(dsh_s6_get(name,i)=='/')
                        return dsh_launch_candidate_v211(st,name,argc,argv,
                            mode,pgrp,pidp);
        if(dsh_path_value(st,&pval)) return DSH_NOT_FOUND;
        for(i=0U;i<=pval.len;++i) {
                if(i!=pval.len && dsh_s6_get(&pval,i)!=':') continue;
                if(dsh_make_path(&path,&pval,start,i,name)) return DSH_ERROR;
                rc=dsh_launch_candidate_v211(st,&path,argc,argv,mode,pgrp,pidp);
                if(rc!=DSH_NOT_FOUND) return rc;
                start=i+1U;
        }
        return DSH_NOT_FOUND;
}

/* WHENCE and COMMAND -V inspect one name using the ordinary resolution
 * order, including the single alias preprocessing step. No RUN or WAIT. */
static int
dsh_whence(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        struct dsh_s6 name;
        const struct dsh_function_store *fn;
        unsigned int i;
        int builtin;
        const char *kind;

        if (argc != 2U || dsh_s6_from_counted(&name, argv[1]) != 0 ||
            name.len == 0U)
                return DSH_ERROR;
        builtin = dsh_builtin_id(&name);
        if (builtin != DSH_BI_ALIAS) {
                i = dsh_alias_find(st, &name);
                if (i != DSH_MAX_ALIASES)
                        return u_puts(1, "ALIAS ") != 0 ||
                            u_put_s6(1,dsh_alias_value_v200(st->aliases[i])) != 0 ||
                            u_crlf(1) != 0;
        }
        if (builtin != DSH_BI_NONE)
                kind = "BUILTIN ";
        else {
                fn = dsh_find_function(&name);
                if (fn == 0 || !fn->name)
                        /* argc zero selects lookup rather than launch. */
                        return dsh_launch_external(st, 0U, 0, &name,
                            SYS_RUN_PGRP_INHERIT, 0U, 0);
                kind = "FUNCTION ";
        }
        return u_puts(1, kind) != 0 || dsh_s6_put(1, &name) != 0 ||
            u_crlf(1) != 0;
}

/* TTY mode changes must occur while the shell still owns foreground.
 * A noninteractive worker must not seize its parent's foreground TTY. */
static void
dsh_tty_give(struct dsh_state *st, unsigned int pgrp, unsigned int mode)
{
        (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE, mode);
        if (st->tty_attached)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETFG, pgrp);
}

static void
dsh_tty_take(struct dsh_state *st)
{
        if (st->tty_attached)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETFG, st->shell_pgrp);
        if (st->interactive)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE, dsh_trap_mode(dsh_trap_mask));
}

static unsigned int
dsh_tty_mode(void)
{
        int mode;

        mode = dsys_procctl(SYS_PROCCTL_TTY_GETMODE, 0U);
        return mode < 0 ? DSH_JOB_TTY_NONE : (unsigned int)mode & 07U;
}

/* Replace this image, preserving identity and installed standard FDs.
 * The kernel closes our private descriptors only after commit. On any
 * ordinary failure the normal builtin unwind still owns all descriptors. */
static int
dsh_exec_replace(struct dsh_state *st, unsigned int argc, kword_t **argv,
    struct dsh_s6 *name)
{
        unsigned int mode = DSH_JOB_TTY_NONE;
        int rc;

        if (argc < 2U || dsh_s6_from_counted(name, argv[1]) != 0)
                return DSH_ERROR;
        ++argv;
        --argc;
        if (dsh_s6_eq_text(name, "--")) {
                if (--argc == 0U || dsh_s6_from_counted(name, *++argv) != 0)
                        return DSH_ERROR;
        } else if (name->len != 0U && dsh_s6_get(name, 0U) == '-')
                return DSH_ERROR;
        if (name->len == 0U)
                return DSH_ERROR;
        if (st->interactive) {
                mode = dsh_tty_mode();
                if (mode == DSH_JOB_TTY_NONE ||
                    dsys_procctl(SYS_PROCCTL_TTY_SETMODE, SYS_TTY_MODE_COOKED) !=
                    (int)SYS_TTY_MODE_COOKED)
                        return DSH_ERROR;
        }
        rc = dsh_launch_external(st, argc, argv, name,
            DSH_REPLACE, 0U, 0);
        if (mode != DSH_JOB_TTY_NONE &&
            dsys_procctl(SYS_PROCCTL_TTY_SETMODE, mode) != (int)mode)
                return DSH_ERROR;
        return rc;
}

/* Fresh foreground commands and pipelines share ownership/wait logic.
 * A worker waits for its exact child and ignores stop notifications. */
static int dsh_wait_fresh_v210(struct dsh_state *,unsigned int,
    unsigned int,unsigned int,const struct dsh_s6 *,int);

static int
dsh_run_external(struct dsh_state *st, unsigned int argc,
    kword_t **argv, const struct dsh_s6 *name)
{
        int pid,rc;
        rc=dsh_launch_external(st,argc,argv,name,
            dsh_pipeline_worker_active ? SYS_RUN_PGRP_INHERIT : SYS_RUN_PGRP_NEW,
            0U,&pid);
        if(rc) return rc;
        if(st->interactive)
                dsh_tty_give(st,(unsigned int)pid,SYS_TTY_MODE_COOKED);
        return dsh_wait_fresh_v210(st,(unsigned int)pid,(unsigned int)pid,
            1U,name,1);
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
        /* Insert/alias expansion initialize every live index before
         * store can grow the arena. Unused slots need no initialization. */
        v->data = v->local;
        v->used = v->argc = 0U;
        v->capacity = DSH_ARGV_LOCAL_WORDS;
}

#ifdef DSH_NATIVE_ARGV_V204
/* V87 native leaves use the word layout above. Keep the ABI checked
 * at compile time; the hosted implementation remains the reference. */
typedef char dsh_argv_layout_v204[
    DSH_MAX_ARGS==24U && DSH_ARGV_LOCAL_WORDS==24U &&
    sizeof(struct dsh_argv)==52U*sizeof(kword_t) ? 1 : -1];
extern int dsh_argv_store(struct dsh_argv *,unsigned int,
    const struct dsh_s6 *);
extern int dsh_argv_insert(struct dsh_argv *,unsigned int,
    const struct dsh_s6 *);
extern void dsh_argv_erase(struct dsh_argv *,unsigned int);
#else
static int
dsh_argv_store(struct dsh_argv *v, unsigned int slot,
    const struct dsh_s6 *word)
{
        unsigned int n, need, i;
        kword_t *p;

        n = 1U + (unsigned int)(((int)word->len + 5) / 6);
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
                        for (i = 0U; i < v->argc; ++i)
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
        n = 1U + (unsigned int)(((int)p[0] + 5) / 6);
        end = v->data + v->used;
        for (q = p; q < end - n; ++q)
                *q = q[n];
        v->used -= n;
        for (i = slot + 1U; i < v->argc; ++i)
                v->index[i - 1U] = v->index[i];
        --v->argc;
        for (i = 0U; i < v->argc; ++i)
                if (v->index[i] > p)
                        v->index[i] -= n;
}

#endif

static int
dsh_alias_expand(struct dsh_state *st, struct dsh_argv *v,
    struct dsh_mask *quote_masks)
{
        const kword_t *value;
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
        value = dsh_alias_value_v200(st->aliases[i]);
        replc = in_word = 0U;
        for (p = 0U; p < (unsigned int)value[0]; ++p) {
                if (dsh_record_get(value, p) == ' ')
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
        while (p < (unsigned int)value[0]) {
                while (p < (unsigned int)value[0] && dsh_record_get(value, p) == ' ')
                        ++p;
                first = p;
                while (p < (unsigned int)value[0] && dsh_record_get(value, p) != ' ')
                        ++p;
                if (first == p)
                        break;
                if (dsh_copy_range_v200(&word,value+1U,first,p) != 0 ||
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
        fd = dsh_fd_open(record, SYS_O_RDONLY);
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
                        (void)dsh_fd_close(fd);
                        return -1;
                }
        }
        (void)dsh_fd_close(fd);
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

/* -1 means unchanged, -2 means originally closed. The save slot is
 * published only after DUP2 successfully changes its target. A refused
 * restore leaves the original saved descriptor owned until process exit. */
static void
dsh_builtin_fd_restore(int saved, int fd)
{
        if (saved == -2) {
                if (dsys_close(fd) != 0)
                        dsh_owned_fds |= DSH_FD_BROKEN;
        } else if (saved >= 0) {
                if (dsys_dup2(saved, fd) < 0)
                        dsh_owned_fds |= DSH_FD_BROKEN;
                else
                        (void)dsh_fd_close(saved);
        }
}

static int
dsh_builtin_fd_set(int source, int target, int *save)
{
        int saved;

        if (source == target)
                return 0;
        if (dsys_dup2(target, target) < 0)
                saved = -2;
        else {
                saved = dsh_fd_dup(target);
                if (saved < 0)
                        return -1;
        }
        if (dsys_dup2(source, target) < 0) {
                if (saved >= 0)
                        (void)dsh_fd_close(saved);
                return -1;
        }
        *save = saved;
        return 0;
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

/* Pipeline provenance remains part of the V140 worker wire contract.
 * Regular-file sharing is now explicit, not inferred from that mask. */
static unsigned int dsh_pipe_mask;

#if !DSH_MINIMAL_PROFILE
/* A valid document fits the native eight-word ring; synchronous prefill
 * cannot block waiting for a reader. Validate opaque worker input too. */
static int
dsh_here_valid(const kword_t *record)
{
        unsigned int n=DSH_RECORD_LEN(record),i=0U,k;
        if (!DSH_RECORD_QUOTED(record) || (record[0]>>DSH_RECORD_MASK_SHIFT) ||
            n>6U*DSH_HERE_WORDS || n%6U) return 0;
        n/=6U;
        while (i<n) {
                kword_t h=record[1U+i];
                if ((h>>30U)!=1UL || (h&0777777UL)>42UL || (h&((kword_t)07777UL<<18U))) return 0;
                k=1U+((unsigned int)(h&0777777UL)+5U)/6U;
                if (k>n-i) return 0;
                i+=k;
        }
        return 1;
}

#endif

/* One save per destination, even when it is replaced more than once. */
static int
dsh_redirect_fd(int source,int target,int *save)
{
        if (*save == -1) return dsh_builtin_fd_set(source,target,save);
        return dsys_dup2(source,target) < 0 ? -1 : 0;
}

static void
dsh_redirect_restore(const int *saved)
{
        int i;
        (void)u_text_sink_flush();
        for (i=2;i>=0;--i) dsh_builtin_fd_restore(saved[i],i);
}

static int
dsh_redirect_one(const kword_t *record,int *saved)
{
        int type=DSH_RECORD_TYPE(record),target,fd,rc;
        unsigned int flags;
#if !DSH_MINIMAL_PROFILE
        if (type==DSH_T_HERE) {
                kword_t pair;
                int rd,wr;
                if (!dsh_here_valid(record)) return -1;
                pair=dsh_fd_pipe();
                if (pair==(kword_t)-1) return -1;
                rd=(int)(pair>>18U); wr=(int)(pair&0777777UL);
                rc=u_write_words_all(wr,record+1U,DSH_RECORD_LEN(record)/6U);
                if (dsh_fd_close(wr)!=0) rc=-1;
                if (!rc) rc=dsh_redirect_fd(rd,0,&saved[0]);
                if (!rc) dsh_pipe_mask |= 1U;
                if (dsh_fd_close(rd)!=0) rc=-1;
                return rc;
        }
#endif
        target = type == DSH_T_REDIR_IN ? 0 :
            (type == DSH_T_ERR_OUT || type == DSH_T_ERR_APPEND || type == DSH_T_ERR_DUP) ? 2 : 1;
        if (DSH_IS_DUP(type)) {
                int source=3-target;
                if (dsys_dup2(source,source|SYS_DUP2_SHARE_CURSOR)<0)
                        return -2;
                rc=dsh_redirect_fd(source,target,&saved[target]);
                if (!rc) {
                        dsh_pipe_mask &= ~(1U<<target);
                        if (dsh_pipe_mask & (1U<<source)) dsh_pipe_mask |= 1U<<target;
                }
                return rc;
        }
        flags = target == 0 ? SYS_O_RDONLY : SYS_O_WRONLY | SYS_O_CREAT |
            ((type == DSH_T_APPEND || type == DSH_T_ERR_APPEND) ? SYS_O_APPEND : SYS_O_TRUNC);
        dsh_record_path(record);
        fd=dsh_fd_open(dsh_path_record,flags);
        if (fd<0) return -1;
        if (dsys_dup2(fd,fd|SYS_DUP2_SHARE_CURSOR)<0) rc=-2;
        else rc=dsh_redirect_fd(fd,target,&saved[target]);
        if (!rc) dsh_pipe_mask &= ~(1U<<target);
        if (dsh_fd_close(fd)!=0) rc=-1;
        return rc;
}

static int
dsh_open_node_fds(unsigned int flags,const kword_t *paths,int basein,int baseout,int *saved)
{
        unsigned int i;
        int rc=-1;
        saved[0]=saved[1]=saved[2]=-1;
        if (u_text_sink_flush()!=0) return -1;
        if (dsh_redirect_fd(basein,0,&saved[0]) ||
            dsh_redirect_fd(baseout,1,&saved[1])) goto fail;
        if (basein!=0) dsh_pipe_mask |= 1U;
        if (baseout!=1) dsh_pipe_mask |= 2U;
        for (i=0U;i<(flags&DSH_REDIR_COUNT);++i) {
                rc=dsh_redirect_one(paths,saved);
                if (rc) goto fail;
                paths+=dsh_record_words(paths);
        }
        return 0;
fail:
        dsh_redirect_restore(saved);
        if (rc==-2) {
                (void)u_puts(2,"DSH: CANNOT SHARE FILE POSITION");
                (void)u_crlf(2);
        }
        return -1;
}

/* Both worker modes enter the ordinary counted RUN path. The path and
 * fixed argv records are immutable in use; the syscall's pointer type
 * is not const-qualified. The caller retains the optional command
 * record until RUN has synchronously copied it. */
static int
dsh_launch_worker(struct dsh_state *st, kword_t *command,
    int infd, int outfd, int *pidp)
{
        /* /SYSTEM/EXEC/DSH, DSH, -S in native SIXBIT. */
        static const struct dsh_s6 path = { 020UL, { 0176371636445UL, 0551745704543UL, 0174463500000UL } };
        static kword_t identity[] = { 03UL, 0446350000000UL };
        static kword_t capture[] = { 02UL, 0156300000000UL };
        static kword_t wire[] = { 7UL, 0155162156626UL, 0220000000000UL };
        kword_t *argv[3];

        argv[0] = identity;
        argv[1] = wire;
        if (command != 0) {
                argv[1] = capture;
                argv[2] = command;
        }
        return dsh_launch_path(st, &path, command != 0 ? 3U : 2U,
            argv, infd, outfd, SYS_RUN_PGRP_NEW |
                (command ? 0U : SYS_RUN_SCOPED), 0U, pidp);
}

/* Read while the worker runs: waiting before draining can deadlock a full
 * pipe.  Do not retain excess output, but always consume through EOF. */
static int
dsh_capture_subst(struct dsh_state *st, const kword_t *command,
    struct dsh_s6 *result)
{
        struct u_text_reader reader;
        kword_t rec[DSH_REC_WORDS];
        kword_t pair;
        kword_t status;
        unsigned int trim;
        int readfd;
        int writefd;
        int pid;
        int n;
        int rc;
        int overflow;

        /* The parser joins only unquoted words into this record.
         * RUN needs a plain length header, without the token type. */
        if (DSH_RECORD_LEN(command) > DSH_S6_MAX_CHARS ||
            (command[0] >> DSH_RECORD_MASK_SHIFT) != 0UL)
                return DSH_ERROR;
        (void)dsh_record_copy(command, rec);
        rec[0] = DSH_RECORD_LEN(command);
        pair = dsh_fd_pipe();
        if (pair == (kword_t)-1)
                return DSH_ERROR;
        readfd = (int)((pair >> 18U) & 0777777UL);
        writefd = (int)(pair & 0777777UL);
        rc = dsh_launch_worker(st, rec, 0, writefd, &pid);
        (void)dsh_fd_close(writefd);
        if (rc != 0) {
                (void)dsh_fd_close(readfd);
                return rc;
        }
        dsh_s6_clear(result);
        overflow = 0;
        trim = 0U;
        (void)u_text_open_fd(&reader, readfd);
        while ((n = u_text_gets6(&reader, rec,
            DSH_REC_WORDS)) >= 0) {
                if (overflow)
                        continue;
                while (trim != 0U && !overflow) {
                        if (dsh_s6_append(result, ' ') != 0)
                                overflow = 1;
                        --trim;
                }
                if (!overflow && dsh_s6_append_record(result, rec) != 0)
                        overflow = 1;
                ++trim;
        }
        if (n != U_TEXT_EOF)
                overflow = 1;
        if (dsh_fd_close(reader.fd) != 0)
                overflow = 1;
        if (dsh_trap_collect()) {
                overflow = 1;
                (void)dsys_procctl(SYS_PROCCTL_EVENT_PGRP,
                    SYS_EVENT_ARG(pid, SYS_EVENT_TERM));
        }
        for (;;) {
                rc = dsys_wait((unsigned int)pid, &status, 0U);
                if (rc < 0) {
                        if (!dsh_trap_collect()) break;
                        overflow = 1;
                        (void)dsys_procctl(SYS_PROCCTL_EVENT_PGRP,
                            SYS_EVENT_ARG(pid, SYS_EVENT_TERM));
                        continue;
                }
                if (SYS_WAIT_STATUS_KIND(status) == SYS_WAIT_EXITED) break;
                (void)dsys_procctl(SYS_PROCCTL_EVENT_PGRP,
                    SYS_EVENT_ARG(pid, SYS_EVENT_TERM));
        }
        if (rc != pid || overflow ||
            SYS_WAIT_STATUS_KIND(status) != SYS_WAIT_EXITED ||
            SYS_WAIT_STATUS_VALUE(status) != 0U)
                return DSH_ERROR;
        return 0;
}

/* Each expansion is evaluated exactly once into one scratch word. */
static int
dsh_expand_node_argv(struct dsh_state *st, const kword_t *n,
    struct dsh_argv *v, const kword_t **paths)
{
        struct dsh_mask quote_masks[DSH_MAX_ARGS];
        struct dsh_s6 word;
        unsigned int i, argc=PF62_ARGC(*n), flags=PF62_SIMPLE_FLAGS(*n);
        const kword_t *p=PF62_START(n);

        if (argc > DSH_MAX_ARGS)
                return -1;
        for (i = 0U; i < argc; ++i) {
                if ((flags & DSH_SUBST_ARG) && i == DSH_SUBST_INDEX(flags)) {
                        if (dsh_capture_subst(st, p, &word) != 0)
                                return -1;
                        dsh_mask_clear(&quote_masks[i]);
                } else if (dsh_expand_record(st, p, &word, &quote_masks[i]) != 0)
                        return -1;
                if (dsh_argv_insert(v, v->argc, &word) != 0)
                        return -1;
                p += dsh_record_words(p);
        }
        *paths = p;
        if (dsh_alias_expand(st, v, quote_masks) != 0)
                return -1;
        return dsh_glob_argv(v, quote_masks);
}

static int
dsh_exec_assignment(struct dsh_state *st, const struct dsh_s6 *word,
    unsigned int eq)
{
        struct dsh_s6 name;
        struct dsh_s6 value;

        if (dsh_split_assignment(word, eq, &name, &value) != 0)
                return DSH_ERROR;
        return dsh_assign_var(st, &name, &value, 0) != 0;
}

static int
dsh_exec_simple_expanded(struct dsh_state *st, unsigned int flags,
    const kword_t *paths,
    unsigned int argc, kword_t **argv,
    int basein, int baseout, unsigned int pgrp_mode,
    unsigned int pgrp, int *pidp)
{
        struct dsh_s6 name;
        int saved[3];
        unsigned int oldpipes=dsh_pipe_mask;
        int own_sink=0;
        int eq;
        int builtin;
        int command = 0;
        unsigned int original_argc=argc;
        kword_t **original_argv=argv;
        int rc;
        const struct dsh_function_store *fn = 0;

        if (dsh_owned_fds & DSH_FD_BROKEN)
                return dsh_fd_status(st, DSH_ERROR);
        if (argc == 0U)
                return pidp ? 126 : 0;
        if (dsh_s6_from_counted(&name, argv[0]) != 0)
                return DSH_ERROR;
        /* Builtins cannot be shadowed by a function. Assignments are
         * language operations, not external command lookup. */
        builtin = dsh_builtin_id(&name);
        /* COMMAND bypasses functions and does not expand a second alias.
         * Strip prefixes from the counted vector, without reevaluation. */
        while (builtin == DSH_BI_COMMAND) {
                command = 1;
                if (--argc == 0U || dsh_s6_from_counted(&name, *++argv) != 0)
                        return DSH_ERROR;
                if (dsh_s6_eq_text(&name, "-V")) {
                        builtin = DSH_BI_WHENCE;
                        break;
                }
                if (dsh_s6_eq_text(&name, "--")) {
                        if (--argc == 0U || dsh_s6_from_counted(&name, *++argv) != 0)
                                return DSH_ERROR;
                } else if (name.len != 0U && dsh_s6_get(&name, 0U) == '-')
                        return DSH_ERROR;
                builtin = dsh_builtin_id(&name);
        }
        if (builtin == DSH_BI_NONE && !command) {
                fn = dsh_find_function(&name);
                if (fn != 0 && !fn->name) fn = 0;
                if (fn == 0 && argc == 1U && (eq = dsh_find_equal(&name)) > 0)
                        if (!pidp) return dsh_exec_assignment(st, &name,
                            (unsigned int)eq);
        }
        /* Flush the current text sink before a redirection changes FD 1.
         * Inactive sinks are a no-op; failure must not replace the image. */
        if (builtin == DSH_BI_EXEC && !pidp && u_text_sink_flush() != 0)
                return DSH_ERROR;
        if (dsh_open_node_fds(flags, paths, basein, baseout, saved) != 0) {
                dsh_pipe_mask=oldpipes;
                return dsh_fd_status(st,1);
        }
        if (pidp) {
                if (builtin != DSH_BI_NONE || fn || (!command && argc==1U && dsh_find_equal(&name)>0))
                        rc = dsh_launch_pipeline_worker(st,original_argc,original_argv,pgrp_mode,pgrp,pidp,builtin,0,0U);
                else
                        rc = dsh_launch_external(st, argc, argv, &name,
                            pgrp_mode, pgrp, pidp);
        } else {
                /* Existing text ABI: builtins emit S6REC on non-TTY stdout.
                 * A containing function or capture may already own the sink. */
                if ((fn || builtin!=DSH_BI_NONE) && dsys_isatty(1)<0)
                        own_sink=u_text_sink_attach(1)==0;
                {
                        if (fn != 0)
                                rc = dsh_exec_function(st, fn, argc, argv);
                        else
                                rc=dsh_operations_v212(st,argc,argv,builtin,&name);
                }
                rc = dsh_fd_status(st, rc);
                if (rc < 0)
                        rc = dsh_run_external(st, argc, argv, &name);
        }
        if (rc == DSH_NOT_FOUND) {
                if (builtin == DSH_BI_WHENCE)
                        (void)dsh_s6_from_counted(&name, argv[1]);
                dsh_diagnostic("DSH: NOT FOUND: ",&name);
        }
        if (own_sink && u_text_sink_detach()!=0) rc=DSH_ERROR;
        dsh_redirect_restore(saved);
        dsh_pipe_mask=oldpipes;
        rc = dsh_fd_status(st,rc);
        return rc;
}

/* Only builtins materialize operands; no builtin reads beyond slot 2.
 * SOURCE borrows its complete counted positional view. */
static int
dsh_exec_simple_node(struct dsh_state *st, const kword_t *n,
    int basein, int baseout, unsigned int pgrp_mode,
    unsigned int pgrp, int *pidp)
{
        struct dsh_argv v;
        const kword_t *paths;
        int rc;

        dsh_argv_init(&v);
        if (dsh_expand_node_argv(st, n, &v, &paths) != 0)
                rc = DSH_ERROR;
        else {
                if (v.data != v.local)
                        dsh_heap_trim(v.data, v.used);
                rc = dsh_exec_simple_expanded(st, PF62_SIMPLE_FLAGS(*n), paths, v.argc, v.index,
                    basein, baseout, pgrp_mode, pgrp, pidp);
        }
        if (v.data != v.local)
                dsh_heap_free(v.data);
        return rc;
}

static unsigned int
dsh_job_status(const struct dsh_job_progress *job)
{
        return (unsigned int)(job->meta & DSH_JOB_STATUS_MASK);
}

static unsigned int
dsh_job_state(const struct dsh_job_progress *job)
{
        return (unsigned int)((job->meta >> DSH_JOB_STATE_SHIFT) &
            DSH_JOB_STATE_MASK);
}

static unsigned int
dsh_job_tty_mode(const struct dsh_job_progress *job)
{
        return (unsigned int)((job->meta >> DSH_JOB_TTY_SHIFT) &
            DSH_JOB_TTY_MASK);
}

static unsigned int
dsh_job_serial(const struct dsh_job_progress *job)
{
        return (unsigned int)((job->meta >> DSH_JOB_SERIAL_SHIFT) &
            DSH_JOB_SERIAL_MASK);
}

static void
dsh_job_set_state(struct dsh_job_progress *job, unsigned int state)
{
        job->meta &= ~((kword_t)DSH_JOB_STATE_MASK << DSH_JOB_STATE_SHIFT);
        job->meta |= (kword_t)(state & DSH_JOB_STATE_MASK) <<
            DSH_JOB_STATE_SHIFT;
}

static void
dsh_job_set_status(struct dsh_job_progress *job, unsigned int status)
{
        job->meta &= ~(kword_t)DSH_JOB_STATUS_MASK;
        job->meta |= (kword_t)(status & DSH_JOB_STATUS_MASK);
}

static void
dsh_job_set_tty(struct dsh_job_progress *job, unsigned int tty_mode)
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
dsh_job_store(struct dsh_state *st,
    const struct dsh_job_progress *progress,const struct dsh_s6 *command)
{
        unsigned int i;
        unsigned int serial;
        int was_used;

        for (i = 0U; i < DSH_MAX_JOBS; ++i)
                if (st->jobs[i] && st->jobs[i]->progress.pgrp == progress->pgrp)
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
        serial = was_used ? dsh_job_serial(&st->jobs[i]->progress) :
            (++st->job_serial & DSH_JOB_SERIAL_MASK);
        if (serial == 0U)
                serial = ++st->job_serial & DSH_JOB_SERIAL_MASK;
        st->jobs[i]->progress=*progress;
        st->jobs[i]->progress.meta=(progress->meta &
            ((1UL<<DSH_JOB_SERIAL_SHIFT)-1U)) |
            ((kword_t)serial<<DSH_JOB_SERIAL_SHIFT);
        if (command != 0)
                (void)dsh_s6_copy(&st->jobs[i]->command, command);
        else if (!was_used)
                dsh_s6_clear(&st->jobs[i]->command);
        return (int)i;
}

/* Common wait-event engine. The caller owns progress, not the engine.
 * Poll drains available events; a blocking wait returns on completion,
 * stop (unless ignored), interruption, or a permanent syscall error.
 * The return code describes the wait itself, not the child's exit code.
 * Blocking callers retain the full native status separately. The
 * persistent job descriptor keeps its existing eight-bit status field.
 * exact_mode: 0 group/job wait, 1 isolated worker child, 2 ordinary child. */
static int
dsh_wait_events_v210(struct dsh_job_progress *j,unsigned int selector,
    unsigned int flags,int exact_mode,unsigned int *full_status)
{
        kword_t status;
        int pid;
        unsigned int kind;
        while(j->remaining) {
                pid=dsys_wait(selector,&status,flags);
                if(pid<=0) {
                        if(flags) return 0;
                        if(pid<0 && dsh_trap_collect()) return DSH_WAIT_INTERRUPTED;
                        return DSH_ERROR;
                }
                if(!(selector&SYS_WAIT_PGRP_FLAG) && (unsigned int)pid!=selector)
                        return DSH_ERROR;
                kind=SYS_WAIT_STATUS_KIND(status);
                if(kind==SYS_WAIT_EXITED) {
                        --j->remaining;
                        if((unsigned int)pid==j->last_pid) {
                                unsigned int value=SYS_WAIT_STATUS_VALUE(status);
                                dsh_job_set_status(j,value);
                                if(full_status) *full_status=value;
                        }
                        if(!j->remaining) dsh_job_set_state(j,DSH_JOB_DONE);
                } else if(kind==SYS_WAIT_STOPPED) {
                        if(exact_mode!=1) {
                                dsh_job_set_state(j,DSH_JOB_STOPPED);
                                if(!flags) return 1;
                        }
                } else {
                        /* The ordinary single-child wait preserves its
                         * original unexpected-event failure contract. */
                        if(exact_mode==2) return DSH_ERROR;
                        if(kind==SYS_WAIT_CONTINUED)
                                dsh_job_set_state(j,DSH_JOB_RUNNING);
                }
        }
        return 0;
}

static int
dsh_wait_fresh_v210(struct dsh_state *st,unsigned int pgrp,
    unsigned int last_pid,unsigned int count,const struct dsh_s6 *label,
    int exact)
{
        struct dsh_job_progress j;
        unsigned int selector,mode,full_status=0;
        int rc;
        j.pgrp=pgrp;
        j.last_pid=last_pid;
        j.remaining=count;
        j.meta=0;
        selector=pgrp|(exact?0U:SYS_WAIT_PGRP_FLAG);
        do {
                rc=dsh_wait_events_v210(&j,selector,0U,
                    exact?(dsh_pipeline_worker_active?1:2):0,&full_status);
                if(rc!=1 && rc!=DSH_WAIT_INTERRUPTED) break;
                mode=DSH_JOB_TTY_NONE;
                if((st->tty_attached && (st->interactive || exact)) ||
                    (exact && rc==DSH_WAIT_INTERRUPTED && st->interactive))
                        mode=dsh_tty_mode();
                dsh_job_set_state(&j,rc==1?DSH_JOB_STOPPED:DSH_JOB_RUNNING);
                dsh_job_set_tty(&j,mode);
                if(dsh_job_store(st,&j,label)>=0) break;
                if(rc==1) {rc=DSH_ERROR;break;}
                /* No slot: retain ownership and defer trap delivery. */
        } while(1);
        if(st->interactive) dsh_tty_take(st);
        if(rc==DSH_WAIT_INTERRUPTED) return DSH_ERROR;
        return rc?rc:(int)full_status;
}

/* Resolve an explicit slot or pgrp, or the newest eligible job.
 * Slot numbers and process group numbers are distinct namespaces. */
static int
dsh_job_find(struct dsh_state *st, unsigned int argc, kword_t **argv,
    int stopped_only, int include_done)
{
        unsigned int number, serial, best_serial, state;
        int i, best, explicit_slot, explicit_group;

        if (argc > 2U)
                return -2;
        explicit_slot = -1;
        explicit_group = 0;
        number = 0U;
        if (argc == 2U) {
                if (dsh_record_get(argv[1], 0U) == '%') {
                        if (dsh_parse_uint(argv[1], 1U, &number) != 0 ||
                            number == 0U || number > DSH_MAX_JOBS)
                                return -2;
                        explicit_slot = (int)number - 1;
                } else {
                        if (dsh_parse_uint(argv[1], 0U, &number) != 0)
                                return -2;
                        explicit_group = 1;
                }
        }
        best = -1;
        best_serial = 0U;
        for (i = 0; i < (int)DSH_MAX_JOBS; ++i) {
                struct dsh_job *job = st->jobs[i];

                if (!job || (explicit_slot >= 0 && i != explicit_slot) ||
                    (explicit_group && job->progress.pgrp != number))
                        continue;
                state = dsh_job_state(&job->progress);
                if ((!include_done && state == DSH_JOB_DONE) ||
                    (stopped_only && state != DSH_JOB_STOPPED))
                        continue;
                if (argc == 2U)
                        return i;
                serial = dsh_job_serial(&job->progress);
                if (best < 0 || serial > best_serial) {
                        best = i;
                        best_serial = serial;
                }
        }
        return best;
}

static void
dsh_job_poll_one(struct dsh_state *st,unsigned int slot)
{
        struct dsh_job *job=st->jobs[slot];
        if(job && dsh_job_state(&job->progress)!=DSH_JOB_DONE)
                (void)dsh_wait_events_v210(&job->progress,
                    (dsh_pipeline_worker_active?0U:SYS_WAIT_PGRP_FLAG) |
                    job->progress.pgrp,SYS_WAIT_NOHANG,0,0);
}

static int
dsh_builtin_jobs(struct dsh_state *st, unsigned int argc)
{
        unsigned int i;
        unsigned int state;

        if (argc != 1U)
                return 2;
        for (i = 0U; i < DSH_MAX_JOBS; ++i)
                dsh_job_poll_one(st, i);
        for (i = 0U; i < DSH_MAX_JOBS; ++i) {
                if (!st->jobs[i])
                        continue;
                state = dsh_job_state(&st->jobs[i]->progress);
                (void)u_putc(1, '%');
                (void)u_put_uint(1, (kword_t)(i + 1U));
                (void)u_putc(1, ' ');
                (void)u_puts(1, state == DSH_JOB_STOPPED ? "STOPPED" :
                    state == DSH_JOB_DONE ? "DONE" : "RUNNING");
                if (state == DSH_JOB_DONE) {
                        (void)u_putc(1, ' ');
                        (void)u_put_uint(1,
                            (kword_t)dsh_job_status(&st->jobs[i]->progress));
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
        unsigned int full_status;

        job = st->jobs[slot];
        if (job == 0)
                return 0;
        dsh_job_poll_one(st, slot);
        if (dsh_job_state(&job->progress) == DSH_JOB_DONE) {
                rc = (int)dsh_job_status(&job->progress);
                dsh_job_release(st, slot);
                return rc;
        }
        if (foreground && st->tty_attached) {
                unsigned int mode;

                /* TTY_SETMODE is permitted only to the current foreground
                 * process group.  Restore the stopped job's terminal-global
                 * mode while DSH still owns the TTY, then hand foreground
                 * ownership to the job before CONT. A background job that
                 * has never owned the TTY needs ordinary cooked mode. */
                mode = dsh_job_tty_mode(&job->progress);
                if (mode == DSH_JOB_TTY_NONE)
                        mode = SYS_TTY_MODE_COOKED;
                dsh_tty_give(st, job->progress.pgrp, mode);
        }
        if (dsh_job_state(&job->progress) == DSH_JOB_STOPPED && !foreground)
                return 1;
        if (dsh_job_state(&job->progress) == DSH_JOB_STOPPED) {
                if (dsys_procctl(SYS_PROCCTL_EVENT_PGRP,
                    SYS_EVENT_ARG(job->progress.pgrp, SYS_EVENT_CONT)) < 0) {
                        if (foreground && st->tty_attached)
                                dsh_tty_take(st);
                        return 1;
                }
                dsh_job_set_state(&job->progress, DSH_JOB_RUNNING);
        }
        full_status=dsh_job_status(&job->progress);
        rc=dsh_wait_events_v210(&job->progress,
            (dsh_pipeline_worker_active?0U:SYS_WAIT_PGRP_FLAG) |
            job->progress.pgrp,0U,0,&full_status);
        if(rc==DSH_WAIT_INTERRUPTED)
                dsh_job_set_state(&job->progress,DSH_JOB_RUNNING);
        if(rc==1 || rc==DSH_WAIT_INTERRUPTED)
                dsh_job_set_tty(&job->progress,DSH_JOB_TTY_NONE);
        if (foreground && st->tty_attached) {
                unsigned int mode;

                mode = dsh_tty_mode();
                if (mode != DSH_JOB_TTY_NONE &&
                    (rc == DSH_WAIT_INTERRUPTED ||
                    dsh_job_state(&job->progress) == DSH_JOB_STOPPED))
                        dsh_job_set_tty(&job->progress, mode);
                dsh_tty_take(st);
        }
        if(rc==DSH_WAIT_INTERRUPTED) return DSH_ERROR;
        if(!rc) rc=(int)full_status;
        if(dsh_job_state(&job->progress)!=DSH_JOB_STOPPED || rc!=1)
                dsh_job_release(st,slot);
        return rc;
}

static int
dsh_builtin_wait(struct dsh_state *st, unsigned int argc, kword_t **argv)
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
        for (i = 0U; i < DSH_MAX_JOBS; ++i) {
                if (st->jobs[i])
                        status = dsh_wait_job_slot(st, i, 0);
                if (dsh_trap_pending & 7U) return DSH_ERROR;
        }
        return status;
}

static int
dsh_builtin_fg(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        int slot;

        if(dsh_pipeline_worker_active) return 126;
        slot = dsh_job_find(st, argc, argv, 0, 0);
        if (slot == -2)
                return 2;
        if (slot < 0)
                return 1;
        return dsh_wait_job_slot(st, (unsigned int)slot, 1);
}

static int
dsh_builtin_bg(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        struct dsh_job *job;
        int slot;

        if(dsh_pipeline_worker_active) return 126;
        slot = dsh_job_find(st, argc, argv, 1, 0);
        if (slot == -2)
                return 2;
        if (slot < 0)
                return 1;
        job = st->jobs[slot];
        if (dsys_procctl(SYS_PROCCTL_EVENT_PGRP,
            SYS_EVENT_ARG(job->progress.pgrp, SYS_EVENT_CONT)) < 0)
                return 1;
        dsh_job_set_state(&job->progress, DSH_JOB_RUNNING);
        return 0;
}

static int
dsh_pipeline_collect(const kword_t *n,const kword_t **stages,unsigned int *countp)
{
        if (PF62_TYPE(*n) == DSH_N_PIPE) {
                if (dsh_pipeline_collect(pf62_child(n,0U),stages,countp) != 0 ||
                    dsh_pipeline_collect(pf62_child(n,1U),stages,countp) != 0)
                        return -1;
                return 0;
        }
        if (PF62_TYPE(*n) != DSH_N_SIMPLE || *countp >= DSH_PIPE_MAX_STAGES)
                return -1;
        stages[(*countp)++] = n;
        return 0;
}

static void
dsh_pipeline_label(const kword_t *const *stages,
    unsigned int count, struct dsh_s6 *label)
{
        int i;

        dsh_s6_clear(label);
        for (i = 0U; i < (int)count && (int)label->len < (int)DSH_S6_MAX_CHARS; ++i) {
                if (i != 0U) {
                        if (dsh_s6_append(label, ' ') != 0 ||
                            dsh_s6_append(label, '!') != 0 ||
                            dsh_s6_append(label, ' ') != 0)
                                return;
                }
                if (dsh_s6_append_record(label, PF62_START(stages[i])) != 0)
                        return;
        }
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

/* A scoped child retains its complete subtree until EXIT. Retry only
 * temporary kernel transitions; never address the enclosing group. */
static int
dsh_wait_inner_pipeline(const int *pids,unsigned int count,int cancel);

static int
dsh_publish_background(struct dsh_state *st, unsigned int pgrp,
    const int *pids, unsigned int count, const struct dsh_s6 *label)
{
        struct dsh_job_progress j;
        int slot,own_sink=0;

        j.pgrp=pgrp;
        j.last_pid=(unsigned int)pids[count-1U];
        j.remaining=count;
        j.meta=(kword_t)DSH_JOB_TTY_NONE<<DSH_JOB_TTY_SHIFT;
        slot=dsh_job_store(st,&j,label);
        if (slot < 0) {
                (void)u_puts(2, "DSH: JOB TABLE FULL");
                (void)u_crlf(2);
                (void)dsh_wait_inner_pipeline(pids,count,1);
                return DSH_ERROR;
        }
        if(dsh_pipeline_worker_active && dsys_isatty(1)<0)
                own_sink=u_text_sink_attach(1)==0;
        (void)u_putc(1, '%');
        (void)u_put_uint(1, (kword_t)((unsigned int)slot + 1U));
        (void)u_crlf(1);
        if(own_sink) (void)u_text_sink_detach();
        else if(dsh_pipeline_worker_active) (void)u_text_sink_flush();
        return 0;
}

static int dsh_exec_background_group(struct dsh_state *st,
    const kword_t *group);

/* Nested foreground pipelines belong to the enclosing job's group.
 * Only wait for direct stage children. On partial launch failure close
 * endpoints first, then terminate the started stages, not the group. */
static int
dsh_wait_inner_pipeline(const int *pids,unsigned int count,int cancel)
{
        unsigned int i,refused=0U,pass;
        kword_t status;
        int rc,result=0;
        if (cancel)
                for (i=0U;i<count;++i) {
                        do {
                                rc=dsys_procctl(SYS_PROCCTL_SCOPE_CANCEL,
                                    (unsigned int)pids[i]);
                                if(rc==SYS_SCOPE_CANCEL_BUSY) (void)dsys_sleep(1U);
                        } while(rc==SYS_SCOPE_CANCEL_BUSY);
                        if(rc) {refused|=1U<<i;result=DSH_ERROR;}
                }
        /* Reap accepted cancellations first, even if a different child
         * was refused. Still own every refused PID until its exact WAIT;
         * never substitute group TERM or discard a valid live child. */
        for(pass=0U;pass<=(refused!=0U);++pass)
                for (i=0U;i<count;++i) {
                        if(((refused>>i)&1U)!=pass) continue;
                        do {
                                rc=dsys_wait((unsigned int)pids[i],&status,0U);
                                if (rc<0 && dsh_trap_collect()) continue;
                                if (rc!=pids[i]) {result=DSH_ERROR;break;}
                                if (SYS_WAIT_STATUS_KIND(status)==SYS_WAIT_EXITED) {
                                        if (i+1U==count && result==0)
                                                result=(int)SYS_WAIT_STATUS_VALUE(status);
                                        break;
                                }
                        } while (1);
                }
        return result;
}

#if !DSH_MINIMAL_PROFILE
static int dsh_launch_background_tree(struct dsh_state *,const kword_t *);
#endif

static int
dsh_exec_pipeline(struct dsh_state *st, const kword_t *root, int background)
{
        struct dsh_s6 label;
        const kword_t *stages[DSH_PIPE_MAX_STAGES];
        unsigned int count;
        unsigned int i;
        unsigned int pgrp;
        int prev_read;
        int next_read;
        int next_write;
        int pid;
        int inner_pids[DSH_PIPE_MAX_STAGES];
        unsigned int started=0U;
        int rc;
        kword_t pair;

        if (background && dsh_pipeline_worker_active) return 126;
        count = 0U;
        if (dsh_pipeline_collect(root, stages, &count) != 0 ||
            count == 0U)
                return 126;
        dsh_pipeline_label(stages, count, &label);
        pgrp = 0U;
        prev_read = -1;
        for (i = 0U; i < count; ++i) {
                int infd;
                int outfd;
                unsigned int mode = SYS_RUN_SCOPED | (dsh_pipeline_worker_active ?
                    SYS_RUN_PGRP_INHERIT : (i == 0U ?
                    SYS_RUN_PGRP_NEW : SYS_RUN_PGRP_JOIN));

                next_read = -1;
                next_write = -1;
                if (i + 1U < count) {
                        pair = dsh_fd_pipe();
                        if (pair == (kword_t)-1) {
                                rc = DSH_ERROR;
                                goto pipeline_launch_fail;
                        }
                        next_read = (int)((pair >> 18U) & 0777777UL);
                        next_write = (int)(pair & 0777777UL);
                }
                infd = prev_read >= 0 ? prev_read : 0;
                outfd = next_write >= 0 ? next_write : 1;
                pid = -1;
                rc = dsh_exec_simple_node(st, stages[i], infd,
                    outfd, mode, pgrp, &pid);
                /* A post-RUN descriptor restoration failure still owns
                 * the child; record it before testing the launch status. */
                if (pid >= 0)
                        inner_pids[started++]=pid;
                if (rc != 0)
                        goto pipeline_launch_fail;
                if (pid < 0) {
                        rc = DSH_ERROR;
                        goto pipeline_launch_fail;
                }
                if (prev_read >= 0)
                        (void)dsh_fd_close(prev_read);
                if (next_write >= 0)
                        (void)dsh_fd_close(next_write);
                prev_read = next_read;
                if (i == 0U && !dsh_pipeline_worker_active) {
                        pgrp = (unsigned int)pid;
                        /* Noninteractive group workers cannot steal the
                         * original shell's foreground TTY ownership. */
                        if (!background && st->interactive &&
                            st->tty_attached)
                                dsh_tty_give(st, pgrp, SYS_TTY_MODE_COOKED);
                }
        }
        if (dsh_pipeline_worker_active)
                return dsh_wait_inner_pipeline(inner_pids,started,0);
        if (background)
                return dsh_publish_background(st, pgrp,inner_pids,count,&label);
        return dsh_wait_fresh_v210(st,pgrp,(unsigned int)inner_pids[count-1U],count,
            &label,0);

pipeline_launch_fail:
        if (prev_read >= 0)
                (void)dsh_fd_close(prev_read);
        if (next_read >= 0)
                (void)dsh_fd_close(next_read);
        if (next_write >= 0)
                (void)dsh_fd_close(next_write);
        (void)dsh_wait_inner_pipeline(inner_pids,started,1);
        if (!background && st->interactive && st->tty_attached)
                dsh_tty_take(st);
        return rc;
}

static int
dsh_exec_loop(struct dsh_state *st,const kword_t *n,int until)
{
        int cond, flow;
        int status = 0;

        ++dsh_loop_depth;
        for (;;) {
                cond = dsh_exec_node(st,pf62_child(n,0U));
                flow = dsh_loop_flow(st);
                if (flow != 0) {
                        status = cond;
                        if (flow < 0)
                                break;
                        continue;
                }
                if ((!until && cond != 0) || (until && cond == 0))
                        break;
                status = dsh_exec_node(st,pf62_child(n,1U));
                if (dsh_loop_flow(st) < 0)
                        break;
        }
        --dsh_loop_depth;
        return status;
}

static int
dsh_exec_for(struct dsh_state *st,const kword_t *n)
{
        struct dsh_s6 value, name;
        unsigned int i;
        const kword_t *p;
        int status;

        (void)dsh_s6_from_counted(&name, ir58_arg(n,0));
        p = ir58_arg(n,1U);
        status = 0;
        ++dsh_loop_depth;
        for (i = 1U; i < PF62_ARGC(*n); ++i) {
                if (dsh_expand_record(st, p, &value, 0) != 0 ||
                    dsh_assign_var(st, &name, &value, 0) != 0) {
                        status = DSH_ERROR;
                        break;
                }
                p += dsh_record_words(p);
                status = dsh_exec_node(st,pf62_child(n,0U));
                if (dsh_loop_flow(st) < 0)
                        break;
        }
        --dsh_loop_depth;
        return status;
}

/* Return selected body through out, null for no match; -1 on
 * expansion failure. Scratch dies before the selected body executes. */
static int
dsh_case_select(struct dsh_state *st,const kword_t *n,const kword_t **out)
{
        struct dsh_s6 value, pattern;
        struct dsh_mask pattern_quote;
        const kword_t *arm;
        int i;

        if (PF62_ARGC(*n) != 1U ||
            dsh_expand_record(st, ir58_arg(n,0), &value, 0) != 0)
                return -1;
        arm = pf62_child(n,0U);
        while (arm) {
                const kword_t *p;
                if (PF62_TYPE(*arm) != DSH_N_CASE_ARM)
                        return -1;
                p = PF62_START(arm);
                for (i = 0; i < (int)PF62_ARGC(*arm); ++i) {
                        if (dsh_expand_record(st, p, &pattern, &pattern_quote) != 0)
                                return -1;
                        if (dsh_wild_match(&value,&pattern,&pattern_quote)) {
                                *out=pf62_child(arm,0U);
                                return 0;
                        }
                        p += dsh_record_words(p);
                }
                arm = pf62_child(arm,1U);
        }
        *out=0;
        return 0;
}

/* Tail transitions reuse this evaluator frame. Only evaluations whose
 * result must be inspected (conditions and non-final list elements)
 * recurse through the status-publishing boundary. */
static int
dsh_exec_node(struct dsh_state *st, const kword_t *n)
{
        int status, type;

        for (;;) {
                if (!n) {
                        status = DSH_ERROR;
                        break;
                }
                type = PF62_TYPE(*n);
                switch (type) {
                case DSH_N_EMPTY:
                        status = 0;
                        goto done;
                case DSH_N_SIMPLE:
                        status = dsh_exec_simple_node(st, n, 0, 1,
                            SYS_RUN_PGRP_INHERIT, 0U, 0);
                        goto done;
                case DSH_N_LIST:
                case DSH_N_AND:
                case DSH_N_OR:
                case DSH_N_IF:
                        status = dsh_exec_node(st, pf62_child(n, 0U));
                        if (dsh_flow_pending(st))
                                goto done;
                        if ((type == DSH_N_AND && status != 0) ||
                            (type == DSH_N_OR && status == 0))
                                goto done;
                        if (type == DSH_N_IF && status != 0) {
                                n = pf62_child(n, 2U);
                                if (!n) {
                                        status = 0;
                                        goto done;
                                }
                        } else
                                n = pf62_child(n, 1U);
                        break;
                case DSH_N_NOT:
                        status = dsh_exec_node(st, pf62_child(n, 0U));
                        if (!dsh_flow_pending(st))
                                status = status == 0 ? 1 : 0;
                        goto done;
                case DSH_N_FOR:
                        status = dsh_exec_for(st, n);
                        goto done;
                case DSH_N_WHILE:
                case DSH_N_UNTIL:
                        status = dsh_exec_loop(st, n, type == DSH_N_UNTIL);
                        goto done;
                case DSH_N_CASE:
                        if (dsh_case_select(st, n, &n)) {
                                status = DSH_ERROR;
                                goto done;
                        }
                        if (!n) {
                                status = 0;
                                goto done;
                        }
                        break;
                case DSH_N_GROUP:
                        n = pf62_child(n, 0U);
                        break;
                case DSH_N_PIPE:
                        status = dsh_exec_pipeline(st, n, 0);
                        goto done;
                case DSH_N_BG:
#if DSH_MINIMAL_PROFILE
                        if (dsh_pipeline_worker_active || dsh_background_group_active) {
                                status=126; goto done;
                        }
#else
                        if (dsh_pipeline_worker_active) {
                                status=dsh_launch_background_tree(st,pf62_child(n,0U));
                                goto done;
                        }
#endif
                        n=pf62_child(n,0U);
                        type=PF62_TYPE(*n);
                        if (type==DSH_N_PIPE || type==DSH_N_SIMPLE)
                                status=dsh_exec_pipeline(st,n,1);
                        else if (type==DSH_N_GROUP)
                                status=dsh_exec_background_group(st,n);
                        else
                                status=126;
                        goto done;
                case DSH_N_DEF:
                        status = dsh_define_function(st, n);
                        goto done;
                case DSH_N_SUBST:
                        status = 126;
                        goto done;
                default:
                        status = DSH_ERROR;
                        goto done;
                }
        }
done:
        /* Publish every completed command, including recursive children. */
        status = dsh_fd_status(st, status);
        st->status = (unsigned int)status;
        (void)dsh_trap_poll(st);
        return status;
}

static int
dsh_script_depth(struct dsh_script *script, const kword_t *tokens,
    unsigned int ntokens)
{
        unsigned int i;
        int depth;

        depth = (int)script->depth;
        for (i = 0U; i < ntokens; ++i) {
                unsigned int kw = dsh_record_kw(tokens);
                tokens+=dsh_record_words(tokens);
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

/* Grow the flat stream without moving its live prefix if possible.
 * A replacement remains unpublished until the caller commits its fill. */
static kword_t *
dsh_script_reserve_v198(struct dsh_script *script, unsigned int total)
{
        kword_t *p=script->tokens;
        unsigned int i;
        if (!dsh_heap_grow(p,total)) {
                p=dsh_heap_alloc(total);
                if (!p) return 0;
                for (i=0U;i<script->words;++i) p[i]=script->tokens[i];
        }
        return p;
}

static int
dsh_script_append(struct dsh_script *script, const struct dsh_line *line)
{
        kword_t *payload;
        unsigned int base,count,actual,words,actual_words,total,at;
        int rc;

        base=script->ntokens;
        if (base) {
                if (base>=DSH_SCRIPT_MAX_TOKENS) return DSH_E_OVERFLOW;
                ++base;
        }
        rc=dsh_lex_flat_v198(line,DSH_SCRIPT_MAX_TOKENS-base,&count,0,0,&words);
        if (rc!=DSH_OK || !count) return rc;
        at=script->words;
        total=at+words+(base!=0U);
        payload=dsh_script_reserve_v198(script,total);
        if (!payload) return DSH_E_OVERFLOW;
        if (base) payload[at++]=(kword_t)DSH_T_SEMI<<DSH_RECORD_TYPE_SHIFT;
        rc=dsh_lex_flat_v198(line,count,&actual,0,payload+at,&actual_words);
        if (rc!=DSH_OK || actual!=count || actual_words!=words) {
                if (payload!=script->tokens) dsh_heap_free(payload);
                else dsh_heap_trim(payload,script->words);
                return rc!=DSH_OK ? rc : DSH_E_ARG;
        }
        if (payload!=script->tokens) dsh_heap_free(script->tokens);
        script->tokens=payload;
        script->ntokens=base+count;
        script->words=total;
        return DSH_OK;
}

/* Grow by the maximum header count and move the input right once.
 * Output consumes its prefix; if fragmentation prevents growth,
 * allocate a separate output extent. Both paths use one parser. */
typedef char dsh_postfix_scratch_fits_v197[
    DSH_RUN_LOCAL_WORDS >= PF63_SCRATCH_WORDS ? 1 : -1];

static int
dsh_script_execute(struct dsh_state *st, struct dsh_script *script,
    int *status)
{
        struct dsh_script *saved_workspace;
        kword_t *body, *input, *old;
        unsigned int base, capacity, reserve, root, used, words, i;
        int rc;

        if (!script->ntokens) {
                dsh_script_init(script);
                *status=0;
                return DSH_OK;
        }
        base=dsh_nodes_active;
        if (base>=DSH_PARSE_MAX_NODES) return DSH_E_OVERFLOW;
        capacity=script->ntokens*2U;
        if (capacity>DSH_PARSE_MAX_NODES-base)
                capacity=DSH_PARSE_MAX_NODES-base;
        reserve=script->words+capacity;
        old=(kword_t *)script->tokens;
        input=old;
        body=old;
        if (dsh_heap_grow(old,reserve)) {
                i=script->words;
                while (i) {
                        --i;
                        old[capacity+i]=old[i];
                }
                input=old+capacity;
        } else {
                body=dsh_heap_alloc(reserve);
                if (!body) return DSH_E_OVERFLOW;
        }
        rc=dsh_parse_postfix_v197(input,script->ntokens,body,reserve,
            capacity,&root,&used,0,&words,0,dsh_run_block);
        if (body!=old) dsh_heap_free(old);
        script->tokens=0;
        dsh_script_init(script);
        if (rc==DSH_OK) {
                /* Keep the reserved extent across sequential commands.
                 * Active bodies are private; nested SOURCE uses the
                 * detached workspace and releases it at its file boundary. */
                dsh_nodes_active=base+used;
                saved_workspace=dsh_script_workspace;
                dsh_script_workspace=script;
                *status=dsh_exec_node(st,body+root);
                dsh_script_workspace=saved_workspace;
                dsh_nodes_active=base;
                /* Evaluation is finished. Definitions own their copies.
                 * The next append starts at offset zero, reusing capacity. */
                dsh_script_init(script);
                script->tokens=body;
        } else
                dsh_heap_free(body);
        return rc;
}

#if !DSH_MINIMAL_PROFILE
/* Pending here-document owns only the tail of the existing token arena.
 * One document per physical command line, last two tokens << DELIMITER.
 * On completion replace delimiter by a typed opaque S6REC record. No
 * additional persistent state or temporary files; the body fits one pipe. */
#define DSH_HERE_PENDING 0400000U
#define DSH_HERE_FAILED  0200000U

static int
dsh_here_start(kword_t *p, unsigned int count)
{
        while (count) {
                if (DSH_RECORD_TYPE(p)==DSH_T_HERE) {
                        if (count!=2U) return DSH_E_SYNTAX;
                        p+=dsh_record_words(p);
                        if (DSH_RECORD_TYPE(p)!=DSH_T_WORD || !DSH_RECORD_LEN(p))
                                return DSH_E_SYNTAX;
                        /* Hide delimiter keywords from the depth scan. */
                        p[0]=(p[0]&~((kword_t)037U<<DSH_RECORD_TYPE_SHIFT)) |
                            ((kword_t)DSH_T_HERE<<DSH_RECORD_TYPE_SHIFT);
                        return 1;
                }
                --count;
                p+=dsh_record_words(p);
        }
        return 0;
}

static int
dsh_here_feed(struct dsh_script *script,const struct dsh_line *line)
{
        kword_t *p,*old,*data,*base;
        unsigned int i,off,used,n;
        old=script->tokens;
        p=old;
        /* The delimiter is the last token. Its raw body follows it
         * but is not part of the token stream until completion. */
        for (i=1U;i<script->ntokens;++i) p+=dsh_record_words(p);
        off=(unsigned int)(p-old);
        data=p+dsh_record_words(p);
        used=script->words-(unsigned int)(data-old);
        for (i=0U;i<line->len && i<DSH_RECORD_LEN(p);++i)
                if (dsh_line_get(line,i)!=dsh_record_get(p,i)) break;
        if (i==line->len && i==DSH_RECORD_LEN(p)) {
                if (script->depth&DSH_HERE_FAILED) return DSH_E_OVERFLOW;
                p[0]=((kword_t)(DSH_T_HERE|DSH_T_QUOTED)<<DSH_RECORD_TYPE_SHIFT)|used*6U;
                for (i=0U;i<used;++i) p[i+1U]=data[i];
                script->words=off+1U+used;
                script->depth &= ~DSH_HERE_PENDING;
                dsh_heap_trim(old,script->words);
                return 0;
        }
        if (script->depth&DSH_HERE_FAILED) return 1;
        n=1U+(line->len+5U)/6U;
        if (n>DSH_HERE_WORDS-used) goto overflow;
        base=dsh_script_reserve_v198(script,script->words+n);
        if (!base) goto overflow;
        if (base!=old) {
                dsh_heap_free(old);
                script->tokens=base;
        }
        data=base+script->words;
        data[0]=(1UL<<30U)|line->len;
        for (i=1U;i<n;++i) data[i]=line->words[i-1U];
        script->words+=n;
        return 1;
overflow:
        /* Drain through the delimiter, never execute a rejected body. */
        script->depth |= DSH_HERE_FAILED;
        return 1;
}

#endif

int
dsh_script_feed(struct dsh_state *st, struct dsh_script *script,
    const struct dsh_line *line, int *status, unsigned int *need_more)
{
        unsigned int old, at, count;
        kword_t *base;
        int rc;

        if (st == 0 || script == 0 || line == 0 || status == 0 ||
            need_more == 0)
                return DSH_E_ARG;
        *need_more = 0U;
        *status = (int)st->status;
#if !DSH_MINIMAL_PROFILE
        if (script->depth & DSH_HERE_PENDING) {
                rc=dsh_here_feed(script,line);
                if (rc<0) return rc;
                if (rc || script->depth) {
                        *need_more=1U;
                        return DSH_OK;
                }
                return dsh_script_execute(st,script,status);
        }
#endif
        old = script->ntokens;
        at = script->words;
        rc = dsh_script_append(script, line);
        if (rc != DSH_OK)
                return rc;
        if (old == script->ntokens) {
                *need_more = script->depth != 0U;
                return DSH_OK;
        }
        base = script->tokens + at + (old != 0U);
        count = script->ntokens - old - (old != 0U);
        {
#if !DSH_MINIMAL_PROFILE
                int here=dsh_here_start(base,count);
                if (here<0) return here;
#endif
                rc = dsh_script_depth(script, base, count);
                if (rc != DSH_OK) return rc;
#if !DSH_MINIMAL_PROFILE
                if (here) script->depth |= DSH_HERE_PENDING;
#endif
        }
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
 * same postfix arena. No token pointer array on the user stack. */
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

#include "dsh_pipe_worker_v155.h"
#include "dsh_pipe_functions_v140.h"

/* Regular ASTs use the compact executor's existing validated postfix wire.
 * Lower before RUN: no source quoting, line reconstruction or heredoc
 * delimiter synthesis. Preserve the existing exported-environment group
 * worker semantics and the full postfix span limit. */
static int
dsh_group_transfer(int fd,kword_t *p,unsigned int words,int writing)
{
        int n;
        while(words) {
                n=writing ? dsys_write_words(fd,p,words|SYS_WRITE_PIPE_NOEVENT) :
                    dsys_read_words(fd,p,words);
                if(n<=0 || (unsigned int)n>words) return -1;
                p+=n;words-=(unsigned int)n;
        }
        return 0;
}

static int
dsh_exec_background_group(struct dsh_state *st,const kword_t *group)
{
        struct dsh_s6 label;
        kword_t pair, header;
        const kword_t *root;
        int read_fd,write_fd,pid,rc;

        dsh_s6_clear(&label);
        label.len=5U;
        label.words[0]=0424547515600UL; /* SIXBIT BEGIN */
        root=pf62_child(group,0U);
        header=(0137UL<<18U)|PF62_SPAN(*root);
        pair=dsh_fd_pipe();
        if(pair==(kword_t)-1)
                return DSH_ERROR;
        read_fd=(int)((pair>>18U)&0777777UL);
        write_fd=(int)(pair&0777777UL);
        rc=dsh_launch_worker(st,0,read_fd,1,&pid);
        (void)dsh_fd_close(read_fd);
        if(rc!=0) {
                (void)dsh_fd_close(write_fd);
                return rc;
        }
        rc=dsh_group_transfer(write_fd,&header,1U,1);
        if(!rc)
                rc=dsh_group_transfer(write_fd,(kword_t *)PF62_START(root),
                    (unsigned int)(header&0777777UL),1);
        (void)dsh_fd_close(write_fd);
        if(rc!=0) {
                (void)dsh_wait_inner_pipeline(&pid,1U,1);
                return DSH_ERROR;
        }
        return dsh_publish_background(st,(unsigned int)pid,&pid,1U,&label);
}


/* Keep the top-level record budget when executing a received list. */
static int
dsh_group_run_records(struct dsh_state *st,const kword_t *root)
{
        int rc;
        while(PF62_TYPE(*root)==DSH_N_LIST) {
                rc=dsh_group_run_records(st,pf62_child(root,0U));
                if(st->exit_requested)
                        return rc;
                root=pf62_child(root,1U);
        }
        dsh_nodes_active=PF62_COUNT(*root);
        rc=dsh_exec_node(st,root);
        dsh_nodes_active=0U;
        return rc;
}

int
dsh_ir_worker_v62(struct dsh_state *st)
{
        kword_t header,extra,*body;
        unsigned int words;
        int rc=DSH_ERROR;
        if(dsh_group_transfer(0,&header,1U,0) ||
            (header>>18U)!=0137UL || !(header&0777777UL) ||
            (header&0777777UL)>PF62_MAX_WORDS) return DSH_ERROR;
        words=(unsigned int)(header&0777777UL);
        body=dsh_heap_alloc(words);
        if(!body) {
                /* RUN admitted the receiver; consume its promised body
                 * even on heap refusal so the sender does not hit PIPE. */
                while(words-- && !dsh_group_transfer(0,&extra,1U,0)) ;
                return DSH_ERROR;
        }
#if DSH_MINIMAL_PROFILE
        dsh_background_group_active=1U;
#endif
        if(!dsh_group_transfer(0,body,words,0) &&
            dsys_read_words(0,&extra,1U)==0 && !pf62_validate(body,words))
                rc=dsh_group_run_records(st,body+words-1U);
        dsh_heap_free(body);
        return rc;
}

#if !DSH_MINIMAL_PROFILE
/* A standard-profile local supervisor borrows the validated subtree. */
static int
dsh_launch_background_tree(struct dsh_state *st,const kword_t *root)
{
        struct dsh_s6 label;
        int pid,rc;
        rc=dsh_launch_pipeline_worker(st,0U,0,SYS_RUN_SCOPED|SYS_RUN_PGRP_INHERIT,
            0U,&pid,DSH_BI_NONE,PF62_START(root),PF62_SPAN(*root));
        if(rc) return rc;
        dsh_s6_clear(&label);label.len=2U;label.words[0]=0424700000000UL;
        return dsh_publish_background(st,(unsigned int)pid,&pid,1U,&label);
}
#endif
