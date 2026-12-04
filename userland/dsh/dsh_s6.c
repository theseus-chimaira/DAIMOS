#include "dsh.h"

/* Both fixed SIXBIT buffers use the same word-clear loop. */
static void
dsh_clear_words(kword_t *words, unsigned int count)
{
        unsigned int i;

        for (i = 0U; i < count; ++i)
                words[i] = 0;
}

void
dsh_s6_clear(struct dsh_s6 *s)
{
        s->len = 0U;
        dsh_clear_words(s->words, DSH_S6_MAX_WORDS);
}

void
dsh_line_clear(struct dsh_line *line)
{
        if (line == 0)
                return;
        line->len = 0U;
        dsh_clear_words(line->words, DSH_LINE_MAX_WORDS);
}

int
dsh_s6_append(struct dsh_s6 *s, int ch)
{
        unsigned int rem;
        unsigned int wi;
        unsigned int sh;

        if (s == 0 || ch < 040 || ch > 0137 ||
            s->len >= DSH_S6_MAX_CHARS)
                return -1;
        /* There are at most eleven SIXBIT words.  Repeated subtraction uses
         * no general unsigned divide or temporary double-word register. */
        rem = s->len;
        wi = 0U;
        while (rem >= DSH_S6_CHARS_PER_WORD) {
                rem -= DSH_S6_CHARS_PER_WORD;
                ++wi;
        }
        sh = 30U - rem * 6U;
        s->words[wi] |= ((kword_t)(ch - 040) & 077UL) << sh;
        ++s->len;
        return 0;
}

int
dsh_s6_get(const struct dsh_s6 *s, unsigned int pos)
{
        unsigned int rem;
        unsigned int wi;
        unsigned int sh;

        if (s == 0 || pos >= s->len || pos >= DSH_S6_MAX_CHARS)
                return -1;
        rem = pos;
        wi = 0U;
        while (rem >= DSH_S6_CHARS_PER_WORD) {
                rem -= DSH_S6_CHARS_PER_WORD;
                ++wi;
        }
        sh = 30U - rem * 6U;
        return (int)(((s->words[wi] >> sh) & 077UL) + 040U);
}

int
dsh_s6_copy(struct dsh_s6 *dst, const struct dsh_s6 *src)
{
        if (dst == 0 || src == 0)
                return -1;
        *dst = *src;
        return 0;
}

int
dsh_s6_eq_text(const struct dsh_s6 *s, const char *text)
{
        unsigned int i;
        int ch;
        int want;

        if (s == 0 || text == 0)
                return 0;
        for (i = 0U; i < s->len; ++i) {
                ch = (unsigned char)text[i];
                if (ch == 0)
                        return 0;
                want = ch;
                if (want >= 'a' && want <= 'z')
                        want -= 'a' - 'A';
                if (dsh_s6_get(s, i) != want)
                        return 0;
        }
        return text[s->len] == 0;
}

int
dsh_s6_pack(const struct dsh_s6 *s, kword_t *dst, unsigned int words)
{
        unsigned int i;
        unsigned int used;

        if (s == 0 || dst == 0)
                return -1;
        used = (s->len + 5U) / 6U;
        if (words < used + 1U)
                return -1;
        for (i = 0U; i < words; ++i)
                dst[i] = 0;
        dst[0] = (kword_t)s->len;
        for (i = 0U; i < used; ++i)
                dst[i + 1U] = s->words[i];
        return 0;
}

int
dsh_s6_from_counted(struct dsh_s6 *dst, const kword_t *src)
{
        unsigned int i;
        unsigned int n;

        if (dst == 0 || src == 0)
                return -1;
        n = (unsigned int)(src[0] & 0777777UL);
        if (n > DSH_S6_MAX_CHARS)
                return -1;
        dsh_s6_clear(dst);
        dst->len = n;
        for (i = 0U; i < (n + 5U) / 6U; ++i)
                dst->words[i] = src[i + 1U];
        return 0;
}

int
dsh_s6_put(int fd, const struct dsh_s6 *s)
{
        kword_t packed[DSH_S6_MAX_WORDS + 1U];

        if (dsh_s6_pack(s, packed, DSH_S6_MAX_WORDS + 1U) != 0)
                return -1;
        return u_put_s6(fd, packed);
}

int
dsh_line_get(const struct dsh_line *line, unsigned int pos)
{
        unsigned int wi;
        unsigned int sh;

        if (line == 0 || pos >= line->len)
                return 0;
        wi = pos / DSH_S6_CHARS_PER_WORD;
        sh = 30U - (pos % DSH_S6_CHARS_PER_WORD) * 6U;
        return (int)(((line->words[wi] >> sh) & 077UL) + 040U);
}

/* Masks are optional for unquoted input. Guard the lexer at the rejected
 * 65th character as well as every ordinary mask access. */
void
dsh_mask_clear(struct dsh_mask *m)
{
        m->bits[0] = 0;
        m->bits[1] = 0;
}

void
dsh_mask_set(struct dsh_mask *m, unsigned int pos)
{
        kword_t *lane;

        if (pos >= DSH_S6_MAX_CHARS)
                return;
        lane = &m->bits[pos >> 5U];
        *lane |= (kword_t)1 << (pos & 31U);
}

int
dsh_mask_test(const struct dsh_mask *m, unsigned int pos)
{
        return m != 0 && pos < DSH_S6_MAX_CHARS &&
            (m->bits[pos >> 5U] & ((kword_t)1 << (pos & 31U))) != 0;
}
