/** @file volume_id_text.c
 * @brief Encode and decode checked textual representations of 36-bit volume identifiers.
 */
#include "volume_id.h"

static const char alphabet[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";

/* CRC-4: x^4 + x + 1, initial zero, MSB first, no final XOR.
 * Process only the 36 payload bits, then append the remainder.
 */
static unsigned int crc4(unsigned long id)
{
        unsigned int crc, i, feedback;

        crc = 0U;
        for (i = 36U; i != 0U; --i) {
                feedback = ((crc >> 3U) ^ (unsigned int)(id >> 35U)) & 1U;
                crc = ((crc << 1U) & 017U) ^ (feedback ? 3U : 0U);
                id = (id << 1U) & VOLUME_ID_MASK;
        }
        return crc;
}

/** @brief Encode a nonzero identifier as eight symbols with a separator and four-bit checksum. */
int volume_id_encode(unsigned long id, char text[VOLUME_ID_TEXT_SIZE])
{
        unsigned int i, n, digit;

        if (!text || id == 0UL || (id & ~VOLUME_ID_MASK) != 0UL)
                return -1;
        digit = (unsigned int)(((id & 1UL) << 4U) | crc4(id));
        text[8] = alphabet[digit];
        text[9] = 0;
        id >>= 1U;
        n = 8U;
        for (i = 7U; i != 0U; --i) {
                --n;
                if (n == 4U)
                        text[n--] = '-';
                text[n] = alphabet[(unsigned int)(id & 037UL)];
                id >>= 5U;
        }
        return 0;
}

/** @brief Map an accepted alphabet character to its encoded digit or return an invalid indication. */
static int digit_value(char c)
{
        unsigned int i;

        for (i = 0U; i < 32U; ++i)
                if (alphabet[i] == c)
                        return (int)i;
        return -1;
}

/** @brief Decode a checked identifier with optional separator; reject bad alphabet, checksum or zero identifier. */
int volume_id_decode(const char *text, unsigned long *id)
{
        unsigned long value;
        unsigned int i;
        int digit;

        if (!text || !id)
                return -1;
        value = 0UL;
        for (i = 0U; i < 7U; ++i) {
                if (i == 4U && *text == '-')
                        ++text;
                digit = digit_value(*text++);
                if (digit < 0)
                        return -1;
                value = (value << 5U) | (unsigned int)digit;
        }
        digit = digit_value(*text++);
        if (digit < 0 || *text != 0)
                return -1;
        value = (value << 1U) | ((unsigned int)digit >> 4U);
        if (value == 0UL || crc4(value) != ((unsigned int)digit & 017U))
                return -1;
        *id = value;
        return 0;
}
