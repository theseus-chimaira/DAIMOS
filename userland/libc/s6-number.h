#ifndef DAIMOS_S6_NUMBER_H
#define DAIMOS_S6_NUMBER_H

#include "u.h"

/* Counted SIXBIT unsigned number, with a caller-selected full-word bound.
 * Header implementation retains constant-radix/bound specialization in
 * the small native tools. Return 1 on invalid digits or overflow. */
static int
u_s6_number_view(const kword_t *s, unsigned int len, unsigned int radix, kword_t max,
    kword_t *value, unsigned int first)
{
        unsigned int i, d;
        kword_t n;

        if (len <= first)
                return 1;
        n = 0;
        for (i = first; i < len; ++i) {
                d = (unsigned int)((s[i / 6U] >>
                    (30U - i % 6U * 6U)) & 077UL);
                if (d < 020U || d >= 020U + radix)
                        return 1;
                d -= 020U;
                if ((kword_t)d > max || n > (max - d) / radix)
                        return 1;
                n = n * radix + d;
        }
        *value = n;
        return 0;
}

static int
u_s6_number(const kword_t *s, unsigned int radix, kword_t max,
    kword_t *value, unsigned int first)
{
        return u_s6_number_view(s + 1U, (unsigned int)(s[0] & 0777777UL),
            radix, max, value, first);
}

#endif
