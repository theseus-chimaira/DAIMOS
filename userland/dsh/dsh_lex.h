#ifndef DAIMON_DSH_LEX_H
#define DAIMON_DSH_LEX_H

#include "dsh.h"

#define DSH_LEX_MAX_TOKENS     32U

#define DSH_T_EOF              0
#define DSH_T_WORD             1
#define DSH_T_SEMI             2
#define DSH_T_BG               3
#define DSH_T_PIPE             4
#define DSH_T_REDIR_IN         5
#define DSH_T_REDIR_OUT        6
#define DSH_T_APPEND           7
#define DSH_T_LPAREN           8
#define DSH_T_RPAREN           9
#define DSH_T_DOLLAR_LPAREN   10
#define DSH_T_ERR_OUT        11
#define DSH_T_ERR_APPEND     12
#define DSH_T_ERR_DUP        13
#define DSH_T_OUT_DUP        14
#define DSH_T_HERE           15
#define DSH_HERE_WORDS        8U /* native PIPE_BUFFER_WORDS */
#define DSH_REDIR_MAX         3U
#define DSH_REDIR_COUNT       3U
#define DSH_IS_REDIR(t) (((t)>=DSH_T_REDIR_IN && (t)<=DSH_T_APPEND) || \
                         ((t)>=DSH_T_ERR_OUT && (t)<=DSH_T_HERE))
#define DSH_IS_DUP(t) ((t)==DSH_T_ERR_DUP || (t)==DSH_T_OUT_DUP)
#define DSH_T_TYPE_MASK       017
#define DSH_T_QUOTED          020

#define DSH_TOKEN_TYPE(t)     ((t)->type & DSH_T_TYPE_MASK)
#define DSH_TOKEN_QUOTED(t)   (((t)->type & DSH_T_QUOTED) != 0)

/* Grammar IDs: opening and closing keywords occupy contiguous ranges.
 * These are internal ordinals, not the public token-type bits. */
#define DSH_K_IF        1U
#define DSH_K_FOR       2U
#define DSH_K_WHILE     3U
#define DSH_K_UNTIL     4U
#define DSH_K_DEF       5U
#define DSH_K_CASE      6U
#define DSH_K_BEGIN     7U
#define DSH_K_FI        8U
#define DSH_K_DONE      9U
#define DSH_K_ESAC     10U
#define DSH_K_END      11U
#define DSH_K_AND      12U
#define DSH_K_DO       13U
#define DSH_K_ELSE     14U
#define DSH_K_IN       15U
#define DSH_K_NOT      16U
#define DSH_K_OR       17U
#define DSH_K_THEN     18U
#define DSH_K_WHEN     19U
unsigned int dsh_tok_kw(const struct dsh_token *t);

void    dsh_token_clear(struct dsh_token *t);
#define DSH_RECORD_TYPE(t) ((int)(((t)[0] >> DSH_RECORD_TYPE_SHIFT) & DSH_T_TYPE_MASK))
#define DSH_RECORD_QUOTED(t) (((t)[0] & ((kword_t)DSH_T_QUOTED << DSH_RECORD_TYPE_SHIFT)) != 0UL)
#if DSH_ENABLE_COMPLETION
int dsh_lex_operator(const struct dsh_line *,unsigned int,int);
#endif
int dsh_lex_next(const struct dsh_line *,unsigned int *,kword_t *);
unsigned int dsh_record_kw(const kword_t *t);
/* NULL payload counts and validates, reporting exact payload words.
 * Fill mode emits consecutive relocatable records, no pointer index. */
int dsh_lex_flat(const struct dsh_line *line,
    unsigned int max_tokens, unsigned int *ntokens, int *errpos,
    kword_t *payload, unsigned int *words);
#ifndef DSH_FLAT_LEX_ONLY
/* Indexed test/oracle view, not part of the production lexer. */
/* NULL tokens counts and validates, reporting exact payload words.
 * Fill mode takes the exact-sized payload and token index. */
int dsh_lex_s6_line(const struct dsh_line *line, dsh_record *tokens,
    unsigned int max_tokens, unsigned int *ntokens, int *errpos,
    kword_t *payload, unsigned int *words);

#endif

#endif /* DAIMON_DSH_LEX_H */
