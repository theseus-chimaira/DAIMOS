#ifndef DSH_INIT_H
#define DSH_INIT_H

#include "dsh.h"

#define DSH_START_LOOP    0
#define DSH_START_COMMAND 1
#define DSH_START_CAPTURE 2
#define DSH_START_FILE    3
#define DSH_START_IR62    4
#define DSH_START_PIPE140 5
int dsh_ir_worker_v62(struct dsh_state *st);
int dsh_pipeline_worker_v140(struct dsh_state *st,int argc,kword_t **argv);

/* One-shot initializer result, with no pointers into startup code/data. */
struct dsh_start_plan {
        int mode;
        int interactive;
        int login;
};

/* Classify before any heap allocation, then apply exactly once. */
#if !(DSH_MINIMAL_PROFILE && defined(__GNUC__) && !defined(DSH_OVERLAY_INIT_ONLY))
int dsh_start_classify(struct dsh_line *line, struct dsh_start_plan *plan,
    int argc, kword_t **argv);
void dsh_start_apply(struct dsh_state *st, const struct dsh_start_plan *plan,
    int argc, kword_t **argv, kword_t **envp);

#endif
int dsh_start_prepare(struct dsh_state *st, struct dsh_line *line,
    struct dsh_start_plan *plan, int argc, kword_t **argv, kword_t **envp);

#endif
