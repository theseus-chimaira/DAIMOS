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

/* Both argument views share the bounded packed append primitive. */
static int
dsh_append_arg(struct dsh_s6 *out, const struct dsh_state *st,
    unsigned int index)
{
        if (st->args != 0)
                return dsh_s6_append_s6(out, &st->args[index]);
        return dsh_s6_append_record(out, st->counted_args[index]);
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
dsh_var_get_range(const struct dsh_state *st, const kword_t *in,
    unsigned int first, unsigned int last)
{
        struct dsh_s6 name;
        unsigned int i;

        dsh_s6_clear(&name);
        for (i = first; i < last; ++i)
                if (dsh_s6_append(&name, dsh_record_get(in, i)) != 0)
                        return 0;
        return dsh_var_get(st, &name);
}

int
dsh_expand_record(const struct dsh_state *st, const kword_t *in,
    struct dsh_s6 *out,
    struct dsh_mask *out_quote_mask)
{
        const struct dsh_s6 *value;
        struct dsh_mask masks[2];
        unsigned int len;
        unsigned int begin;
        unsigned int first;
        unsigned int i;
        unsigned int last;
        unsigned int n;
        int ch;
        int quoted;

        len = DSH_RECORD_LEN(in);
        dsh_record_masks(in, masks);
        dsh_s6_clear(out);
        if (out_quote_mask != 0)
                dsh_mask_clear(out_quote_mask);
        for (i = 0U; i < len;) {
                ch = dsh_record_get(in, i++);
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
                if (ch >= '0' && ch <= '9') {
                        ++i;
                        n = (unsigned int)(ch - '0');
                        if (n == 0U) {
                                if (st->arg0 != 0 &&
                                    dsh_s6_append_s6(out, st->arg0) != 0)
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
                        while (i < len && dsh_record_get(in, i) != ']') {
                                if (!dsh_name_char(dsh_record_get(in, i),
                                    i == first))
                                        return -1;
                                ++i;
                        }
                        /* An empty or unterminated bracketed variable is
                         * invalid.  Never silently use the truncated name. */
                        if (i == first || i >= len)
                                return -1;
                        last = i;
                        ++i;
                } else {
                        first = i;
                        while (i < len) {
                                ch = dsh_record_get(in, i);
                                if (!dsh_name_char(ch, i == first))
                                        break;
                                ++i;
                        }
                        last = i;
                }
                value = dsh_var_get_range(st, in, first, last);
                if (value != 0 && dsh_s6_append_s6(out, value) != 0)
                        return -1;
mark_quotes:
                if (quoted && out_quote_mask != 0)
                        for (n = begin; n < out->len; ++n)
                                dsh_mask_set(out_quote_mask, n);
        }
        return 0;
}
