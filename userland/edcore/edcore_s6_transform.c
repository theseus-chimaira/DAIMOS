/** @file edcore_s6_transform.c
 * @brief Optional bulk SIXBIT splice and template expansion.
 * Keep these out of interactive editors that only need single edits.
 */
#include "edcore.h"
#define BITS 6U
#define SLOTS 6U
#define PAD 0U
#define SPLICE edcore_s6_splice
#include "edcore_splice.inc"

/* Extract one raw SIXBIT digit from packed storage. */
static unsigned int
expand_digit(const kword_t *p, unsigned int i)
{
        return (unsigned int)((p[i/6U] >> (30U-6U*(i%6U))) & 077UL);
}

int
edcore_s6_expand(kword_t *dst, unsigned int capacity,
    const kword_t *tpl, unsigned int count, const kword_t *text,
    const int *ranges, unsigned int groups)
{
        unsigned int i, j, n, digit, group, first, length;

        n = 0;
        for (i = 0; i < count; ++i) {
                digit = expand_digit(tpl,i);
                group = groups + 1U;
                if (digit == 074U) {
                        if (++i == count) return -1;
                        digit = expand_digit(tpl,i);
                        if (digit >= 021U && digit <= 031U) {
                                group = digit - 020U;
                                if (group > groups) return -1;
                        }
                } else if (digit == 006U) group = 0;
                if (group <= groups) {
                        if (ranges[2U*group] < 0) continue;
                        first = (unsigned int)ranges[2U*group];
                        length = (unsigned int)ranges[2U*group+1U]-first;
                        if (length > capacity-n) return -1;
                        for (j = 0; j < length; ++j)
                                if (edcore_s6_replace(dst,capacity,n++,
                                    expand_digit(text,first+j))) return -1;
                        continue;
                }
                if (n == capacity) return -1;
                if (edcore_s6_replace(dst,capacity,n++,digit)) return -1;
        }
        return (int)n;
}
