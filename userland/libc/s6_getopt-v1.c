#include "s6_getopt-v1.h"

static int
s6opt_char(const struct s6opt_word *w, unsigned int i)
{
        return (int)((w->words[i / 6U] >> (30U - 6U * (i % 6U))) & 077UL) + 040;
}

int
s6_getopt_v1(const struct s6opt_word *spec, const struct s6opt_word *word,
    const struct s6opt_word *next, struct s6opt_result *r)
{
        unsigned int i, start, off;
        int ch, kind;

        off = r->offset;
        r->advance = 0U;
        r->option = '?';
        r->arg.words = 0;
        r->arg.len = r->first = 0U;
        r->silent = spec->len != 0U && s6opt_char(spec, 0U) == ':';
        start = (unsigned int)r->silent;
        /* Validate the whole descriptor even on end of options. */
        for (i = start; i < spec->len; ++i) {
                ch = s6opt_char(spec, i);
                if (!((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')))
                        return S6OPT_BAD;
                if (i + 1U < spec->len && s6opt_char(spec, i + 1U) == ':')
                        ++i;
        }
        if (off == S6OPT_END_OFFSET || word == 0 || word->len < 2U ||
            s6opt_char(word, 0U) != '-') {
                r->offset = S6OPT_END_OFFSET;
                return S6OPT_END;
        }
        if (off == 0U && word->len == 2U && s6opt_char(word, 1U) == '-') {
                r->advance = 1U;
                r->offset = S6OPT_END_OFFSET;
                return S6OPT_END;
        }
        if (off == 0U)
                off = 1U;
        if (off >= word->len)
                return S6OPT_BAD;
        r->option = s6opt_char(word, off++);
        for (i = start; i < spec->len; ++i)
                if (r->option != ':' && s6opt_char(spec, i) == r->option)
                        break;
        kind = S6OPT_OPTION;
        if (i == spec->len)
                kind = S6OPT_UNKNOWN;
        else if (i + 1U < spec->len && s6opt_char(spec, i + 1U) == ':') {
                if (off < word->len) {
                        r->arg.words = word->words;
                        r->arg.len = word->len - off;
                        r->first = off;
                } else if (next != 0) {
                        r->arg = *next;
                        r->advance = 1U;
                } else
                        kind = S6OPT_MISSING;
                off = word->len;
        }
        if (off == word->len) {
                ++r->advance;
                off = 0U;
        }
        r->offset = off;
        return kind;
}
