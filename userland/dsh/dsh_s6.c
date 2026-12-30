/*
 * Portable SIXBIT shell helpers for keyword lookup, output, slicing,
 * assignments and character classification.
 */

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

        if (type != DSH_T_WORD ||
            (first & 077UL) != 0UL)
                return 0U;
        key = first | len;
        for (i = 0U; i < sizeof(keys) / sizeof(keys[0]); ++i)
                if (keys[i] == key)
                        return i + 1U;
        return 0U;
}

/*
 * Classify a two-to-five-character packed token as a keyword, returning
 * zero otherwise.
 */
unsigned int
dsh_record_kw(const kword_t *t)
{
        unsigned int len;

        len = DSH_RECORD_LEN(t);
        return len < 2U || len > 5U ? 0U : dsh_keyword(
            (int)((t[0] >> DSH_RECORD_TYPE_SHIFT) & 037UL), len, t[1]);
}



/*
 * Output a bounded counted SIXBIT word through the selected native or
 * portable text path.
 */
int
dsh_s6_put(int fd, const struct dsh_s6 *s)
{
#ifndef DSH_NATIVE_OUTPUT
        unsigned int i;
#endif

        if (s == 0 || s->len > DSH_S6_MAX_WORDS * 6U)
                return -1;
#ifdef DSH_NATIVE_OUTPUT
        return u_put_s6(fd,(const kword_t *)s);
#else
        for (i = 0U; i < s->len; ++i)
                if (u_putc(fd, dsh_s6_get(s, i)) != 0)
                        return 1;
        return 0;
#endif
}


/* Both fixed strings and packed alias records expose raw SIXBIT words.
 * Callers bound the range to the source length; destination is disjoint. */
int
dsh_copy_range(struct dsh_s6 *dst, const kword_t *words,
    unsigned int first, unsigned int last)
{
        if (first>last || last-first>DSH_S6_MAX_CHARS)
                return -1;
        dsh_s6_clear(dst);
        dst->len=last-first;
        u_s6_slice(dst->words,words,first,dst->len);
        return 0;
}

/*
 * Find the first equals sign in a packed SIXBIT range using the shared
 * search helper.
 */
int
dsh_find_equal(const kword_t *words,unsigned int len)
{
        return u_s6_find(words,len,0U,'='-040);
}

/* Both sides are bounded independently; callers bound the raw
 * source and select the first equals sign before calling. */
int
dsh_split_assignment(const kword_t *words,unsigned int len,
    unsigned int eq,struct dsh_s6 *name,struct dsh_s6 *value)
{
        if(eq>=len) return -1;
        if(dsh_copy_range(name,words,0U,eq) ||
            dsh_copy_range(value,words,eq+1U,len)) return -1;
        return 0;
}


/* One counted SIXBIT record of six-bit class values. Reuse
 * the existing native record accessor; EOF is not a class. */
int
dsh_charclass(int ch)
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
dsh_diag_line(const char *s)
{
        (void)u_puts(2,s);
        (void)u_crlf(2);
}

/* Append an unsigned decimal value to a bounded SIXBIT output word. */
int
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
