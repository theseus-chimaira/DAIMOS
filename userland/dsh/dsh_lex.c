/*
 * Streaming SIXBIT lexer for shell words, quotes, escapes, operators and
 * packed token records.
 */

#include "dsh_lex.h"

/* One classification for word boundaries and operator emission.
 * The record type of >> and $( is selected only at the token boundary. */
static int
dsh_operator(int ch)
{
        return dsh_charclass(ch)&15;
}

/*
 * Collect one shell word, applying quote and escape rules and recording
 * masks before packing the token.
 */
static int
dsh_add_word(const struct dsh_line *line, unsigned int *posp, kword_t *payload)
{
        struct dsh_token scratch;
        struct dsh_token *t;
        unsigned int pos;
        int quote;
        int rc;
        int ch;

        t = &scratch;
        dsh_token_clear(t);
        t->type = DSH_T_WORD;
        pos = *posp;

        while ((ch = dsh_line_get(line, pos)) != 0) {
                if (ch == '\'' || ch == '"') {
                        quote = ch;
                        t->type |= DSH_T_QUOTED;
                        pos++;
                        while ((ch = dsh_line_get(line, pos)) != 0 &&
                            ch != quote) {
                                if (quote == '"' && ch == '\\') {
                                        int next;

                                        ++pos;
                                        next = dsh_line_get(line, pos);
                                        if (next == '"' || next == '\\' || next == '$') {
                                                ch = next;
                                                ++pos;
                                        }
                                        dsh_mask_set(&t->literal_mask,t->text.len);
                                } else {
                                        pos++;
                                        if (quote == '\'')
                                                dsh_mask_set(&t->literal_mask, t->text.len);
                                }
                                dsh_mask_set(&t->quote_mask,t->text.len);
                                rc = dsh_s6_append(&t->text, ch);
                                if (rc != DSH_OK)
                                        return rc;
                        }
                        if (ch != quote)
                                return DSH_E_CHAR;
                        pos++;
                        continue;
                }
                if (ch == '\\') {
                        t->type |= DSH_T_QUOTED;
                        pos++;
                        ch = dsh_line_get(line, pos);
                        if (ch == 0)
                                return DSH_E_CHAR;
                        pos++;
                        dsh_mask_set(&t->literal_mask, t->text.len);
                        dsh_mask_set(&t->quote_mask, t->text.len);
                } else {
                        if (ch == ' ' || dsh_operator(ch)) break;
                        /* [! introduces a negated wildcard class. Its !
                         * is not a pipeline operator; a quoted [ remains
                         * literal and follows the ordinary quote rules. */
                        if (ch == '[' && dsh_line_get(line,pos+1U)=='!') {
                                rc=dsh_s6_append(&t->text,ch);
                                if (rc!=DSH_OK) return rc;
                                ch='!';
                                ++pos;
                        }
                        pos++;
                }
                rc = dsh_s6_append(&t->text, ch);
                if (rc != DSH_OK)
                        return rc;
        }

        if (t->text.len == 0U && !DSH_TOKEN_QUOTED(t))
                return DSH_E_CHAR;
        if (DSH_TOKEN_QUOTED(t) && t->text.len != 0U &&
            (t->quote_mask.bits[0] | t->quote_mask.bits[1]) == 0UL)
                t->quote_mask.bits[0] = DSH_MASK_EMPTY_QUOTE;
        *posp = pos;
        return (int)dsh_record_pack(t,payload);
}

/* Return type,,next-character for an operator, zero for an ordinary
 * word, or a negative lexical error. The caller has skipped whitespace.
 * The semantic editor shares this exact token-boundary recognition. */
#if !DSH_ENABLE_COMPLETION
/* A single caller in the non-completion profile needs no resident
 * out-of-line scanner. GCC -Os otherwise declines to inline it. */
static inline
#ifdef __GNUC__
__attribute__((always_inline))
#endif
#endif
int
dsh_lex_operator(const struct dsh_line *line,unsigned int pos,int ch)
{
        int type;
        type=dsh_operator(ch);
        if(ch=='1'||ch=='2'){
                if(dsh_line_get(line,pos+1U)=='>'){
                        if(dsh_line_get(line,pos+2U)=='&' &&
                            dsh_line_get(line,pos+3U)==(ch=='1'?'2':'1')){
                                type=ch=='1'?DSH_T_OUT_DUP:DSH_T_ERR_DUP;
                                pos+=3U;
                        } else if(ch=='2'){
                                type=DSH_T_ERR_OUT;
                                ++pos;
                                if(dsh_line_get(line,pos+1U)=='>'){
                                        type=DSH_T_ERR_APPEND;
                                        ++pos;
                                }
                        }
                }
        } else if(ch=='$'){
                if(dsh_line_get(line,pos+1U)=='('){
                        type=DSH_T_DOLLAR_LPAREN;
                        ++pos;
                }
        } else if(type==DSH_T_REDIR_IN||type==DSH_T_REDIR_OUT){
                if(dsh_line_get(line,pos+1U)==ch){
                        if(type==DSH_T_REDIR_IN){
                                if(DSH_MINIMAL_PROFILE)return DSH_E_SYNTAX;
                                type=DSH_T_HERE;
                        } else type=DSH_T_APPEND;
                        ++pos;
                }
        }
        return type ? (int)(((unsigned int)type << DSH_RECORD_TYPE_SHIFT) |
            (pos+1U)) : 0;
}

/* Return the exact record extent, zero at physical line end, or error.
 * Only one caller-owned packed token is live. */
int
dsh_lex_next(const struct dsh_line *line,unsigned int *position,
    kword_t *payload)
{
        unsigned int pos=*position;
        int ch,type;
        while ((ch=dsh_line_get(line,pos))==' ') ++pos;
        if(!ch || ch=='#') return 0;
        type=dsh_lex_operator(line,pos,ch);
        if(type<0) return type;
        if(type) {
                payload[0]=(kword_t)type&~0777777UL;
                *position=(unsigned int)type&0777777U;
                return 1;
        }
        *position=pos;
        return dsh_add_word(line,position,payload);
}
