/* One implementation for both packed character formats.
 * The first word may contain a prefix outside the edited suffix.
 * Subsequent words have a full payload mask.
 */
#define FULL (0777777777777UL >> PAD)
#define FIELD ((1UL << BITS) - 1UL)

int
EDIT(kword_t *words, unsigned int *len, unsigned int capacity,
    unsigned int pos, int code)
{
        int n, room, slot, insert, trim;
        kword_t suffix, old, moved, carry;

        /* Bound all counts before using signed native arithmetic. */
        if (words == 0 || len == 0 ||
            ((capacity | *len | pos) & ~0777777UL) != 0 ||
            (int)*len > (int)capacity || (int)pos > (int)*len)
                return -1;
        insert = code >= 0;
        n = (int)(*len - pos);
        if (insert) {
                if (*len == capacity || code > (int)FIELD)
                        return -1;
        } else {
                if (code != EDCORE_ERASE || n == 0)
                        return -1;
                --n;
        }
        slot = (int)pos;
        while (slot >= (int)SLOTS) {
                slot -= (int)SLOTS;
                ++words;
        }
        /* n counts the bits after the insertion point or deleted code.
         * room counts the available payload bits in the current suffix.
         */
        n *= (int)BITS;
        room = ((int)SLOTS - slot) * (int)BITS;
        suffix = FULL >> (slot * (int)BITS);
        for (;;) {
                old = *words >> PAD;
                if (insert) {
                        carry = old & FIELD;
                        moved = ((old & suffix) >> BITS) |
                            ((kword_t)code << (room - (int)BITS));
                        code = (int)carry;
                } else {
                        moved = old << BITS;
                        if (n >= room)
                                moved |= (words[1] >>
                                    (36U - BITS)) & FIELD;
                }
                /* Masked replacement preserves the unaffected prefix. */
                moved = old ^ ((old ^ moved) & suffix);
                if (n < room) {
                        trim = room - n;
                        if (insert)
                                trim -= (int)BITS;
                        /* Clear stale padding without a full-word shift. */
                        if (trim + (int)PAD == 36)
                                moved = 0;
                        else
                                moved = (moved >> trim) << trim;
                        *words = moved << PAD;
                        break;
                }
                *words = moved << PAD;
                ++words;
                n -= room;
                room = (int)(SLOTS * BITS);
                suffix = FULL;
        }
        *len += insert ? 1U : (unsigned int)-1;
        return 0;
}
#undef FULL
#undef FIELD
