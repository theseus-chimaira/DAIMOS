/* Portable reference for the native packed SIXBIT truncation leaf. */
#include "u.h"

void
u_s6_truncate_v297(kword_t *counted, unsigned int len,
    unsigned int capacity)
{
        unsigned int i = len / 6U;
        unsigned int rem = len % 6U;
        unsigned int shift;

        counted[0] = len;
        if (rem != 0U) {
                shift = (6U - rem) * 6U;
                counted[i + 1U] = (counted[i + 1U] >> shift) << shift;
                ++i;
        }
        while (i < capacity)
                counted[++i] = 0;
}
