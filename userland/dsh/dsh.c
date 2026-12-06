#include "dsh.h"
#include "text.h"
#include "dsh_heap.h"
#include "../edcore/edcore.h"

/* Keep the history implementation available but omit it from small-memory
 * builds until the interactive line editor is an explicit target. */
#ifndef DSH_ENABLE_HISTORY
#define DSH_ENABLE_HISTORY 0
#endif

static struct dsh_line dsh_input_line;
static struct dsh_state dsh_main_state;

/* Cache at most sixteen variable-sized records, without growing APR. */
#define DSH_HISTORY_MAX 16U
#if DSH_ENABLE_HISTORY
#define DSH_HISTORY_BUDGET 512U
#define DSH_HISTORY_S6REC_TEXT (1UL << 30)

/* Each cache record contains next, character count, and packed payload.
 * The persistent file remains authoritative for evicted records.
 */
static kword_t *dsh_history;
static unsigned int dsh_history_count;
/* Charge the worst allocator overhead (two header and two slack words)
 * in addition to the two record header words and the packed payload. */
static unsigned int dsh_history_cost;
static struct dsh_s6 dsh_history_path;
static unsigned int dsh_history_persistent;
static int dsh_history_disk_dirty;
#endif

static void dsh_put_prompt(struct dsh_state *st, unsigned int more);
static int dsh_s6_literal(struct dsh_s6 *dst, const char *text);

/* The caller supplies raw SIXBIT codes or EDCORE_ERASE. */
static int
dsh_input_edit(unsigned int pos, int code)
{
        return edcore_s6_edit(dsh_input_line.words, &dsh_input_line.len,
            DSH_LINE_MAX_CHARS, pos, code);
}

#if DSH_ENABLE_HISTORY
static void
dsh_echo_back(unsigned int n)
{
        while (n-- != 0U)
                (void)u_putc(1, '\b');
}

static void
dsh_echo_to_end(unsigned int *cursor)
{
        while (*cursor < dsh_input_line.len) {
                (void)u_putc(1, dsh_line_get(&dsh_input_line, *cursor));
                ++*cursor;
        }
}

static void
dsh_echo_replace_line(const struct dsh_line *line, unsigned int *cursor)
{
        unsigned int old_len;
        unsigned int i;

        old_len = dsh_input_line.len;
        dsh_echo_to_end(cursor);
        dsh_echo_back(old_len);
        for (i = 0U; i < old_len; ++i)
                (void)u_putc(1, ' ');
        dsh_echo_back(old_len);
        dsh_input_line = *line;
        for (i = 0U; i < dsh_input_line.len; ++i)
                (void)u_putc(1, dsh_line_get(&dsh_input_line, i));
        *cursor = dsh_input_line.len;
}

/* Unlink before freeing: the heap may immediately return the tail. */
static void
dsh_history_evict(void)
{
        kword_t *p, *prev;

        p = dsh_history;
        if (p == 0)
                return;
        prev = 0;
        while (p[0] != 0UL) {
                prev = p;
                p = (kword_t *)(unsigned long)p[0];
        }
        if (prev != 0)
                prev[0] = 0;
        else {
                dsh_history = 0;
                dsh_history_disk_dirty = 0;
        }
        --dsh_history_count;
        dsh_history_cost -= (unsigned int)(((int)p[1] + 5) / 6) + 6U;
        dsh_heap_free(p);
}
#endif

/* Invoked by the mandatory heap path before requesting another APR page.
 * No allocation, I/O, or references to a freed history record survive. */
void
dsh_history_discard(void)
{
#if DSH_ENABLE_HISTORY
        kword_t *p;

        while ((p = dsh_history) != 0) {
                dsh_history = (kword_t *)(unsigned long)p[0];
                dsh_heap_free(p);
        }
        dsh_history_count = 0U;
        dsh_history_cost = 0U;
        dsh_history_disk_dirty = 0;
#endif
}

#if DSH_ENABLE_HISTORY
static void
dsh_history_remember(const struct dsh_line *line)
{
        kword_t *p;
        unsigned int i, words;

        if (line->len == 0U)
                return;
        words = (unsigned int)(((int)line->len + 5) / 6);
        while (dsh_history_count == DSH_HISTORY_MAX ||
            dsh_history_cost > DSH_HISTORY_BUDGET - (words + 6U) ||
            (p = dsh_heap_try(words + 2U)) == 0) {
                if (dsh_history == 0)
                        return;
                dsh_history_evict();
        }
        p[0] = (kword_t)(unsigned long)dsh_history;
        p[1] = line->len;
        for (i = 0U; i < words; ++i)
                p[i + 2U] = line->words[i];
        dsh_history = p;
        ++dsh_history_count;
        dsh_history_cost += words + 6U;
}

static void
dsh_history_path_init(struct dsh_state *st)
{
        struct dsh_s6 name;
        const struct dsh_s6 *value;
        const char *suffix;
        unsigned int i;

        dsh_history_persistent = 0U;
        dsh_s6_clear(&dsh_history_path);
        if (dsh_s6_literal(&name, "HISTFILE") != 0)
                return;
        value = dsh_var_get(st, &name);
        if (value != 0) {
                if (value->len != 0U &&
                    dsh_s6_copy(&dsh_history_path, value) == 0)
                        dsh_history_persistent = 1U;
                return;
        }
        if (dsh_s6_literal(&name, "HOME") != 0)
                return;
        value = dsh_var_get(st, &name);
        if (value == 0 || value->len == 0U ||
            dsh_s6_copy(&dsh_history_path, value) != 0)
                return;
        suffix = "/.DSH_HISTORY";
        /* HOME=/ is the normal ROOT login; avoid constructing //... . */
        if (dsh_s6_get(&dsh_history_path,
            dsh_history_path.len - 1U) == '/')
                ++suffix;
        for (i = 0U; suffix[i] != 0; ++i)
                if (dsh_s6_append(&dsh_history_path, suffix[i]) != 0) {
                        dsh_s6_clear(&dsh_history_path);
                        return;
                }
        dsh_history_persistent = 1U;
}

/* A cache miss scans the valid S6REC prefix, retaining only the offsets
 * of the last sixteen nonempty records. No heap is needed for disk recall.
 * Reopen the buffered reader at the selected record after seeking.
 */
static int
dsh_history_get(unsigned int index, struct dsh_line *line)
{
        struct u_text_reader reader;
        kword_t path[U_PATH_WORDS];
        kword_t rec[DSH_LINE_MAX_WORDS + 1U];
        kword_t offsets[DSH_HISTORY_MAX];
        kword_t *p;
        kword_t offset;
        unsigned int i, words, count;
        int fd, n;

        if (index >= DSH_HISTORY_MAX)
                return 0;
        p = dsh_history;
        for (i = 0U; p != 0 && i < index; ++i)
                p = (kword_t *)(unsigned long)p[0];
        if (p != 0) {
                dsh_line_clear(line);
                line->len = (unsigned int)p[1];
                words = (unsigned int)(((int)line->len + 5) / 6);
                for (i = 0U; i < words; ++i)
                        line->words[i] = p[i + 2U];
                return 1;
        }
        if (!dsh_history_persistent || dsh_history_disk_dirty ||
            dsh_s6_pack(&dsh_history_path, path, U_PATH_WORDS) != 0)
                return 0;
        fd = dsys_open(path, SYS_O_RDONLY);
        if (fd < 0)
                return 0;
        (void)u_text_open_fd(&reader, fd);
        offset = 0UL;
        count = 0U;
        while ((n = u_text_gets6(&reader, rec,
            DSH_LINE_MAX_WORDS + 1U)) >= 0) {
                if (n != 0) {
                        offsets[count & (DSH_HISTORY_MAX - 1U)] = offset;
                        ++count;
                }
                offset += (kword_t)(1 + (n + 5) / 6);
        }
        if (n != U_TEXT_EOF) {
                (void)u_puts(2, "DSH: HISTFILE DAMAGED; VALID PREFIX LOADED");
                (void)u_crlf(2);
        }
        n = -1;
        if (index < count) {
                offset = offsets[(count - index - 1U) &
                    (DSH_HISTORY_MAX - 1U)];
                if (dsys_seek(fd, offset, SYS_SEEK_SET) == offset) {
                        (void)u_text_open_fd(&reader, fd);
                        n = u_text_gets6(&reader, rec,
                            DSH_LINE_MAX_WORDS + 1U);
                }
        }
        u_text_close(&reader);
        if (n <= 0)
                return 0;
        line->len = (unsigned int)n;
        for (i = 0U; i < DSH_LINE_MAX_WORDS; ++i)
                line->words[i] = rec[i + 1U];
        return 1;
}

static void
dsh_history_add(void)
{
        kword_t path[U_PATH_WORDS];
        kword_t rec[DSH_LINE_MAX_WORDS + 1U];
        unsigned int i;
        unsigned int count;
        int fd;
        int write_rc;
        int close_rc;

        if (dsh_input_line.len == 0U)
                return;
        dsh_history_remember(&dsh_input_line);
        if (!dsh_history_persistent ||
            dsh_s6_pack(&dsh_history_path, path, U_PATH_WORDS) != 0)
                return;
        fd = dsys_open(path, SYS_O_WRONLY | SYS_O_CREAT | SYS_O_APPEND);
        if (fd < 0) {
                dsh_history_disk_dirty = dsh_history != 0;
                return;
        }
        count = 1U + (dsh_input_line.len + 5U) / 6U;
        rec[0] = DSH_HISTORY_S6REC_TEXT | (kword_t)dsh_input_line.len;
        for (i = 1U; i < count; ++i)
                rec[i] = dsh_input_line.words[i - 1U];
        /* A single WRITE_WORDS need not transfer the entire S6REC record.
         * Retry the remaining words while the append descriptor is open.
         * If writing or closing fails, do not silently claim persistence:
         * startup will reject an incomplete trailing S6REC record. */
        write_rc = u_write_words_all(fd, rec, count);
        close_rc = dsys_close(fd);
        if (write_rc != 0 || close_rc != 0) {
                dsh_history_disk_dirty = dsh_history != 0;
                (void)u_puts(2, "DSH: HISTFILE WRITE FAILED");
                (void)u_crlf(2);
        }
}
#endif

static int
dsh_complete_tab(struct dsh_state *st, unsigned int *cursorp, int list_ambiguous)
{
        struct dsh_s6 word;
        struct dsh_s6 match;
        unsigned int cursor;
        unsigned int start;
        unsigned int i;
        int ch;
        int mode;

        cursor = *cursorp;
        if (cursor != dsh_input_line.len)
                return 0;
        start = cursor;
        while (start != 0U) {
                ch = dsh_line_get(&dsh_input_line, start - 1U);
                if (ch == ' ' || ch == '\t' || ch == ';' || ch == '!' ||
                    ch == '&' || ch == '(' || ch == ')' || ch == '<' ||
                    ch == '>')
                        break;
                --start;
        }
        if (cursor == start || cursor - start > DSH_S6_MAX_CHARS)
                return 0;
        dsh_s6_clear(&word);
        for (i = start; i < cursor; ++i)
                if (dsh_s6_append(&word,
                    dsh_line_get(&dsh_input_line, i)) != 0)
                        return 0;
        /* Keep resident completion policy deliberately small.  The first
         * word uses the generated command index; later words use filesystem
         * completion.  Rich syntax-aware completion belongs in the helper
         * only if measurements later justify passing parser context. */
        mode = start == 0U ? 'C' : 'P';
        if (!dsh_complete_external(st, mode, &word, &match))
                return 0;
        if (match.len == word.len) {
                if (!list_ambiguous)
                        return 2;
                if (u_crlf(1) != 0 ||
                    !dsh_complete_external(st, mode == 'C' ? 'A' : 'L',
                    &word, 0))
                        return 0;
                dsh_put_prompt(st, 0U);
                for (i = 0U; i < dsh_input_line.len; ++i)
                        (void)u_putc(1, dsh_line_get(&dsh_input_line, i));
                *cursorp = dsh_input_line.len;
                return 1;
        }
        if (match.len < word.len)
                return 0;
        for (i = word.len; i < match.len; ++i) {
                ch = dsh_s6_get(&match, i);
                if (dsh_input_edit(cursor, ch - 040) != 0)
                        break;
                (void)u_putc(1, ch);
                ++cursor;
        }
        *cursorp = cursor;
        return i > word.len;
}

static int
dsh_getline_tty(struct dsh_state *st)
{
        struct edcore_line line;
#if DSH_ENABLE_HISTORY
        int history_pos;
#endif
        int tab_pending;
        int ch;

        dsh_line_clear(&dsh_input_line);
        line.cursor = 0U;
        line.command = 0;
        line.fd = 1;
#if DSH_ENABLE_HISTORY
        history_pos = -1;
#endif
        tab_pending = 0;
        for (;;) {
                ch = dsys_readchar(0);
                if (ch == -2)
                        continue;
                if (ch < 0)
                        return -1;
                if (ch != '\t')
                        tab_pending = 0;
                if (ch == '\r' || ch == '\n') {
                        (void)u_crlf(1);
#if DSH_ENABLE_HISTORY
                        dsh_history_add();
#endif
                        return 0;
                }
                if (ch == 003) {
                        /* Interactive DSH owns a RAW/no-echo TTY while it is
                         * editing, so the kernel deliberately does not turn
                         * Ctrl-C into a process event here.  Cancel the whole
                         * logical shell input locally.  Foreground children
                        * run in signal-enabled cooked mode and therefore keep
                        * the normal kernel Ctrl-C process-group semantics. */
                        dsh_line_clear(&dsh_input_line);
                        (void)u_puts(1, "^C");
                        (void)u_crlf(1);
                        return 1;
                }
#if DSH_ENABLE_HISTORY
                if (ch == 020) {        /* Ctrl-P: older history */
                        struct dsh_line recalled;

                        if (dsh_history_get((unsigned int)(history_pos + 1),
                            &recalled)) {
                                ++history_pos;
                                dsh_echo_replace_line(&recalled, &line.cursor);
                                line.command = 0;
                        }
                        continue;
                }
#endif
                if (ch == 004) {        /* Ctrl-D: EOF on an empty line */
                        if (dsh_input_line.len == 0U)
                                return -1;
                        (void)u_putc(1, 007);
                        continue;
                }
                if (ch == '\t') {
                        int cr;

                        cr = line.command ? 0 :
                            dsh_complete_tab(st, &line.cursor, tab_pending);
                        if (cr == 2) {
                                tab_pending = 1;
                                continue;
                        }
                        tab_pending = 0;
                        if (!cr)
                                (void)u_putc(1, 007);
                        continue;
                }
                if (edcore_s6_key(&line, dsh_input_line.words,
                    &dsh_input_line.len, DSH_LINE_MAX_CHARS, ch) != 0)
                        (void)u_putc(1, 007);
        }
}

static int
dsh_getline_text(struct u_text_reader *reader)
{
        kword_t record[DSH_LINE_MAX_WORDS + 1U];
        unsigned int len;
        unsigned int words;
        unsigned int i;
        int rc;

        rc = u_text_gets6(reader, record, DSH_LINE_MAX_WORDS + 1U);
        if (rc < 0)
                return -1;
        len = (unsigned int)record[0];
        if (len > DSH_LINE_MAX_CHARS)
                return -1;
        dsh_line_clear(&dsh_input_line);
        dsh_input_line.len = len;
        words = (len + DSH_S6_CHARS_PER_WORD - 1U) /
            DSH_S6_CHARS_PER_WORD;
        for (i = 0U; i < words; ++i)
                dsh_input_line.words[i] = record[i + 1U];
        return 0;
}

static int
dsh_s6_literal(struct dsh_s6 *dst, const char *text)
{
        unsigned int i;

        /* All callers pass fixed uppercase SIXBIT-compatible literals.
         * Interactive/user-provided text uses the normal conversion path.
         * Avoid an unnecessary case test in this private helper.
         */
        dsh_s6_clear(dst);
        for (i = 0U; text[i] != 0; ++i) {
                if (dsh_s6_append(dst, (unsigned char)text[i]) != 0)
                        return -1;
        }
        return 0;
}

static int
dsh_line_from_counted(struct dsh_line *line, const kword_t *record)
{
        unsigned int chars;
        unsigned int words;
        unsigned int i;

        if (line == 0 || record == 0)
                return -1;
        chars = (unsigned int)(record[0] & 0777777UL);
        if (chars > DSH_LINE_MAX_CHARS)
                return -1;
        dsh_line_clear(line);
        line->len = chars;
        words = (chars + DSH_S6_CHARS_PER_WORD - 1U) /
            DSH_S6_CHARS_PER_WORD;
        for (i = 0U; i < words; ++i)
                line->words[i] = record[i + 1U];
        return 0;
}

static int
dsh_set_counted_args(struct dsh_state *st, kword_t **argv,
    unsigned int first, unsigned int count)
{
        unsigned int i;

        if (count > DSH_MAX_ARGS)
                return -1;
        st->argc = count;
        for (i = 0U; i < DSH_MAX_ARGS; ++i)
                dsh_s6_clear(&st->args[i]);
        for (i = 0U; i < count; ++i)
                if (dsh_s6_from_counted(&st->args[i],
                    argv[first + i]) != 0)
                        return -1;
        return 0;
}

static void
dsh_put_prompt(struct dsh_state *st, unsigned int more)
{
        struct dsh_s6 name;
        const struct dsh_s6 *value;

        if (dsh_s6_literal(&name, more ? "PS2" : "PS1") == 0) {
                value = dsh_var_get(st, &name);
                if (value != 0 && value->len != 0U) {
                        (void)dsh_s6_put(1, value);
                        return;
                }
        }
        (void)u_puts(1, more ? "> " : "# ");
}

static int
dsh_login_profile(struct dsh_state *st, const struct dsh_s6 *path)
{
        struct vfs_stat sb;
        kword_t packed[U_PATH_WORDS];
        int rc;

        if (dsh_s6_pack(path, packed, U_PATH_WORDS) != 0)
                return DSH_ERROR;
        if (dsys_stat(packed, &sb) != 0)
                return 0;               /* missing profiles are optional */
        rc = dsh_execute_file(st, path);
        if (rc == 0)
                return 0;
        (void)u_puts(2, "DSH: PROFILE: ");
        (void)dsh_s6_put(2, path);
        (void)u_crlf(2);
        return rc;
}

static void
dsh_login_profiles(struct dsh_state *st)
{
        struct dsh_s6 path;
        struct dsh_s6 home_name;
        const struct dsh_s6 *home;
        const char *suffix;
        unsigned int i;
        int profile_status;
        int rc;

        profile_status = 0;
        if (dsh_s6_literal(&path, "/CONFIG/DSH.PROFILE") == 0)
                profile_status = dsh_login_profile(st, &path);
        if (dsh_s6_literal(&home_name, "HOME") != 0)
                goto done;
        home = dsh_var_get(st, &home_name);
        if (home == 0 || home->len == 0U)
                goto done;
        if (dsh_s6_copy(&path, home) != 0)
                goto done;
        suffix = "/.DSH.PROFILE";
        for (i = 0U; suffix[i] != 0; ++i)
                if (dsh_s6_append(&path, suffix[i]) != 0)
                        goto done;
        rc = dsh_login_profile(st, &path);
        if (rc != 0 && profile_status == 0)
                profile_status = rc;
done:
        if (profile_status != 0)
                st->status = (unsigned int)profile_status;
}

static int
dsh_run_loop(struct dsh_state *st, int interactive, struct dsh_script *script)
{
        struct u_text_reader reader;
        unsigned int need_more;
        int rc;
        int status;

        reader.fd = -1;
        if (!interactive && u_text_open_fd(&reader, 0) != 0)
                return DSH_ERROR;
        dsh_script_init(script);
        need_more = 0U;
        while (!st->exit_requested) {
                if (interactive)
                        dsh_put_prompt(st, need_more);
                rc = interactive ? dsh_getline_tty(st) :
                    dsh_getline_text(&reader);
                if (rc < 0)
                        break;
                if (rc > 0) {
                        st->status = 1U;
                        dsh_script_init(script);
                        need_more = 0U;
                        continue;
                }
                rc = dsh_script_feed(st, script, &dsh_input_line,
                    &status, &need_more);
                if (rc != DSH_OK) {
                        (void)u_puts(2, "DSH: SYNTAX");
                        (void)u_crlf(2);
                        st->status = DSH_ERROR;
                        dsh_script_init(script);
                        need_more = 0U;
                        continue;
                }
                st->status = (unsigned int)status;
        }
        if (!st->exit_requested && script->ntokens != 0U) {
                rc = dsh_script_finish(st, script, &status);
                st->status = rc == DSH_OK ? (unsigned int)status :
                    DSH_ERROR;
        }
        if (!interactive)
                u_text_close(&reader);
        return st->exit_requested ? (int)st->exit_status : (int)st->status;
}

int
main(int argc, kword_t **argv, kword_t **envp)
{
        struct dsh_script script_workspace;
        struct dsh_s6 mode;
        int interactive;
        int login;
        int rc;

        dsh_script_workspace_set(&script_workspace);
        dsh_state_init(&dsh_main_state, argc, argv, envp);
        interactive = dsys_isatty(0) >= 0;
        login = 0;

        if (argc > 1) {
                if (dsh_s6_from_counted(&mode, argv[1]) != 0)
                        return DSH_ERROR;
                if (dsh_s6_eq_text(&mode, "-L")) {
                        if (argc != 2)
                                return DSH_ERROR;
                        login = 1;
                } else if (dsh_s6_eq_text(&mode, "-C") ||
                    dsh_s6_eq_text(&mode, "-S")) {
                        int capture;

                        /* -S is the internal S6REC-producing substitution
                         * worker. Never interpret a pipe as a char stream. */
                        capture = dsh_s6_eq_text(&mode, "-S");
                        if (argc < 3 ||
                            dsh_line_from_counted(&dsh_input_line,
                            argv[2]) != 0 ||
                            dsh_set_counted_args(&dsh_main_state, argv, 3U,
                            (unsigned int)(argc - 3)) != 0)
                                return DSH_ERROR;
                        if (capture && u_text_sink_attach(1) != 0)
                                return DSH_ERROR;
                        rc = dsh_execute_line(&dsh_main_state,
                            &dsh_input_line, &script_workspace);
                        if (capture && u_text_sink_detach() != 0)
                                return DSH_ERROR;
                        return dsh_main_state.exit_requested ?
                            (int)dsh_main_state.exit_status : rc;
                } else {
                        if (dsh_s6_copy(&dsh_main_state.arg0, &mode) != 0 ||
                            dsh_set_counted_args(&dsh_main_state, argv, 2U,
                            (unsigned int)(argc - 2)) != 0)
                                return DSH_ERROR;
                        rc = dsh_execute_file(&dsh_main_state, &mode);
                        return dsh_main_state.exit_requested ?
                            (int)dsh_main_state.exit_status : rc;
                }
        }

        dsh_main_state.interactive = interactive ? 1U : 0U;
        if (interactive &&
            dsys_procctl(SYS_PROCCTL_TTY_SETMODE, SYS_TTY_MODE_RAW) !=
            (int)SYS_TTY_MODE_RAW)
                return 1;
        if (login)
                dsh_login_profiles(&dsh_main_state);
        if (interactive) {
#if DSH_ENABLE_HISTORY
                dsh_history_path_init(&dsh_main_state);
#endif
        }
        if (interactive) {
                (void)u_puts(1, "DSH V1");
                (void)u_crlf(1);
        }
        rc = dsh_run_loop(&dsh_main_state, interactive, &script_workspace);
        if (interactive)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE,
                    SYS_TTY_MODE_COOKED);
        return rc;
}
