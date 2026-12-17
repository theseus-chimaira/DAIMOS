/* Startup-only DSH link unit. No call into the parser or executor. */
#include "dsh_init.h"

/* Plain counted SIXBIT literals; equality ignores unused tail bits. */
static const kword_t dsh_start_command[]={02UL,0154300000000UL};
static const kword_t dsh_start_ir_worker[]={07UL,0155162156626UL,0220000000000UL};
static const kword_t dsh_start_login[]={02UL,0155400000000UL};
static const kword_t dsh_start_pipeline[]={05UL,0156021242000UL};
static const kword_t dsh_start_script[]={02UL,0156300000000UL};

/* Split a bounded counted environment record into its name and value. */
static int
dsh_split_env(const kword_t *record,struct dsh_s6 *name,
    struct dsh_s6 *value)
{
        unsigned int len=(unsigned int)(record[0]&0777777UL);
        int eq;
        if(len>SYS_RUN_ARG_MAX_CHARS) return -1;
        eq=dsh_find_equal(record+1U,len);
        if(eq<0) return -1;
        return dsh_split_assignment(record+1U,len,(unsigned int)eq,
            name,value);
}

/*
 * Initialize fresh shell state, import bounded exported variables and
 * record process-group and terminal attachment information.
 */
void
dsh_state_init(struct dsh_state *st, int argc, kword_t **argv,
    kword_t **envp)
{
        struct dsh_s6 name;
        struct dsh_s6 value;
        unsigned int i;

        /* A fresh native state has no live allocations. Clear it directly
         * rather than materializing an aggregate on the user stack. */
        __builtin_memset(st, 0, sizeof(*st));
#ifdef DSH_PACKED_STATE
        if (argc > 0 && argv != 0 && argv[0] != 0 &&
            argv[0][0] <= DSH_S6_MAX_CHARS)
                st->identity = argv[0];
#else
        if (argc > 0 && argv != 0)
                (void)dsh_s6_from_counted(&st->identity, argv[0]);
#endif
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
                for (i = DSH_MAX_VARS; i && *envp; --i,++envp)
                        if (dsh_split_env(*envp, &name, &value) == 0)
                                (void)dsh_var_set(st, &name, &value, 1);
        }
}

/* Copy a bounded counted argument into canonical packed input-line storage. */
static int
dsh_line_from_counted(struct dsh_line *line, const kword_t *record)
{
        unsigned int chars;

        if (line == 0 || record == 0)
                return -1;
        chars = (unsigned int)(record[0] & 0777777UL);
        if (chars > DSH_LINE_MAX_CHARS)
                return -1;
        dsh_line_clear(line);
        line->len = chars;
        /* Existing slice copies aligned words and canonicalizes padding. */
        u_s6_slice(line->words,record+1U,0U,chars);
        return 0;
}

/* Validate without touching state or allocating heap. EXEC's counted
 * arguments remain valid across the one-time startup transition. */
static int
dsh_validate_counted_args(kword_t **argv, unsigned int first,
    unsigned int count)
{
        if (count > DSH_MAX_ARGS)
                return -1;
        argv+=first;
        while(count--) {
                const kword_t *arg=*argv++;
                if (arg == 0 || (arg[0] & 0777777UL) > DSH_S6_MAX_CHARS)
                        return -1;
        }
        return 0;
}

/* The overlay needs two externally callable phases. Monolithic minimal
 * startup executes both exactly once in the same resident function. */
#if DSH_MINIMAL_PROFILE && defined(__GNUC__) && !defined(DSH_OVERLAY_INIT_ONLY)
#define DSH_START_PHASE static inline __attribute__((always_inline))
#else
#define DSH_START_PHASE
#endif

/* The mode is known before importing any environment variables. This
 * provides a safe boundary for an optional fixed-address BRK window. */
DSH_START_PHASE int
dsh_start_classify(struct dsh_line *line, struct dsh_start_plan *plan,
    int argc, kword_t **argv)
{
        struct dsh_s6 path;
        int capture;
        plan->mode = DSH_START_LOOP;
        plan->interactive = 0;
        plan->login = 0;
        if (argc > 1) {
                if (argv == 0 || dsh_s6_from_counted(&path, argv[1]) != 0)
                        return DSH_ERROR;
                if (dsh_s6_equal_record(&path,dsh_start_pipeline)) {
                        if (argc<3 || argc>(int)SYS_RUN_ARG_MAX) return DSH_ERROR;
                        plan->mode=DSH_START_PIPE140;
                        return DSH_OK;
                } else if (dsh_s6_equal_record(&path,dsh_start_ir_worker)) {
                        if (argc != 2) return DSH_ERROR;
                        plan->mode=DSH_START_IR62;
                        return DSH_OK;
                } else if (dsh_s6_equal_record(&path,dsh_start_login)) {
                        if (argc != 2)
                                return DSH_ERROR;
                        plan->login = 1;
                } else if ((capture=dsh_s6_equal_record(&path,dsh_start_script)) ||
                    dsh_s6_equal_record(&path,dsh_start_command)) {
                        plan->mode = capture ? DSH_START_CAPTURE : DSH_START_COMMAND;
                        if (argc < 3 || dsh_line_from_counted(line, argv[2]) != 0 ||
                            dsh_validate_counted_args(argv, 3U,
                            (unsigned int)(argc - 3)) != 0)
                                return DSH_ERROR;
                        return DSH_OK;
                } else {
                        plan->mode = DSH_START_FILE;
                        return dsh_validate_counted_args(argv, 2U,
                            (unsigned int)(argc - 2)) == 0 ? DSH_OK : DSH_ERROR;
                }
        }
        plan->interactive = dsys_isatty(0) >= 0;
        return DSH_OK;
}

/* Requires a successfully classified plan and the same EXEC arguments.
 * No terminal mode change here: the resident continuation enters RAW
 * only after all mandatory overlay loads and close have succeeded. */
DSH_START_PHASE void
dsh_start_apply(struct dsh_state *st, const struct dsh_start_plan *plan,
    int argc, kword_t **argv, kword_t **envp)
{
        unsigned int first;

        dsh_state_init(st, argc, argv, envp);
        if (plan->mode == DSH_START_PIPE140 || plan->mode == DSH_START_IR62) return;
        if (plan->mode == DSH_START_LOOP) {
                st->interactive = plan->interactive ? 1U : 0U;
                return;
        }
        first = 3U;
        if (plan->mode == DSH_START_FILE) {
#ifdef DSH_PACKED_STATE
                /* The classifier already admitted this path. */
                st->identity = argv[1];
#else
                (void)dsh_s6_from_counted(&st->identity, argv[1]);
#endif
                first = 2U;
        }
        st->argc = (unsigned int)argc - first;
        st->counted_args = st->argc != 0U ? argv + first : 0;
}

#ifndef DSH_OVERLAY_INIT_ONLY
/*
 * Classify the startup request before applying its argument and environment
 * state.
 */
int
dsh_start_prepare(struct dsh_state *st, struct dsh_line *line,
    struct dsh_start_plan *plan, int argc, kword_t **argv, kword_t **envp)
{
        int rc;

        rc = dsh_start_classify(line, plan, argc, argv);
        if (rc == DSH_OK)
                dsh_start_apply(st, plan, argc, argv, envp);
        return rc;
}
#endif
