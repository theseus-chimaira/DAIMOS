/** @file s6-getflags.c
 * @brief Scan packed command option words into a caller-selected flag mask.
 */
#include "s6-getflags.h"

/** @brief Scan leading option words into a flag mask; return the first operand index or -1 for invalid flags. */
int
u_s6_getflags(int argc, kword_t **argv, kword_t alphabet,
    unsigned int *flags)
{
        const kword_t *p;
        kword_t word, letters;
        int i, n, left, digit;
        unsigned int bit;

        *flags = 0U;
        for (i = 1; i < argc; ++i) {
                p = argv[i];
                n = (int)(*p++ & 0777777UL);
                if (n < 2)
                        break;
                word = *p++;
                if (((word >> 30U) & 077UL) != '-' - 040)
                        break;
                if (n == 2 && ((word >> 24U) & 077UL) == '-' - 040)
                        return i + 1;
                word <<= 6U;
                left = 5;
                do {
                        digit = (int)((word >> 30U) & 077UL);
                        if (digit == 0)
                                return -1;
                        letters = alphabet;
                        bit = 1U;
                        while ((int)((letters >> 30U) & 077UL) != digit) {
                                bit <<= 1U;
                                if (bit == 64U)
                                        return -1;
                                letters <<= 6U;
                        }
                        *flags |= bit;
                        if (--left == 0) {
                                if (n > 2)
                                        word = *p++;
                                left = 6;
                        } else
                                word <<= 6U;
                } while (--n > 1);
        }
        return i;
}
