#ifndef DSH_OVERLAY_V8_H
#define DSH_OVERLAY_V8_H

#include "dsh_init.h"
#include "dsh_lex.h"
#include "dsh_parse.h"

/* Call records contain only resident or caller-owned storage. Neither
 * overlay may invoke the executor or leave a pointer into its own code. */
#define DSH_OVERLAY_CLASSIFY 1
#define DSH_OVERLAY_APPLY    2
struct dsh_overlay_start {
        int operation;
        struct dsh_state *state;
        struct dsh_line *line;
        struct dsh_start_plan *plan;
        int argc;
        kword_t **argv;
        kword_t **envp;
};

struct dsh_overlay_parse {
        int operation;
        union {
                struct {
                        const struct dsh_line *line;
                        dsh_record *tokens;
                        unsigned int capacity;
                        unsigned int *used;
                        int *errpos;
                        kword_t *payload;
                        unsigned int *words;
                } lex;
                struct {
                        const dsh_record *tokens;
                        unsigned int count;
                        struct dsh_node *nodes;
                        unsigned int capacity;
                        dsh_record *args;
                        unsigned int *root;
                        unsigned int *used;
                        unsigned int *arg_used;
                } parse;
        } request;
};

#define DSH_OVERLAY_LEX   1
#define DSH_OVERLAY_PARSE 2

#endif
