#include "dsh_lex.h"

static int
dsh_space(int ch)
{
        return ch == ' ';
}

static int
dsh_line_ch(const struct dsh_line *line, unsigned int pos)
{
        if (line == 0 || pos >= line->len)
                return 0;
        return dsh_line_get(line, pos);
}

static int
dsh_word_stop(int ch)
{
        return ch == 0 || dsh_space(ch) || ch == ';' || ch == '&' ||
            ch == '!' || ch == '<' || ch == '>' || ch == '(' ||
            ch == ')';
}

static int
dsh_add_op(dsh_record *tokens, unsigned int max_tokens, unsigned int *ntokens, int type, kword_t *payload, unsigned int *words)
{
        if (*ntokens >= max_tokens)
                return DSH_E_OVERFLOW;
        if (tokens != 0) {
                tokens[*ntokens] = payload + *words;
                payload[*words] = (kword_t)type << DSH_RECORD_TYPE_SHIFT;
        }
        ++*words;
        (*ntokens)++;
        return DSH_OK;
}

static int
dsh_add_word(const struct dsh_line *line, unsigned int *posp, dsh_record *tokens, unsigned int max_tokens, unsigned int *ntokens, kword_t *payload, unsigned int *words)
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

        while ((ch = dsh_line_ch(line, pos)) != 0) {
                if (ch == '\'' || ch == '"') {
                        quote = ch;
                        t->type |= DSH_T_QUOTED;
                        had_fragment = 1U;
                        pos++;
                        while ((ch = dsh_line_ch(line, pos)) != 0 &&
                            ch != quote) {
                                if (quote == '"' && ch == '\\') {
                                        int next;

                                        next = dsh_line_ch(line, pos + 1U);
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
                        if (dsh_line_ch(line, pos) != quote)
                                return DSH_E_CHAR;
                        pos++;
                        continue;
                }
                if (ch == '\\') {
                        t->type |= DSH_T_QUOTED;
                        had_fragment = 1U;
                        pos++;
                        ch = dsh_line_ch(line, pos);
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
                if (dsh_word_stop(ch))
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
        if (tokens != 0)
                tokens[*ntokens] = payload + *words;
        *words += dsh_record_pack(t, tokens != 0 ? payload + *words : 0);
        (*ntokens)++;
        return DSH_OK;
}

int
dsh_lex_s6_line(const struct dsh_line *line, dsh_record *tokens, unsigned int max_tokens, unsigned int *ntokens, int *errpos, kword_t *payload, unsigned int *words)
{
        unsigned int pos;
        int rc;
        int ch;

        if (line == 0 || ntokens == 0 || words == 0 || (tokens != 0 && payload == 0))
                return DSH_E_ARG;
        *ntokens = 0;
        *words = 0U;
        if (errpos != 0)
                *errpos = -1;
        pos = 0;

        while ((ch = dsh_line_ch(line, pos)) != 0) {
                if (dsh_space(ch)) {
                        pos++;
                        continue;
                }
                if (ch == '#')
                        break;
                if (ch == '$' && dsh_line_ch(line, pos + 1U) == '(') {
                        rc = dsh_add_op(tokens, max_tokens, ntokens,
                            DSH_T_DOLLAR_LPAREN, payload, words);
                        if (rc != DSH_OK)
                                goto bad;
                        pos += 2U;
                        continue;
                }
                if (ch == ';' || ch == '&' || ch == '!' || ch == '<' ||
                    ch == '>' || ch == '(' || ch == ')') {
                        if (ch == ';')
                                rc = dsh_add_op(tokens, max_tokens, ntokens,
                                    DSH_T_SEMI, payload, words);
                        else if (ch == '&')
                                rc = dsh_add_op(tokens, max_tokens, ntokens,
                                    DSH_T_BG, payload, words);
                        else if (ch == '!')
                                rc = dsh_add_op(tokens, max_tokens, ntokens,
                                    DSH_T_PIPE, payload, words);
                        else if (ch == '<')
                                rc = dsh_add_op(tokens, max_tokens, ntokens,
                                    DSH_T_REDIR_IN, payload, words);
                        else if (ch == '>') {
                                if (dsh_line_ch(line, pos + 1U) == '>') {
                                        rc = dsh_add_op(tokens, max_tokens,
                                            ntokens, DSH_T_APPEND, payload, words);
                                        if (rc == DSH_OK)
                                                pos++;
                                } else {
                                        rc = dsh_add_op(tokens, max_tokens,
                                            ntokens, DSH_T_REDIR_OUT, payload, words);
                                }
                        } else if (ch == '(')
                                rc = dsh_add_op(tokens, max_tokens, ntokens,
                                    DSH_T_LPAREN, payload, words);
                        else
                                rc = dsh_add_op(tokens, max_tokens, ntokens,
                                    DSH_T_RPAREN, payload, words);
                        if (rc != DSH_OK)
                                goto bad;
                        pos++;
                        continue;
                }
                rc = dsh_add_word(line, &pos, tokens, max_tokens, ntokens, payload, words);
                if (rc != DSH_OK)
                        goto bad;
        }

        return DSH_OK;

bad:
        if (errpos != 0)
                *errpos = (int)pos;
        return rc;
}
