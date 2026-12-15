#include "volume_id.h"

/* All operations are bijections on 36 bits and preserve zero.
 * The multiply uses an odd constant; no wider native integer is needed.
 * This is a fixed permutation, not a cryptographic primitive.
 */
static unsigned long scramble(unsigned long x)
{
        x ^= x >> 17U;
        x = (x * 0325471563215UL) & VOLUME_ID_MASK;
        x ^= x >> 13U;
        return ((x << 11U) | (x >> 25U)) & VOLUME_ID_MASK;
}

int volume_id_generate(unsigned long slot, unsigned int site,
    unsigned long *id)
{
        unsigned long raw;

        if (!id || slot > VOLUME_ID_SLOT_MAX || site > 63U)
                return -1;
        raw = (slot << 6U) | site;
        if (raw == 0UL)
                return -1;
        *id = scramble(raw);
        return 0;
}
