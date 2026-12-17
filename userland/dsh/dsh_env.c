/*
 * Bounded expansion of counted SIXBIT shell words, positional arguments,
 * named variables and prompt templates.
 */

#include "dsh.h"

/*
 * Test a variable-name character using the initial or subsequent
 * character-class mask.
 */
int
dsh_name_char(int ch,int first)
{
        return dsh_charclass(ch)&(first?16:48);
}

/* Borrow a canonical counted positional record. */
static int
dsh_append_arg(struct dsh_s6 *out, const struct dsh_state *st,
    unsigned int index)
{
        return dsh_s6_append_record(out, st->counted_args[index]);
}

/* Append an unsigned decimal value to a bounded SIXBIT output word. */
static int
dsh_append_uint(struct dsh_s6 *out, unsigned int value)
{
#ifdef DSH_NATIVE_OUTPUT
        kword_t digits[3];
        u_uint_s6(digits,(kword_t)value);
        return dsh_s6_append_record(out,digits);
#else
        char digits[12];
        unsigned int n;

        n = 0U;
        do {
                digits[n++] = (char)('0' + value % 10U);
                value /= 10U;
        } while (value != 0U && n < sizeof(digits));
        while (n != 0U)
                if (dsh_s6_append(out, digits[--n]) != 0)
                        return -1;
        return 0;
#endif
}

/* Copy a bounded variable-name slice and borrow its current packed value. */
static const kword_t *
dsh_var_get_range(const struct dsh_state *st, const kword_t *in,
    unsigned int first, unsigned int last, unsigned int *len)
{
        struct dsh_s6 name;
        if(dsh_copy_range(&name,in+1U,first,last)) return 0;
        return dsh_var_view(st, &name, len);
}

#if !DSH_MINIMAL_PROFILE
/* An operand is a bounded range of the original packed token. No second
 * lexer, temporary token, or variable-scratch pointer survives recursion. */
#define DSH_PARAM_DEPTH 4U

static int dsh_expand_range(struct dsh_state *st, const kword_t *in,
    struct dsh_s6 *out, struct dsh_mask *out_quote_mask,
    const struct dsh_mask *masks, unsigned int i, unsigned int len,
    int prompt, unsigned int depth);

/*
 * Assign the expanded operand slice to the named variable, preserving its
 * export state.
 */
static int
dsh_param_assign(struct dsh_state *st, const kword_t *in,
    unsigned int first, unsigned int last, const struct dsh_s6 *out,
    unsigned int begin)
{
        struct dsh_s6 name, value;
        unsigned int i;

        dsh_s6_clear(&name);
        dsh_s6_clear(&value);
        for (i = first; i < last; ++i)
                if (dsh_s6_append(&name, dsh_record_get(in, i)) != 0)
                        return -1;
        for (i = begin; i < out->len; ++i)
                if (dsh_s6_append(&value, dsh_s6_get(out, i)) != 0)
                        return -1;
        /* Preserve export status and reset the GETOPTS cursor if needed. */
        return dsh_assign_var(st, &name, &value, -1);
}

/*
 * Evaluate a bounded bracketed parameter operator, locating its matching
 * delimiter before selecting and expanding the operand.
 */
static int
dsh_param_expand(struct dsh_state *st, const kword_t *in,
    struct dsh_s6 *out, struct dsh_mask *out_quote_mask,
    const struct dsh_mask *masks, unsigned int first, unsigned int last,
    unsigned int *pos, unsigned int len, unsigned int depth)
{
        const kword_t *value;
        unsigned int value_len;
        unsigned int start, end, nesting, begin, j;
        int op, ch, nonempty;

        if (depth >= DSH_PARAM_DEPTH || *pos + 1U >= len)
                return -1;
        op = dsh_record_get(in, *pos + 1U);
        if (op != '-' && op != '=' && op != '+' && op != '?')
                return -1;
        if (dsh_mask_test(&masks[0], *pos) ||
            dsh_mask_test(&masks[0], *pos + 1U))
                return -1;
        start = *pos + 2U;
        nesting = 1U;
        /* Find the matching delimiter before evaluating either branch.
         * Literal dollars/brackets are data; $$ consumes both dollars. */
        for (end = start; end < len; ++end) {
                ch = dsh_record_get(in, end);
                if (dsh_mask_test(&masks[0], end))
                        continue;
                if (ch == '$' && end + 1U < len) {
                        ch = dsh_record_get(in, end + 1U);
                        if (ch == '$') {
                                ++end;
                                continue;
                        }
                        if (ch == '[') {
                                if (++nesting + depth > DSH_PARAM_DEPTH)
                                        return -1;
                                ++end;
                                continue;
                        }
                } else if (ch == ']' && --nesting == 0U)
                        break;
        }
        if (end == len)
                return -1;
        *pos = end + 1U;
        value = dsh_var_get_range(st, in, first, last, &value_len);
        nonempty = value != 0 && value_len != 0U;
        if (nonempty && op != '+')
                return dsh_s6_append_words(out, value_len, value);
        if (!nonempty && op == '+')
                return 0;
        begin = out->len;
        if (dsh_expand_range(st, in, out, out_quote_mask, masks,
            start, end, 0, depth + 1U) != 0)
                return -1;
        if (op == '=')
                return dsh_param_assign(st, in, first, last, out, begin);
        if (op == '?') {
                (void)u_puts(2, "DSH: PARAMETER: ");
                for (j = first; j < last; ++j)
                        (void)u_putc(2, dsh_record_get(in, j));
                (void)u_puts(2, ": ");
                if (begin == out->len)
                        (void)u_puts(2, "UNSET OR EMPTY");
                else
                        for (j = begin; j < out->len; ++j)
                                (void)u_putc(2, dsh_s6_get(out, j));
                (void)u_crlf(2);
                return -1;
        }
        return 0;
}

#endif

/*
 * Expand a packed input range into a bounded output, preserving quote masks
 * and applying the selected profile's parameter rules.
 */
static int
dsh_expand_range(struct dsh_state *st, const kword_t *in,
    struct dsh_s6 *out, struct dsh_mask *out_quote_mask,
    const struct dsh_mask *masks, unsigned int i, unsigned int len,
    int prompt, unsigned int depth)
{
        const kword_t *value;
        unsigned int value_len;
        unsigned int begin;
        unsigned int first;
        unsigned int last;
        unsigned int n;
        int ch;
        int quoted;

#if DSH_MINIMAL_PROFILE
        (void)depth;
#endif

        while (i < len) {
                ch = dsh_record_get(in, i++);
                /* Stored prompt templates have no lexer quote masks. */
                if (!DSH_MINIMAL_PROFILE && prompt && ch == '\\' && i < len &&
                    (dsh_record_get(in, i) == '$' ||
                     dsh_record_get(in, i) == '\\')) {
                        if (dsh_s6_append(out, dsh_record_get(in, i++)) != 0)
                                return -1;
                        continue;
                }
                quoted = out_quote_mask != 0 && dsh_mask_test(&masks[1], i - 1U);
                if (ch != '$' || dsh_mask_test(&masks[0], i - 1U) ||
                    i >= len) {
                        begin = out->len;
                        if (dsh_s6_append(out, ch) != 0)
                                return -1;
                        goto mark_quotes;
                }
                begin = out->len;
                ch = dsh_record_get(in, i);
                if (dsh_charclass(ch)&32) {
                        ++i;
                        n = (unsigned int)(ch - '0');
                        if (n == 0U) {
#ifdef DSH_PACKED_STATE
                                if (st->identity && dsh_s6_append_record(out, st->identity) != 0)
                                        return -1;
#else
                                if (dsh_s6_append_s6(out, &st->identity) != 0)
                                        return -1;
#endif
                        } else if (n <= st->argc &&
                            dsh_append_arg(out, st, n - 1U) != 0)
                                return -1;
                        goto mark_quotes;
                }
                if (ch == '?') {
                        ++i;
                        if (dsh_append_uint(out, st->status) != 0)
                                return -1;
                        goto mark_quotes;
                }
                if (ch == '#') {
                        ++i;
                        if (dsh_append_uint(out, st->argc) != 0)
                                return -1;
                        goto mark_quotes;
                }
                if (ch == '$') {
                        int pid;

                        ++i;
                        pid = dsys_getpid();
                        if (pid < 0 ||
                            dsh_append_uint(out, (unsigned int)pid) != 0)
                                return -1;
                        goto mark_quotes;
                }
                if (ch == '@') {
                        unsigned int a;

                        ++i;
                        for (a = 0U; a < st->argc; ++a) {
                                if ((a && dsh_s6_append(out,' ')) ||
                                    dsh_append_arg(out,st,a)) return -1;
                        }
                        goto mark_quotes;
                }
                {
                        int bracket=ch=='[';
                        if(bracket) ++i;
                        first=i;
                        while(i<len && dsh_name_char(dsh_record_get(in,i),i==first)) ++i;
                        last=i;
                        if(bracket) {
                                if(i==first || i>=len) return -1;
                                ch=dsh_record_get(in,i);
#if !DSH_MINIMAL_PROFILE
                                if(ch==':') {
                                        if(prompt || dsh_param_expand(st,in,out,
                                            out_quote_mask,masks,first,last,&i,len,depth)) return -1;
                                        goto mark_quotes;
                                }
#endif
                                if(ch!=']') return -1;
                                ++i;
                        }
                }
                /* PWD is virtual only in a prompt, never a shell-table
                 * entry. Query the kernel after CD (or directory rename). */
                if (!DSH_MINIMAL_PROFILE && prompt && last - first == 3 &&
                    dsh_record_get(in, first) == 'P' &&
                    dsh_record_get(in, first + 1U) == 'W' &&
                    dsh_record_get(in, first + 2U) == 'D') {
                        kword_t cwd[U_PATH_WORDS];

                        if (dsys_getcwd(cwd, U_PATH_WORDS) != 0 ||
                            DSH_RECORD_LEN(cwd) > DSH_S6_MAX_CHARS ||
                            dsh_s6_append_record(out, cwd) != 0)
                                return -1;
                        goto mark_quotes;
                }
                value = dsh_var_get_range(st, in, first, last, &value_len);
                if (value != 0 && dsh_s6_append_words(out, value_len, value) != 0)
                        return -1;
mark_quotes:
                if (quoted && out_quote_mask != 0)
                        for (n = begin; n < out->len; ++n)
                                dsh_mask_set(out_quote_mask, n);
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
        struct dsh_mask masks[2];

        dsh_record_masks(in, masks);
        dsh_s6_clear(out);
        if (out_quote_mask != 0)
                dsh_mask_clear(out_quote_mask);
        return dsh_expand_range(st, in, out, out_quote_mask, masks,
            0U, DSH_RECORD_LEN(in), prompt, 0U);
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
