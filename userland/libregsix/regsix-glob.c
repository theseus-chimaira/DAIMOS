#include "regsix-internal.h"

/* Whole-string wildcard matcher, independent of the regex compiler. */
#define UNQUOTED(q,i) (!(q) || !((q)[(unsigned int)(i)>>5] & (1UL<<((i)&31))))

/* Return the offset following a valid class, negated for mismatch;
 * zero means the opening bracket is literal (unterminated class).
 * A leading ! negates; ] is literal as the first class member.
 * Ranges use the native SIXBIT ordering. */
static int
glob_class(const kword_t *pat,const kword_t *quote,int i,int last,
    unsigned int digit)
{
    unsigned int a,b;
    int neg=0, matched=0, first=1;

    ++i;
    if(i<last && UNQUOTED(quote,i) && RX_DIGIT(pat,i)=='!'-040) {
        neg=1;
        ++i;
    }
    while(i<last) {
        a=RX_DIGIT(pat,i);
        if(!first && a==']'-040 && UNQUOTED(quote,i))
            return (matched!=neg)?i+1:-(i+1);
        first=0;
        ++i;
        if(i+1<last && RX_DIGIT(pat,i)=='-'-040 &&
            UNQUOTED(quote,i) &&
            (RX_DIGIT(pat,i+1)!=']'-040 || !UNQUOTED(quote,i+1))) {
            b=RX_DIGIT(pat,i+1);
            if(a<=digit && digit<=b) matched=1;
            i+=2;
        } else if(a==digit) matched=1;
    }
    return 0;
}

/* A greedy wildcard matcher needs only the most recent star's two
 * retry coordinates; earlier stars never need to be reconsidered.
 * Keep them in opposite halfwords, with zero meaning no active star.
 * There is no compiled program, recursion or allocated workspace. */
int regsix_glob(const kword_t *text, int len,
    const kword_t *pattern, const kword_t *quote,
    int first, int last)
{
    int vi=0, pi=first, next;
    unsigned int pc;
    kword_t retry=0;

    if ((!text && len) || (!pattern && last) || first>last ||
        len<0 || first<0 || len>0777777 || last>0777777) return 0;
    for (;;) {
        if (pi<last) {
            pc=RX_DIGIT(pattern,pi);
            if (UNQUOTED(quote,pi) && (pc=='*'-040 || pc=='?'-040)) {
                if (pc=='*'-040) {
                    ++pi;
                    retry=((kword_t)pi<<18U)|vi;
                    continue;
                }
                if (vi>=len) return 0;
            } else {
                if (vi>=len) return 0;
                if (pc=='['-040 && UNQUOTED(quote,pi)) {
                    next=glob_class(pattern,quote,pi,last,RX_DIGIT(text,vi));
                    if(next<0) goto retry_match;
                    if(next) {
                        pi=next;
                        ++vi;
                        continue;
                    }
                }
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
