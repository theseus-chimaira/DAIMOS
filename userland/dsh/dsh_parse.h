#ifndef DAIMON_DSH_PARSE_H
#define DAIMON_DSH_PARSE_H

#include "dsh.h"

#define DSH_PARSE_MAX_NODES     16U
#define DSH_PARSE_MAX_WORDS     DSH_MAX_ARGS

#define DSH_N_EMPTY              0
#define DSH_N_SIMPLE             1
#define DSH_N_LIST               2
#define DSH_N_AND                3
#define DSH_N_OR                 4
#define DSH_N_PIPE               5
#define DSH_N_NOT                6
#define DSH_N_IF                 7
#define DSH_N_FOR                8
#define DSH_N_WHILE              9
#define DSH_N_UNTIL             10
#define DSH_N_BG                11
#define DSH_N_SUBST             12
#define DSH_N_DEF               13
#define DSH_N_CASE              14
#define DSH_N_CASE_ARM          15
#define DSH_N_GROUP             16

#define DSH_PATH_IN              0U
#define DSH_PATH_OUT             1U

#define DSH_REDIR_IN          0001U
#define DSH_REDIR_OUT         0002U
#define DSH_REDIR_APPEND      0004U
#define DSH_SUBST_ARG         0010U
/* Argument index belongs in flags, never in extra (an AST child link). */
#define DSH_SUBST_SHIFT       8U
#define DSH_SUBST_INDEX(f)    (((f) >> DSH_SUBST_SHIFT) & 037U)

#define DSH_NONE              0177777U

#define DSH_PE_NONE             0U
#define DSH_PE_COMMAND          1U
#define DSH_PE_WORD             2U
#define DSH_PE_THEN             3U
#define DSH_PE_ELSE             4U
#define DSH_PE_FI               5U
#define DSH_PE_IN               6U
#define DSH_PE_DO               7U
#define DSH_PE_DONE             8U
#define DSH_PE_END              9U
#define DSH_PE_RPAREN          10U
#define DSH_PE_ESAC            11U

struct dsh_parse_diag {
        int code;
        unsigned int token;
        unsigned int expect;
};

/* Lexer tokens and AST argument records share one representation.
 * Parsing may compact the consumed prefix of the token array in place.
 * No output record may overwrite an unread token. */
#define DSH_CHILD_LEFT           0U
#define DSH_CHILD_RIGHT          1U
#define DSH_CHILD_EXTRA          2U
#define DSH_NODE_FLAGS           2U

struct dsh_node {
        int type;
        /* A contiguous operand array permits one clone traversal.
         * The third word is IF's extra child or SIMPLE's flags. */
        unsigned int child[3];
        unsigned int argc;
        dsh_record redir[3];
        dsh_record *args;
};
#if defined(__PDP10__) || defined(__COMPILER_KCC__)
typedef char dsh_node_native_stride[
    sizeof(struct dsh_node) == 9U * sizeof(kword_t) ? 1 : -1];
#endif

void    dsh_node_clear(struct dsh_node *n, int type);
/* Tokens point into one contiguous mutable packed payload. The index
 * is compacted into its consumed prefix. Redirects borrow payload directly.
 * On success arg_used reports the live argv index count. */
void    dsh_parse_diag_clear(struct dsh_parse_diag *diag);
int     dsh_parse_tokens_diag(const dsh_record *tokens,
            unsigned int ntokens, struct dsh_node *nodes,
            unsigned int max_nodes, dsh_record *args,
            unsigned int *root,
            unsigned int *used, unsigned int *arg_used,
            struct dsh_parse_diag *diag);
int     dsh_parse_tokens(const dsh_record *tokens,
            unsigned int ntokens, struct dsh_node *nodes,
            unsigned int max_nodes, dsh_record *args,
            unsigned int *root,
            unsigned int *used, unsigned int *arg_used);

#endif /* DAIMON_DSH_PARSE_H */
