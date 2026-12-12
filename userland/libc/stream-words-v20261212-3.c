#include "stream-words-v20261212-3.h"
#include "s6-number-v20261212-1.h"

/* Portable reference for the PDP-6 library members. */
int
u_word_equal_prefix_v1(const kword_t *a, const kword_t *b, int n)
{
        int i;
        for (i = 0; i < n && a[i] == b[i]; ++i)
                ;
        return i;
}

int
u_s6_decimal36_v1(const kword_t *s, kword_t *value)
{
        return u_s6_number_v1(s, 10U, 0777777777777UL, value, 0U);
}
