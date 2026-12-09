#ifndef DSH_POSTFIX_V197_H
#define DSH_POSTFIX_V197_H
#include "dsh_parse.h"
#include "dsh_lex.h"

/* One immutable, pointer-free representation for parsed source, stored
 * functions and worker transport. Own operands, child bodies, root
 * header. Low to high: type 5, span 10, count 5, argc 5, flags 9.
 * The last word is the root; span includes the root itself. */
#define PF62_MAX_WORDS (DSH_SCRIPT_MAX_TOKENS*16U+DSH_PARSE_MAX_NODES)
#define PF62_TYPE(h) ((unsigned int)((h)&037UL))
#define PF62_SPAN(h) ((unsigned int)(((h)>>5U)&01777UL))
#define PF62_COUNT(h) ((unsigned int)(((h)>>15U)&037UL))
#define PF62_ARGC(h) ((unsigned int)(((h)>>20U)&037UL))
#define PF62_FLAGS(h) ((unsigned int)(((h)>>25U)&0777UL))
#define PF62_START(p) ((p)+1U-PF62_SPAN(*(p)))
#define PF62_SIMPLE_FLAGS(h) ((PF62_FLAGS(h)&017U)|((PF62_FLAGS(h)&0760U)<<4U))

/* Delayed redirects occupy bounded caller scratch. */
#define PF63_RECORD_WORDS (1U+DSH_S6_MAX_WORDS+4U)
#define PF63_SCRATCH_WORDS (DSH_REDIR_MAX*PF63_RECORD_WORDS)
int dsh_parse_postfix_v197(const kword_t *tokens, unsigned int ntokens,
    kword_t *body, unsigned int capacity, unsigned int max_nodes,
    unsigned int *root, unsigned int *used, unsigned int *arg_used,
    unsigned int *words, struct dsh_parse_diag *diag, kword_t *scratch);
#endif
