#include "dsh.h"
#include "dsh_lex.h"

#include "pdp10-sixbit.h"

/* A keyword occupies at most five SIXBIT characters. The unused low
 * six bits hold its length in the lookup table; length distinguishes
 * a keyword from a word with trailing spaces. One native word per ID. */
static unsigned int
dsh_keyword(int type, unsigned int len, kword_t first)
{
        static const kword_t keys[] = {
                PDP10_SIX6('I','F',' ',' ',' ',' ') | 2UL, /* IF */
                PDP10_SIX6('F','O','R',' ',' ',' ') | 3UL, /* FOR */
                PDP10_SIX6('W','H','I','L','E',' ') | 5UL, /* WHILE */
                PDP10_SIX6('U','N','T','I','L',' ') | 5UL, /* UNTIL */
                PDP10_SIX6('D','E','F',' ',' ',' ') | 3UL, /* DEF */
                PDP10_SIX6('C','A','S','E',' ',' ') | 4UL, /* CASE */
                PDP10_SIX6('B','E','G','I','N',' ') | 5UL, /* BEGIN */
                PDP10_SIX6('F','I',' ',' ',' ',' ') | 2UL, /* FI */
                PDP10_SIX6('D','O','N','E',' ',' ') | 4UL, /* DONE */
                PDP10_SIX6('E','S','A','C',' ',' ') | 4UL, /* ESAC */
                PDP10_SIX6('E','N','D',' ',' ',' ') | 3UL, /* END */
                PDP10_SIX6('A','N','D',' ',' ',' ') | 3UL, /* AND */
                PDP10_SIX6('D','O',' ',' ',' ',' ') | 2UL, /* DO */
                PDP10_SIX6('E','L','S','E',' ',' ') | 4UL, /* ELSE */
                PDP10_SIX6('I','N',' ',' ',' ',' ') | 2UL, /* IN */
                PDP10_SIX6('N','O','T',' ',' ',' ') | 3UL, /* NOT */
                PDP10_SIX6('O','R',' ',' ',' ',' ') | 2UL, /* OR */
                PDP10_SIX6('T','H','E','N',' ',' ') | 4UL, /* THEN */
                PDP10_SIX6('W','H','E','N',' ',' ') | 4UL, /* WHEN */
        };
        kword_t key;
        unsigned int i;

        if (type != DSH_T_WORD || len < 2U || len > 5U ||
            (first & 077UL) != 0UL)
                return 0U;
        key = first | len;
        for (i = 0U; i < sizeof(keys) / sizeof(keys[0]); ++i)
                if (keys[i] == key)
                        return i + 1U;
        return 0U;
}

unsigned int
dsh_record_kw(const kword_t *t)
{
        unsigned int len;

        len = DSH_RECORD_LEN(t);
        return len < 2U || len > 5U ? 0U : dsh_keyword(
            (int)((t[0] >> DSH_RECORD_TYPE_SHIFT) & 037UL), len, t[1]);
}

#ifndef DSH_NATIVE_S6
/* The length word remains directly consumable by counted SIXBIT readers.
 * Only nonzero mask lanes follow the text payload, in fixed lane order. */
unsigned int
dsh_record_pack(const struct dsh_token *v, kword_t *out)
{
        unsigned int n, i;
        kword_t flags, lane;

        n = 1U + (v->text.len + 5U) / 6U;
        flags = (kword_t)v->type << DSH_RECORD_TYPE_SHIFT;
        if (out != 0)
                (void)dsh_s6_pack(&v->text, out, n);
        for (i = 0U; i < 4U; ++i) {
                lane = i < 2U ? v->literal_mask.bits[i] : v->quote_mask.bits[i - 2U];
                if (lane != 0UL) {
                        flags |= 1UL << (DSH_RECORD_MASK_SHIFT + i);
                        if (out != 0)
                                out[n] = lane;
                        ++n;
                }
        }
        if (out != 0)
                out[0] |= flags;
        return n;
}

unsigned int
dsh_record_words(const kword_t *record)
{
        unsigned int n, flags;

        n = 1U + (DSH_RECORD_LEN(record) + 5U) / 6U;
        flags = (unsigned int)(record[0] >> DSH_RECORD_MASK_SHIFT);
        while (flags != 0U) {
                n += flags & 1U;
                flags >>= 1U;
        }
        return n;
}

unsigned int
dsh_record_copy(const kword_t *record, kword_t *dst)
{
        unsigned int i, n;

        n = dsh_record_words(record);
        if (dst != 0)
                for (i = 0U; i < n; ++i)
                        dst[i] = record[i];
        return n;
}

void
dsh_record_masks(const kword_t *record, struct dsh_mask masks[2])
{
        unsigned int n, i;
        kword_t flags;

        n = 1U + (DSH_RECORD_LEN(record) + 5U) / 6U;
        flags = record[0] >> DSH_RECORD_MASK_SHIFT;
        for (i = 0U; i < 4U; ++i) {
                masks[i / 2U].bits[i % 2U] =
                    (flags & 1UL) != 0UL ? record[n++] : 0UL;
                flags >>= 1U;
        }
}

/* Needed by both the resident script feeder and the parser overlay. */
void
dsh_token_clear(struct dsh_token *t)
{
        if (t == 0)
                return;
        t->type = DSH_T_EOF;
        dsh_s6_clear(&t->text);
        dsh_mask_clear(&t->literal_mask);
        dsh_mask_clear(&t->quote_mask);
}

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

/* The native implementation shares a pair of local byte pointers.
 * The portable implementation does not assume host struct layout. */
int
dsh_s6_append_words_v209(struct dsh_s6 *dst, unsigned int len, const kword_t *words)
{
        unsigned int i;

        if (dst == 0 || words == 0 || dst->len > DSH_S6_MAX_CHARS || len > 66U)
                return -1;
        for (i = 0U; i < len; ++i)
                if (dsh_s6_append(dst, (int)((words[i / 6U] >>
                    (30U - 6U * (i % 6U))) & 077UL) + 040) != 0)
                        return -1;
        return 0;
}

int
dsh_s6_append_s6(struct dsh_s6 *dst, const struct dsh_s6 *src)
{
        return src == 0 ? -1 : dsh_s6_append_words_v209(dst, src->len, src->words);
}

int
dsh_s6_append_record(struct dsh_s6 *dst, const kword_t *src)
{
        return src == 0 ? -1 : dsh_s6_append_words_v209(dst, DSH_RECORD_LEN(src), src + 1U);
}

int
dsh_record_get(const kword_t *record, unsigned int pos)
{
        if (record == 0 || pos >= DSH_S6_MAX_CHARS ||
            pos >= DSH_RECORD_LEN(record))
                return -1;
        return (int)((record[1U + pos / 6U] >>
            (30U - 6U * (pos % 6U))) & 077UL) + 040;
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

/* Counted comparison must not read absent words or compare tail padding. */
static int
dsh_s6_equal_words(const struct dsh_s6 *s, kword_t len,
    const kword_t *words)
{
        unsigned int n, i;

        if (s == 0 || s->len > DSH_S6_MAX_CHARS || s->len != len)
                return 0;
        n = s->len;
        for (i = 0U; n >= 6U; ++i, n -= 6U)
                if (s->words[i] != words[i])
                        return 0;
        if (n != 0U) {
                n = 36U - 6U * n;
                return (s->words[i] >> n) == (words[i] >> n);
        }
        return 1;
}

int
dsh_s6_equal(const struct dsh_s6 *a, const struct dsh_s6 *b)
{
        return b != 0 && dsh_s6_equal_words(a, b->len, b->words);
}

int
dsh_s6_equal_record(const struct dsh_s6 *s, const kword_t *record)
{
        return record != 0 && dsh_s6_equal_words(s, record[0], record + 1U);
}

#endif

int
dsh_s6_eq_text(const struct dsh_s6 *s, const char *text)
{
        unsigned int i;
        int ch;
        int want;

        if (s == 0 || text == 0)
                return 0;
        for (i = 0U; i < s->len; ++i) {
                ch = (unsigned char)*text++;
                if (ch == 0)
                        return 0;
                want = ch;
                if (want >= 'a' && want <= 'z')
                        want -= 'a' - 'A';
                if (dsh_s6_get(s, i) != want)
                        return 0;
        }
        return *text == 0;
}

#ifndef DSH_NATIVE_S6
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

#endif

int
dsh_s6_put(int fd, const struct dsh_s6 *s)
{
#ifndef DSH_NATIVE_OUTPUT_V200
        unsigned int i;
#endif

        if (s == 0 || s->len > DSH_S6_MAX_WORDS * 6U)
                return -1;
#ifdef DSH_NATIVE_OUTPUT_V200
        return u_put_s6(fd,(const kword_t *)s);
#else
        for (i = 0U; i < s->len; ++i)
                if (u_putc(fd, dsh_s6_get(s, i)) != 0)
                        return 1;
        return 0;
#endif
}

#ifndef DSH_NATIVE_S6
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

#endif

/* Both fixed strings and packed alias records expose raw SIXBIT words.
 * Callers bound the range to the source length; destination is disjoint. */
int
dsh_copy_range_v200(struct dsh_s6 *dst, const kword_t *words,
    unsigned int first, unsigned int last)
{
        if (first>last || last-first>DSH_S6_MAX_CHARS)
                return -1;
        dsh_s6_clear(dst);
        dst->len=last-first;
        u_s6_slice(dst->words,words,first,dst->len);
        return 0;
}

int
dsh_find_equal_v232(const kword_t *words,unsigned int len)
{
        return u_s6_find(words,len,0U,'='-040);
}

/* Both sides are bounded independently; callers bound the raw
 * source and select the first equals sign before calling. */
int
dsh_split_assignment_v232(const kword_t *words,unsigned int len,
    unsigned int eq,struct dsh_s6 *name,struct dsh_s6 *value)
{
        if(eq>=len) return -1;
        if(dsh_copy_range_v200(name,words,0U,eq) ||
            dsh_copy_range_v200(value,words,eq+1U,len)) return -1;
        return 0;
}


/* One counted SIXBIT record of six-bit class values. Reuse
 * the existing native record accessor; EOF is not a class. */
int
dsh_charclass_v234(int ch)
{
        static const kword_t classes[]={64UL,
            0000400000000UL,
            0030010110000UL,
            0000000004040UL,
            0404040404040UL,
            0404000020500UL,
            0060000202020UL,
            0202020202020UL,
            0202020202020UL,
            0202020202020UL,
            0202020202000UL,
            0000000200000UL};
        if(ch<32 || ch>95) return 0;
        return dsh_record_get(classes,(unsigned int)(ch-32))-32;
}

/* Best-effort terminal diagnostics: preserve the old write ordering
 * and always attempt CRLF, including after a failed text write. */
void
dsh_diag_line_v235(const char *s)
{
        (void)u_puts(2,s);
        (void)u_crlf(2);
}
