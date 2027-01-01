/* Expand a replacement using the capture offsets from REGSiX. */
#include "regsix-internal.h"

int
regsix_expand(kword_t *dst, unsigned int capacity,
    const kword_t *tpl, unsigned int count, const kword_t *text,
    unsigned int len, const struct regsix_match *match, unsigned int groups)
{
    unsigned int i, n, digit, group, first, length, shift;

    if ((!dst && capacity) || (!tpl && count) || (!text && len) ||
        !match || groups>REGSIX_MAX_CAPTURES ||
        capacity>0777777U || count>0777777U || len>0777777U)
        return REGSIX_BADPAT;
    n=0;
    for (i=0;i<count;++i) {
        digit=RX_DIGIT(tpl,i);
        group=groups+1U;
        if (digit==074U) {
            if (++i==count) return REGSIX_BADPAT;
            digit=RX_DIGIT(tpl,i);
            if (digit>=021U && digit<=031U) {
                group=digit-020U;
                if (group>groups) return REGSIX_BADPAT;
            }
        } else if (digit==006U) group=0;
        if (group<=groups) {
            if (match[group].start<0) continue;
            first=(unsigned int)match[group].start;
            if (match[group].end<match[group].start ||
                (unsigned int)match[group].end>len) return REGSIX_BADPAT;
            length=(unsigned int)match[group].end-first;
        } else {
            first=0;
            length=1;
        }
        if (length>capacity-n) return REGSIX_SPACE;
        while (length--) {
            if (group<=groups) { digit=RX_DIGIT(text,first); ++first; }
            shift=30U-6U*(n%6U);
            if (shift==30U) dst[n/6U]=0;
            dst[n/6U]|=(kword_t)digit<<shift;
            ++n;
        }
    }
    return (int)n;
}
