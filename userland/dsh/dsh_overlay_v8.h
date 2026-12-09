#ifndef DSH_OVERLAY_V8_H
#define DSH_OVERLAY_V8_H

#include "dsh_init.h"
#include "dsh_lex.h"
#include "dsh_postfix_v197.h"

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
                        unsigned int capacity;
                        unsigned int *used;
                        int *errpos;
                        kword_t *payload;
                        unsigned int *words;
                } lex;
                struct {
                        const kword_t *tokens;
                        unsigned int count;
                        kword_t *body;
                        unsigned int capacity, max_nodes;
                        kword_t *scratch;
                        unsigned int *words;
                        unsigned int *root;
                        unsigned int *used;
                        unsigned int *arg_used;
                } parse;
        } request;
};

#define DSH_OVERLAY_LEX   4 /* V198 flat lexer ABI */
#define DSH_OVERLAY_PARSE 3 /* V197 postfix ABI */

#endif
