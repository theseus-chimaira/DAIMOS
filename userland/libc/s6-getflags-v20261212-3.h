#ifndef U_S6_GETFLAGS_V20261212_3_H
#define U_S6_GETFLAGS_V20261212_3_H
#include "u.h"

/* Packed option alphabet, at most six letters, space-padded. Bit i of
 * flags corresponds to letter i. Flag-only commands need neither the
 * general getopt argument descriptor nor a cursor across calls. Return
 * first operand index, or -1 for an unknown option. Preserve flags
 * recognized before an error (for silent diagnostic policy). */
int u_s6_getflags_v1(int argc, kword_t **argv, kword_t alphabet,
    unsigned int *flags);

#define U_S6_IS_DASH_V1(s) (((s)[0] & 0777777UL) == 1UL && \
    (((s)[1] >> 30U) & 077UL) == ('-' - 040))
#endif
