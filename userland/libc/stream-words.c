/** @file stream-words.c
 * @brief Provide portable word-stream and packed numeric reference helpers.
 */
#include "stream-words.h"
#include "s6-number.h"

/* Portable reference for the PDP-6 library members. */
int
u_word_equal_prefix(const kword_t *a, const kword_t *b, int n)
{
        int i;
        for (i = 0; i < n && a[i] == b[i]; ++i)
                ;
        return i;
}

/** @brief Parse a counted decimal string with the full unsigned 36-bit limit. */
int
u_s6_decimal36(const kword_t *s, kword_t *value)
{
        return u_s6_number(s, 10U, 0777777777777UL, value, 0U);
}
