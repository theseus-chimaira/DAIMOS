#include "dsh_lex.h"

/* One classification for word boundaries and operator emission.
 * The record type of >> and $( is selected only at the token boundary. */
static int
dsh_operator(int ch)
{
        return dsh_charclass_v234(ch)&15;
}

static int
dsh_add_word(const struct dsh_line *line, unsigned int *posp, kword_t *payload)
{
        struct dsh_token scratch;
        struct dsh_token *t;
        unsigned int pos;
        unsigned int had_fragment;
        int quote;
        int rc;
        int ch;

        t = &scratch;
        dsh_token_clear(t);
        t->type = DSH_T_WORD;
        pos = *posp;
        had_fragment = 0U;

        while ((ch = dsh_line_get(line, pos)) != 0) {
                if (ch == '\'' || ch == '"') {
                        quote = ch;
                        t->type |= DSH_T_QUOTED;
                        had_fragment = 1U;
                        pos++;
                        while ((ch = dsh_line_get(line, pos)) != 0 &&
                            ch != quote) {
                                if (quote == '"' && ch == '\\') {
                                        int next;

                                        next = dsh_line_get(line, pos + 1U);
                                        if (next == '"' || next == '\\' ||
                                            next == '$') {
                                                ch = next;
                                                pos += 2U;
                                                dsh_mask_set(&t->literal_mask, t->text.len);
                                                dsh_mask_set(&t->quote_mask, t->text.len);
                                        } else {
                                                pos++;
                                                dsh_mask_set(&t->literal_mask, t->text.len);
                                                dsh_mask_set(&t->quote_mask, t->text.len);
                                                rc = dsh_s6_append(&t->text,
                                                    '\\');
                                                if (rc != DSH_OK)
                                                        return rc;
                                                continue;
                                        }
                                } else {
                                        pos++;
                                        dsh_mask_set(&t->quote_mask, t->text.len);
                                        if (quote == '\'')
                                                dsh_mask_set(&t->literal_mask, t->text.len);
                                }
                                rc = dsh_s6_append(&t->text, ch);
                                if (rc != DSH_OK)
                                        return rc;
                        }
                        if (dsh_line_get(line, pos) != quote)
                                return DSH_E_CHAR;
                        pos++;
                        continue;
                }
                if (ch == '\\') {
                        t->type |= DSH_T_QUOTED;
                        had_fragment = 1U;
                        pos++;
                        ch = dsh_line_get(line, pos);
                        if (ch == 0)
                                return DSH_E_CHAR;
                        pos++;
                        dsh_mask_set(&t->literal_mask, t->text.len);
                        dsh_mask_set(&t->quote_mask, t->text.len);
                        rc = dsh_s6_append(&t->text, ch);
                        if (rc != DSH_OK)
                                return rc;
                        continue;
                }
                if (ch == ' ' || dsh_operator(ch))
                        break;
                had_fragment = 1U;
                pos++;
                rc = dsh_s6_append(&t->text, ch);
                if (rc != DSH_OK)
                        return rc;
        }

        if (t->text.len == 0U && !had_fragment)
                return DSH_E_CHAR;
        if (DSH_TOKEN_QUOTED(t) && t->text.len != 0U &&
            (t->quote_mask.bits[0] | t->quote_mask.bits[1]) == 0UL)
                t->quote_mask.bits[0] = DSH_MASK_EMPTY_QUOTE;
        *posp = pos;
        return (int)dsh_record_pack(t,payload);
}

/* Return the exact record extent, zero at physical line end, or error.
 * Only one caller-owned packed token is live. */
int
dsh_lex_next_v216(const struct dsh_line *line,unsigned int *position,
    kword_t *payload)
{
        unsigned int pos=*position;
        int ch,type;
        while ((ch=dsh_line_get(line,pos))==' ') ++pos;
        if(!ch || ch=='#') return 0;
                type = dsh_operator(ch);
                if ((ch == '1' || ch == '2') &&
                    dsh_line_get(line,pos+1U) == '>' &&
                    dsh_line_get(line,pos+2U) == '&' &&
                    dsh_line_get(line,pos+3U) == (ch == '1' ? '2' : '1')) {
                        type = ch == '1' ? DSH_T_OUT_DUP : DSH_T_ERR_DUP;
                        pos += 3U;
                } else if (ch == '2' && dsh_line_get(line,pos+1U) == '>') {
                        type = DSH_T_ERR_OUT;
                        ++pos;
                        if (dsh_line_get(line,pos+1U) == '>') {
                                type = DSH_T_ERR_APPEND;
                                ++pos;
                        }
                } else if (ch == '$' && dsh_line_get(line, pos + 1U) == '(') {
                        type = DSH_T_DOLLAR_LPAREN;
                        pos++;
                } else if (type == DSH_T_REDIR_IN &&
                    dsh_line_get(line,pos+1U)=='<') {
                        if (DSH_MINIMAL_PROFILE) {
                                return DSH_E_SYNTAX;
                        }
                        type=DSH_T_HERE;
                        ++pos;
                } else if (type == DSH_T_REDIR_OUT &&
                    dsh_line_get(line, pos + 1U) == '>') {
                        type = DSH_T_APPEND;
                        pos++;
                }
        if(type) {
                payload[0]=(kword_t)type<<DSH_RECORD_TYPE_SHIFT;
                *position=pos+1U;
                return 1;
        }
        *position=pos;
        return dsh_add_word(line,position,payload);
}
