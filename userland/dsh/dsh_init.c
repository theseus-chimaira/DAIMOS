/* Startup-only DSH link unit. No call into the parser or executor. */
#include "dsh_init.h"

static int
dsh_split_env(const kword_t *record, struct dsh_s6 *name,
    struct dsh_s6 *value)
{
        unsigned int len;
        unsigned int i;
        int ch;
        int seen;

        len = (unsigned int)(record[0] & 0777777UL);
        if (len > SYS_RUN_ARG_MAX_CHARS)
                return -1;
        dsh_s6_clear(name);
        dsh_s6_clear(value);
        seen = 0;
        for (i = 0U; i < len; ++i) {
                ch = (int)((record[1U + i / 6U] >>
                    (30U - (i % 6U) * 6U)) & 077UL) + 040;
                if (!seen && ch == '=') {
                        seen = 1;
                        continue;
                }
                if (dsh_s6_append(seen ? value : name, ch) != 0)
                        return -1;
        }
        return seen ? 0 : -1;
}

void
dsh_state_init(struct dsh_state *st, int argc, kword_t **argv,
    kword_t **envp)
{
        struct dsh_s6 name;
        struct dsh_s6 value;
        unsigned int i;

        for (i = 0U; i < DSH_MAX_VARS; ++i)
                st->vars[i].meta = 0U;
        for (i = 0U; i < DSH_MAX_ALIASES; ++i)
                st->aliases[i] = 0;
        for (i = 0U; i < DSH_MAX_JOBS; ++i)
                st->jobs[i] = 0;
        dsh_s6_clear(&st->identity);
        st->arg0 = &st->identity;
        st->args = 0;
        st->counted_args = 0;
        st->argc = 0U;
        st->status = 0U;
        st->shell_pgrp = 0U;
        st->tty_attached = 0U;
        st->interactive = 0U;
        st->exit_requested = 0U;
        st->exit_status = 0U;
        st->return_requested = 0U;
        st->return_status = 0U;
        st->call_depth = 0U;
        st->job_serial = 0U;
        if (argc > 0 && argv != 0)
                (void)dsh_s6_from_counted(&st->identity, argv[0]);
        {
                int pgrp;
                int tty;

                pgrp = dsys_procctl(SYS_PROCCTL_GETPGRP, 0U);
                if (pgrp > 0)
                        st->shell_pgrp = (unsigned int)pgrp;
                tty = dsys_procctl(SYS_PROCCTL_GETTTY, 0U);
                if (tty >= 0 && SYS_TTY_IS_ATTACHED((unsigned int)tty))
                        st->tty_attached = 1U;
        }
        if (envp != 0) {
                for (i = 0U; envp[i] != 0 && i < DSH_MAX_VARS; ++i)
                        if (dsh_split_env(envp[i], &name, &value) == 0)
                                (void)dsh_var_set(st, &name, &value, 1);
        }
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
        /* EXEC places the counted records below the initial user SP.
         * Their logical addresses survive BRK and remain valid until exit. */
        for (i = 0U; i < count; ++i)
                if (argv[first + i] == 0 ||
                    (argv[first + i][0] & 0777777UL) > DSH_S6_MAX_CHARS)
                        return -1;
        st->argc = count;
        st->counted_args = count != 0U ? argv + first : 0;
        st->args = 0;
        return 0;
}

int
dsh_start_prepare(struct dsh_state *st, struct dsh_line *line,
    struct dsh_start_plan *plan, int argc, kword_t **argv, kword_t **envp)
{
        dsh_state_init(st, argc, argv, envp);
        plan->mode = DSH_START_LOOP;
        plan->interactive = dsys_isatty(0) >= 0;
        plan->login = 0;
        if (argc > 1) {
                if (dsh_s6_from_counted(&plan->path, argv[1]) != 0)
                        return DSH_ERROR;
                if (dsh_s6_eq_text(&plan->path, "-L")) {
                        if (argc != 2)
                                return DSH_ERROR;
                        plan->login = 1;
                } else if (dsh_s6_eq_text(&plan->path, "-C") ||
                    dsh_s6_eq_text(&plan->path, "-S")) {
                        plan->mode = dsh_s6_eq_text(&plan->path, "-S") ?
                            DSH_START_CAPTURE : DSH_START_COMMAND;
                        if (argc < 3 || dsh_line_from_counted(line, argv[2]) != 0 ||
                            dsh_set_counted_args(st, argv, 3U,
                            (unsigned int)(argc - 3)) != 0)
                                return DSH_ERROR;
                        return 0;
                } else {
                        plan->mode = DSH_START_FILE;
                        if (dsh_s6_copy(&st->identity, &plan->path) != 0 ||
                            dsh_set_counted_args(st, argv, 2U,
                            (unsigned int)(argc - 2)) != 0)
                                return DSH_ERROR;
                        return 0;
                }
        }
        st->interactive = plan->interactive ? 1U : 0U;
        if (plan->interactive &&
            dsys_procctl(SYS_PROCCTL_TTY_SETMODE, SYS_TTY_MODE_RAW) !=
            (int)SYS_TTY_MODE_RAW)
                return 1;
        return 0;
}
