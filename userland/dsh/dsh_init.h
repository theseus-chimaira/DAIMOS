#ifndef DSH_INIT_H
#define DSH_INIT_H

#include "dsh.h"

#define DSH_START_LOOP    0
#define DSH_START_COMMAND 1
#define DSH_START_CAPTURE 2
#define DSH_START_FILE    3

/* One-shot initializer result, with no pointers into startup code/data. */
struct dsh_start_plan {
        int mode;
        int interactive;
        int login;
        struct dsh_s6 path;
};

/* Classify before any heap allocation, then apply exactly once. */
int dsh_start_classify(struct dsh_line *line, struct dsh_start_plan *plan,
    int argc, kword_t **argv);
void dsh_start_apply(struct dsh_state *st, const struct dsh_start_plan *plan,
    int argc, kword_t **argv, kword_t **envp);

int dsh_start_prepare(struct dsh_state *st, struct dsh_line *line,
    struct dsh_start_plan *plan, int argc, kword_t **argv, kword_t **envp);

#endif
