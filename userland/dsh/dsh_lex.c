#include "dsh_lex.h"

/* One classification for word boundaries and operator emission.
 * The record type of >> and $( is selected only at the token boundary. */
static int
dsh_operator(int ch)
{
        switch (ch) {
        case ';': return DSH_T_SEMI;
        case '&': return DSH_T_BG;
        case '!': return DSH_T_PIPE;
        case '<': return DSH_T_REDIR_IN;
        case '>': return DSH_T_REDIR_OUT;
        case '(': return DSH_T_LPAREN;
        case ')': return DSH_T_RPAREN;
        default: return 0;
        }
}

static int
dsh_add_op(unsigned int max_tokens, unsigned int *ntokens, int type, kword_t *payload, unsigned int *words)
{
        if (*ntokens >= max_tokens)
                return DSH_E_OVERFLOW;
        if (payload != 0)
                payload[*words] = (kword_t)type << DSH_RECORD_TYPE_SHIFT;
        ++*words;
        (*ntokens)++;
        return DSH_OK;
}

static int
dsh_add_word(const struct dsh_line *line, unsigned int *posp, unsigned int max_tokens, unsigned int *ntokens, kword_t *payload, unsigned int *words)
{
        struct dsh_token scratch;
        struct dsh_token *t;
        unsigned int pos;
        unsigned int had_fragment;
        int quote;
        int rc;
        int ch;

        if (*ntokens >= max_tokens)
                return DSH_E_OVERFLOW;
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
        *words += dsh_record_pack(t, payload != 0 ? payload + *words : 0);
        (*ntokens)++;
        return DSH_OK;
}

int
dsh_lex_flat_v198(const struct dsh_line *line, unsigned int max_tokens, unsigned int *ntokens, int *errpos, kword_t *payload, unsigned int *words)
{
        unsigned int pos;
        int rc;
        int ch, type;

        if (line == 0 || ntokens == 0 || words == 0)
                return DSH_E_ARG;
        *ntokens = 0;
        *words = 0U;
        if (errpos != 0)
                *errpos = -1;
        pos = 0;

        while ((ch = dsh_line_get(line, pos)) != 0) {
                if (ch == ' ') {
                        pos++;
                        continue;
                }
                if (ch == '#')
                        break;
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
                                rc = DSH_E_SYNTAX;
                                goto bad;
                        }
                        type=DSH_T_HERE;
                        ++pos;
                } else if (type == DSH_T_REDIR_OUT &&
                    dsh_line_get(line, pos + 1U) == '>') {
                        type = DSH_T_APPEND;
                        pos++;
                }
                if (type != 0) {
                        rc = dsh_add_op(max_tokens, ntokens,
                            type, payload, words);
                        if (rc != DSH_OK) {
                                /* Report the first character of a failed
                                 * two-character operator, not its suffix. */
                                if (DSH_IS_DUP(type)) pos -= 3U;
                                else if (type == DSH_T_ERR_APPEND) pos -= 2U;
                                else if (type == DSH_T_ERR_OUT ||
                                    type == DSH_T_APPEND || type == DSH_T_HERE ||
                                    type == DSH_T_DOLLAR_LPAREN) --pos;
                                goto bad;
                        }
                        pos++;
                        continue;
                }
                rc = dsh_add_word(line, &pos, max_tokens, ntokens, payload, words);
                if (rc != DSH_OK)
                        goto bad;
        }

        return DSH_OK;

bad:
        if (errpos != 0)
                *errpos = (int)pos;
        return rc;
}


#ifndef DSH_FLAT_LEX_ONLY_V198
/* Test-only indexed view for the independent historical AST oracle.
 * The production shell and parser overlay do not link this adapter. */
int
dsh_lex_s6_line(const struct dsh_line *line, dsh_record *tokens,
    unsigned int max_tokens, unsigned int *ntokens, int *errpos,
    kword_t *payload, unsigned int *words)
{
        unsigned int i;
        int rc;
        if (tokens && !payload) return DSH_E_ARG;
        rc=dsh_lex_flat_v198(line,max_tokens,ntokens,errpos,
            tokens ? payload : 0,words);
        if (tokens && ntokens && words && line) {
                for (i=0U;i<*ntokens;++i) {
                        tokens[i]=payload;
                        payload+=dsh_record_words(payload);
                }
        }
        return rc;
}
#endif
