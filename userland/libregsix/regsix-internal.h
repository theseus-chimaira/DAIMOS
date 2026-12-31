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
#define RX_LIMIT 077777U
#define RX_WORD_MASK 0777777777777UL
#define RX_INS(op,a,b) (((kword_t)(op)<<30) | ((kword_t)(a)<<15) | (b))
#define RX_OP(w) ((unsigned int)((w)>>30))
#define RX_A(w) ((unsigned int)(((w)>>15)&RX_LIMIT))
#define RX_B(w) ((unsigned int)((w)&RX_LIMIT))
#define RX_BIT(n) (1UL<<((n)%36U))
#define RX_DIGIT(p,i) ((unsigned int)(((p)[(i)/6U]>>(30U-6U*((i)%6U)))&077UL))
#endif
