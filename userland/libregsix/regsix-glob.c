#include "regsix-internal.h"

/* Portable host implementation of the native regsix-glob.s contract. */

/* A greedy wildcard matcher needs only the most recent star's two
 * retry coordinates; earlier stars never need to be reconsidered.
 * Keep them in opposite halfwords, with zero meaning no active star.
 * There is no compiled program, recursion or allocated workspace. */
int regsix_glob(const kword_t *text, int len,
    const kword_t *pattern, const kword_t *quote,
    int first, int last)
{
    int vi=0, pi=first;
    unsigned int pc;
    kword_t retry=0;

    if ((!text && len) || (!pattern && last) || first>last ||
        len<0 || first<0 || len>0777777 || last>0777777) return 0;
    for (;;) {
        if (pi<last) {
            pc=RX_DIGIT(pattern,pi);
            if ((pc=='*'-040 || pc=='?'-040) &&
                (!quote || !(quote[(unsigned int)pi>>5] & (1UL<<(pi&31))))) {
                if (pc=='*'-040) {
                    ++pi;
                    retry=((kword_t)pi<<18U)|vi;
                    continue;
                }
                if (vi>=len) return 0;
            } else {
                if (vi>=len) return 0;
                if (pc!=RX_DIGIT(text,vi)) goto retry_match;
            }
            ++pi; ++vi;
            continue;
        }
        /* A final active star absorbs the remaining subject. */
        if ((retry && (int)(retry>>18U)==last) || vi>=len) return 1;
retry_match:
        if (!retry || (int)(retry&0777777U)>=len) return 0;
        ++retry;
        pi=(int)(retry>>18U);
        vi=(int)(retry&0777777U);
    }
}
