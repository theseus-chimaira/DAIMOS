#include "regsix-internal.h"

/* There is a word boundary only when the two adjacent digits differ
 * in word membership. The subject edges have nonword membership. */
int regsix_boundary(const kword_t *text,unsigned int pos,unsigned int len,
    unsigned int op)
{
    unsigned int digit;
    int before=0,after=0;
    if (pos) {
        digit=RX_DIGIT(text,pos-1U);
        before=RX_WORD(digit);
    }
    if (pos<len) {
        digit=RX_DIGIT(text,pos);
        after=RX_WORD(digit);
    }
    return op==RX_BOW ? !before && after : before && !after;
}
