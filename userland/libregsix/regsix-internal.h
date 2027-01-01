#ifndef DAIMOS_REGSIX_INTERNAL_H
#define DAIMOS_REGSIX_INTERNAL_H
#include "regsix.h"

/* One 36-bit instruction: 6 opcode bits, two 15-bit operands.
 * A and B are branch targets for SPLIT; A is the target for JMP.
 * CHAR uses B for the raw SIXBIT digit. CLASS has two inline mask
 * words and falls through past them. All other atoms fall through. */
#define RX_CHAR  1U
#define RX_ANY   2U
#define RX_CLASS 3U
#define RX_BOL   4U
#define RX_EOL   5U
#define RX_SPLIT 6U
#define RX_JMP   7U
#define RX_MATCH 8U
#define RX_OPEN  9U
#define RX_CLOSE 10U
#define RX_BOW  11U
#define RX_EOW  12U
#define RX_LIMIT REGSIX_MAX_PROGRAM_WORDS
#define RX_WORD_MASK 0777777777777UL
#define RX_INS(op,a,b) (((kword_t)(op)<<30) | ((kword_t)(a)<<15) | (b))
#define RX_OP(w) ((unsigned int)((w)>>30))
#define RX_A(w) ((unsigned int)(((w)>>15)&RX_LIMIT))
#define RX_B(w) ((unsigned int)((w)&RX_LIMIT))
#define RX_BIT(n) (1UL<<((n)%36U))
/* All callers validate offsets before reaching this raw packed reader. */
#if defined(__PDP10__) || defined(__COMPILER_KCC__)
extern unsigned int u_s6_digit(const kword_t *, unsigned int);
#define RX_DIGIT(p,i) u_s6_digit(p,i)
#else
#define RX_DIGIT(p,i) ((unsigned int)(((p)[(i)/6U]>>(30U-6U*((i)%6U)))&077UL))
#endif
/* Native SIXBIT word characters: uppercase letters, digits, underscore. */
#define RX_WORD(c) (((c)>=('A'-040) && (c)<=('Z'-040)) || \
                    ((c)>=('0'-040) && (c)<=('9'-040)) || (c)==('_'-040))
/* Call the common predicate only for word-boundary opcodes. */
extern int regsix_boundary(const kword_t *, unsigned int, unsigned int, unsigned int);
#define RX_BOUNDARY(op,text,pos,len) \
    (((op)==RX_BOW || (op)==RX_EOW) && regsix_boundary(text,pos,len,op))
#endif
