#ifndef U_STREAM_WORDS_V20261212_3_H
#define U_STREAM_WORDS_V20261212_3_H
#include "u.h"

/* Return the number of equal leading words, at most n (n >= 0).
 * No allocation or access beyond that prefix. */
int u_word_equal_prefix_v1(const kword_t *a, const kword_t *b, int n);

/* Full unsigned 36-bit decimal, counted SIXBIT input. Same success and
 * overflow semantics as the general bounded parser. */
int u_s6_decimal36_v1(const kword_t *s, kword_t *value);
#endif
