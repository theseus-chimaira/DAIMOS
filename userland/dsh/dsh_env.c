/*
 * Bounded expansion of counted SIXBIT shell words, positional arguments,
 * named variables and prompt templates.
 */

#include "dsh.h"
#include "pdp10-sixbit.h"

/*
 * Test a variable-name character using the initial or subsequent
 * character-class mask.
 */
int
dsh_name_char(int ch,int first)
{
        return dsh_charclass(ch)&(first?16:48);
}

/* Nested operands share the source, destination and lexer masks.
 * Record lengths occupy only 18 bits. Signed indices let the PDP-10
 * compare positions directly without biasing the sign bits. */
struct dsh_expansion {
        struct dsh_mask masks[2];
        struct dsh_mask *quotes;
        int prompt;
        const kword_t *in;
        struct dsh_state *st;
};

/* Copy a bounded variable-name slice and borrow its current packed value. */
static const kword_t *
dsh_var_get_range(const struct dsh_expansion *x,
    unsigned int first, unsigned int last, unsigned int *len)
{
        struct dsh_s6 name;

        if (dsh_copy_range(&name, x->in + 1U, first, last))
                return 0;
        return dsh_var_view(x->st, &name, len);
}

#if !DSH_MINIMAL_PROFILE
/* An operand is a bounded range of the original packed token. No second
 * lexer, temporary token, or variable-scratch pointer survives recursion. */
#define DSH_PARAM_DEPTH 4

static int dsh_expand_range(struct dsh_s6 *out, const struct dsh_expansion *x,
    int i, int len, int depth);

/*
 * Assign the expanded operand slice to the named variable, preserving its
 * export state.
 */
static int
dsh_param_assign(const struct dsh_expansion *x,
    unsigned int first, unsigned int last, const struct dsh_s6 *out,
    unsigned int begin)
{
        struct dsh_s6 name, value;

        if (dsh_copy_range(&name, x->in + 1U, first, last) ||
            dsh_copy_range(&value, out->words, begin, out->len))
                return -1;
        /* Preserve export status and reset the GETOPTS cursor if needed. */
        return dsh_assign_var(x->st, &name, &value, -1);
}

/* Return the closing bracket or len on malformed input. */
static int
dsh_param_end(const kword_t *in, const struct dsh_mask *masks,
    int start, int len, int depth)
{
        int nesting;
        int end, ch;

        nesting = 1;
        /* Find the matching delimiter before evaluating either branch.
         * Literal dollars/brackets are data; $$ consumes both dollars. */
        for (end = start; end < len; ++end) {
                ch = dsh_record_get(in, end);
                if (dsh_mask_test(&masks[0], end))
                        continue;
                if (ch == '$' && end + 1 < len) {
                        ch = dsh_record_get(in, end + 1);
                        if (ch == '$') {
                                ++end;
                                continue;
                        }
                        if (ch == '[') {
                                if (++nesting + depth > DSH_PARAM_DEPTH)
                                        return len;
                                ++end;
                                continue;
                        }
                } else if (ch == ']' && --nesting == 0)
                        break;
        }
        return end;
}

/*
 * Evaluate a bounded bracketed parameter operator, locating its matching
 * delimiter before selecting and expanding the operand.
 */
static int
dsh_param_expand(struct dsh_s6 *out, const struct dsh_expansion *x,
    int first, int last, int *pos, int len, int depth)
{
        const kword_t *value;
        unsigned int value_len;
        unsigned int begin;
        int end, j;
        int op, nonempty;

        if (depth >= DSH_PARAM_DEPTH || last + 1 >= len)
                return -1;
        op = dsh_record_get(x->in, last + 1);
        if (op != '-' && op != '=' && op != '+' && op != '?')
                return -1;
        if (dsh_mask_test(&x->masks[0], last) ||
            dsh_mask_test(&x->masks[0], last + 1))
                return -1;
        end = dsh_param_end(x->in, x->masks, last + 2, len, depth);
        if (end == len)
                return -1;
        *pos = end + 1;
        value = dsh_var_get_range(x, first, last, &value_len);
        nonempty = value != 0 && value_len != 0U;
        if (nonempty && op != '+')
                return dsh_s6_append_words(out, value_len, value);
        if (!nonempty && op == '+')
                return 0;
        begin = out->len;
        if (dsh_expand_range(out, x, last + 2, end, depth + 1) != 0)
                return -1;
        if (op == '=')
                return dsh_param_assign(x, first, last, out, begin);
        if (op == '?') {
                (void)u_puts(2, "DSH: PARAMETER: ");
                for (j = first; j < last; ++j)
                        (void)u_putc(2, dsh_record_get(x->in, j));
                (void)u_puts(2, ": ");
                if (begin == out->len)
                        (void)u_puts(2, "UNSET OR EMPTY");
                else
                        for (j = begin; j < (int)out->len; ++j)
                                (void)u_putc(2, dsh_s6_get(out, j));
                (void)u_crlf(2);
                return -1;
        }
        return 0;
}

/* Keep the path buffer off the recursive expansion stack. */
static int
dsh_append_cwd(struct dsh_s6 *out)
{
        kword_t cwd[U_PATH_WORDS];

        if (dsys_getcwd(cwd, U_PATH_WORDS) != 0 ||
            DSH_RECORD_LEN(cwd) > DSH_S6_MAX_CHARS)
                return -1;
        return dsh_s6_append_record(out, cwd);
}
#endif

/*
 * Expand a packed input range into a bounded output, preserving quote masks
 * and applying the selected profile's parameter rules.
 */
static int
dsh_expand_range(struct dsh_s6 *out, const struct dsh_expansion *x,
    int i, int len, int depth)
{
        const kword_t *value;
        unsigned int value_len;
        int begin, first, last, n;
        int ch;

#if DSH_MINIMAL_PROFILE
        (void)depth;
#endif

        while (i < len) {
                ch = dsh_record_get(x->in, i++);
                /* Stored prompt templates have no lexer quote masks. */
                if (!DSH_MINIMAL_PROFILE && x->prompt && ch == '\\' && i < len) {
                        int next = dsh_record_get(x->in, i);

                        if (next == '$' || next == '\\') {
                                ++i;
                                if (dsh_s6_append(out, next) != 0)
                                        return -1;
                                continue;
                        }
                }
                /* An unquoted character contributes an empty mask range,
                 * even when a nested operand marks some of its own text. */
                begin = DSH_S6_MAX_CHARS;
                if (x->quotes && dsh_mask_test(&x->masks[1], i - 1))
                        begin = out->len;
                if (ch != '$' || i >= len || dsh_mask_test(&x->masks[0], i - 1)) {
                        if (dsh_s6_append(out, ch) != 0)
                                return -1;
                        goto mark_quotes;
                }
                ch = dsh_record_get(x->in, i);
                if (dsh_charclass(ch)&32) {
                        unsigned int arg = (unsigned int)(ch - '0');

                        ++i;
                        if (arg == 0U) {
#ifdef DSH_PACKED_STATE
                                if (x->st->identity && dsh_s6_append_record(out, x->st->identity) != 0)
                                        return -1;
#else
                                if (dsh_s6_append_s6(out, &x->st->identity) != 0)
                                        return -1;
#endif
                        } else if (arg <= x->st->argc &&
                            dsh_s6_append_record(out, x->st->counted_args[arg - 1U]) != 0)
                                return -1;
                        goto mark_quotes;
                }
                if (ch == '?' || ch == '#' || ch == '$') {
                        unsigned int number;

                        ++i;
                        if (ch == '$') {
                                int pid = dsys_getpid();

                                if (pid < 0)
                                        return -1;
                                number = (unsigned int)pid;
                        } else
                                number = ch == '?' ? x->st->status : x->st->argc;
                        if (dsh_append_uint(out, number) != 0)
                                return -1;
                        goto mark_quotes;
                }
                if (ch == '@') {
                        unsigned int a;

                        ++i;
                        for (a = 0U; a < x->st->argc; ++a) {
                                if ((a && dsh_s6_append(out, ' ')) ||
                                    dsh_s6_append_record(out, x->st->counted_args[a]))
                                        return -1;
                        }
                        goto mark_quotes;
                }
                {
                        int bracket=ch=='[';
                        if(bracket) ++i;
                        first=i;
                        while(i<len && dsh_name_char(dsh_record_get(x->in,i),i==first)) ++i;
                        last=i;
                        if(bracket) {
                                if(i==first || i>=len) return -1;
                                ch=dsh_record_get(x->in,i);
#if !DSH_MINIMAL_PROFILE
                                if(ch==':') {
                                        if (x->prompt || dsh_param_expand(out, x,
                                            first, last, &i, len, depth))
                                                return -1;
                                        goto mark_quotes;
                                }
#endif
                                if(ch!=']') return -1;
                                ++i;
                        }
                }
#if !DSH_MINIMAL_PROFILE
                /* PWD is virtual only in a prompt, never a shell-table
                 * entry. Query the kernel after CD (or directory rename). */
                if (x->prompt && last - first == 3) {
                        kword_t name;

                        u_s6_slice(&name, x->in + 1U, first, 3U);
                        if ((name >> 18) == PDP10_SIX3('P','W','D')) {
                                if (dsh_append_cwd(out) != 0)
                                        return -1;
                                goto mark_quotes;
                        }
                }
#endif
                value = dsh_var_get_range(x, first, last, &value_len);
                if (value != 0 && dsh_s6_append_words(out, value_len, value) != 0)
                        return -1;
mark_quotes:
                for (n = begin; n < (int)out->len; ++n)
                        dsh_mask_set(x->quotes, n);
        }
        return 0;
}

/*
 * Initialize expansion output and quote state, then expand the entire
 * counted token.
 */
static int
dsh_expand(struct dsh_state *st, const kword_t *in,
    struct dsh_s6 *out, struct dsh_mask *out_quote_mask, int prompt)
{
        struct dsh_expansion x;

        x.quotes = out_quote_mask;
        x.prompt = prompt;
        x.in = in;
        x.st = st;
        dsh_record_masks(in, x.masks);
        dsh_s6_clear(out);
        if (out_quote_mask != 0)
                dsh_mask_clear(out_quote_mask);
        return dsh_expand_range(out, &x, 0, DSH_RECORD_LEN(in), 0);
}

/* Expand one counted shell token without prompt-specific substitutions. */
int
dsh_expand_record(struct dsh_state *st, const kword_t *in,
    struct dsh_s6 *out, struct dsh_mask *out_quote_mask)
{
        return dsh_expand(st, in, out, out_quote_mask, 0);
}

#if !DSH_MINIMAL_PROFILE
/* Snapshot the template before expanding into the output object.
 * One pass, no lexing, globbing, command execution or heap allocation. */
int
dsh_expand_prompt(struct dsh_state *st, const struct dsh_s6 *pattern,
    struct dsh_s6 *out)
{
        kword_t record[1U + DSH_S6_MAX_WORDS];

        if (dsh_s6_pack(pattern, record, 1U + DSH_S6_MAX_WORDS) != 0)
                return -1;
        return dsh_expand(st, record, out, 0, 1);
}
#endif
