#include "dsh.h"

struct dsh_s6 dsh_var_scratch;

static int
dsh_name_char(int ch, int first)
{
        if (ch >= 'A' && ch <= 'Z')
                return 1;
        if (!first && ch >= '0' && ch <= '9')
                return 1;
        return ch == '_';
}

static int
dsh_append_s6(struct dsh_s6 *dst, const struct dsh_s6 *src)
{
        unsigned int i;

        for (i = 0U; i < src->len; ++i)
                if (dsh_s6_append(dst, dsh_s6_get(src, i)) != 0)
                        return -1;
        return 0;
}

/* Read startup records in their original packed representation, without
 * materializing a fixed-width copy. Expanded argument views use the same
 * bounded output primitive. Startup lengths were validated by DSHINIT. */
static int
dsh_append_arg(struct dsh_s6 *out, const struct dsh_state *st,
    unsigned int index)
{
        const kword_t *record;
        unsigned int i, n;

        if (st->args != 0)
                return dsh_append_s6(out, &st->args[index]);
        record = st->counted_args[index];
        n = (unsigned int)(record[0] & 0777777UL);
        for (i = 0U; i < n; ++i)
                if (dsh_s6_append(out, (int)((record[1U + i / 6U] >>
                    (30U - 6U * (i % 6U))) & 077UL) + 040) != 0)
                        return -1;
        return 0;
}

static int
dsh_append_uint(struct dsh_s6 *out, unsigned int value)
{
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
}

static const struct dsh_s6 *
dsh_var_get_range(const struct dsh_state *st, const struct dsh_s6 *in,
    unsigned int first, unsigned int last)
{
        struct dsh_s6 name;
        unsigned int i;

        dsh_s6_clear(&name);
        for (i = first; i < last; ++i)
                if (dsh_s6_append(&name, dsh_s6_get(in, i)) != 0)
                        return 0;
        return dsh_var_get(st, &name);
}

int
dsh_expand_quoted(const struct dsh_state *st, const struct dsh_s6 *in,
    const struct dsh_mask *literal_mask,
    const struct dsh_mask *quote_mask, struct dsh_s6 *out,
    struct dsh_mask *out_quote_mask)
{
        const struct dsh_s6 *value;
        unsigned int begin;
        unsigned int first;
        unsigned int i;
        unsigned int last;
        unsigned int n;
        int ch;
        int quoted;

        dsh_s6_clear(out);
        if (out_quote_mask != 0)
                dsh_mask_clear(out_quote_mask);
        for (i = 0U; i < in->len;) {
                ch = dsh_s6_get(in, i++);
                quoted = dsh_mask_test(quote_mask, i - 1U);
                if (ch != '$' || dsh_mask_test(literal_mask, i - 1U) ||
                    i >= in->len) {
                        begin = out->len;
                        if (dsh_s6_append(out, ch) != 0)
                                return -1;
                        goto mark_quotes;
                }
                begin = out->len;
                ch = dsh_s6_get(in, i);
                if (ch >= '0' && ch <= '9') {
                        ++i;
                        n = (unsigned int)(ch - '0');
                        if (n == 0U) {
                                if (st->arg0 != 0 &&
                                    dsh_append_s6(out, st->arg0) != 0)
                                        return -1;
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
                                if (a != 0U &&
                                    dsh_s6_append(out, ' ') != 0)
                                        return -1;
                                if (dsh_append_arg(out, st, a) != 0)
                                        return -1;
                        }
                        goto mark_quotes;
                }
                if (ch == '[') {
                        ++i;
                        first = i;
                        while (i < in->len && dsh_s6_get(in, i) != ']') {
                                if (!dsh_name_char(dsh_s6_get(in, i),
                                    i == first))
                                        return -1;
                                ++i;
                        }
                        /* An empty or unterminated bracketed variable is
                         * invalid.  Never silently use the truncated name. */
                        if (i == first || i >= in->len)
                                return -1;
                        last = i;
                        ++i;
                } else {
                        first = i;
                        while (i < in->len) {
                                ch = dsh_s6_get(in, i);
                                if (!dsh_name_char(ch, i == first))
                                        break;
                                ++i;
                        }
                        last = i;
                }
                value = dsh_var_get_range(st, in, first, last);
                if (value != 0 && dsh_append_s6(out, value) != 0)
                        return -1;
mark_quotes:
                if (quoted && out_quote_mask != 0)
                        for (n = begin; n < out->len; ++n)
                                dsh_mask_set(out_quote_mask, n);
        }
        return 0;
}

int
dsh_expand_mask(const struct dsh_state *st, const struct dsh_s6 *in,
    const struct dsh_mask *literal_mask, struct dsh_s6 *out)
{
        return dsh_expand_quoted(st, in, literal_mask, 0, out, 0);
}
