/* One implementation for both packed character formats.
 * The first word may contain a prefix outside the edited suffix.
 * Subsequent words have a full payload mask.
 */
#define FULL (0777777777777UL >> PAD)
#define FIELD ((1UL << BITS) - 1UL)

/* Shared packed range erase: shift the suffix left by whole words and
 * at most one residual field shift. No scratch buffer, no repeated
 * single-character deletion. The source always lies at or above dst. */
int
ERASE_RANGE(kword_t *words, unsigned int *len, unsigned int pos,
    unsigned int count)
{
        unsigned int slot, n, room, shift, trim;
        kword_t *src, *last;
        kword_t suffix, old, moved;

        if (!words || !len || *len > 0777777UL || pos > *len ||
            count > *len - pos)
                return -1;
        if (!count)
                return 0;
        last = words + (*len - 1U) / SLOTS;
        slot = pos % SLOTS;
        words += pos / SLOTS;
        src = words + count / SLOTS;
        shift = (count % SLOTS) * BITS;
        n = (*len - pos - count) * BITS;
        room = (SLOTS - slot) * BITS;
        suffix = FULL >> (slot * BITS);
        for (;;) {
                old = *words >> PAD;
                moved = 0;
                if (n) {
                        moved = (*src >> PAD) << shift;
                        if (shift && src < last)
                                moved |= (src[1] >> PAD) >>
                                    (SLOTS * BITS - shift);
                }
                moved = (old ^ ((old ^ moved) & suffix)) & FULL;
                if (n < room) {
                        trim = room - n;
                        if (trim == SLOTS * BITS)
                                moved = 0;
                        else
                                moved = (moved >> trim) << trim;
                        *words = moved << PAD;
                        while (words < last)
                                *++words = 0;
                        break;
                }
                *words = moved << PAD;
                ++words;
                ++src;
                n -= room;
                room = SLOTS * BITS;
                suffix = FULL;
        }
        *len -= count;
        return 0;
}

/* Replace a raw character without changing length or moving a suffix. */
int
REPLACE(kword_t *words, unsigned int len, unsigned int pos, int code)
{
        unsigned int shift;
        kword_t mask;

        if (!words || len > 0777777UL || pos >= len ||
            code < 0 || code > (int)FIELD)
                return -1;
        shift = 36U - BITS * (pos % SLOTS + 1U);
        words += pos / SLOTS;
        mask = FIELD << shift;
        *words ^= (*words ^ ((kword_t)code << shift)) & mask;
        return 0;
}

/* Keep the established single-edit ABI. Both one-character and range
 * erasure use the same library primitive. Insertion retains the original
 * carry loop, optimized for one packed character. */
int
EDIT(kword_t *words, unsigned int *len, unsigned int capacity,
    unsigned int pos, int code)
{
        int n, room, slot, trim;
        kword_t suffix, old, moved, carry;

        if (words == 0 || len == 0 ||
            ((capacity | *len | pos) & ~0777777UL) != 0 ||
            *len > capacity || pos > *len)
                return -1;
        if (code < 0)
                return code == EDCORE_ERASE ?
                    ERASE_RANGE(words, len, pos, 1U) : -1;
        if (*len == capacity || code > (int)FIELD)
                return -1;
        n = (int)(*len - pos);
        slot = (int)pos;
        while (slot >= (int)SLOTS) {
                slot -= (int)SLOTS;
                ++words;
        }
        n *= (int)BITS;
        room = ((int)SLOTS - slot) * (int)BITS;
        suffix = FULL >> (slot * (int)BITS);
        for (;;) {
                old = *words >> PAD;
                carry = old & FIELD;
                moved = ((old & suffix) >> BITS) |
                    ((kword_t)code << (room - (int)BITS));
                code = (int)carry;
                moved = old ^ ((old ^ moved) & suffix);
                if (n < room) {
                        trim = room - n - (int)BITS;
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
        ++*len;
        return 0;
}
/* Move packed fields in chunks bounded by source and destination words.
 * Backward movement preserves an overlapping suffix during expansion. */
static void
packed_move(kword_t *dst, unsigned int d, const kword_t *src,
    unsigned int s, unsigned int n, int backward)
{
        unsigned int a, b, k, ds, ss;
        kword_t mask, value;

        while (n) {
                if (backward) {
                        a = (d + n - 1U) % SLOTS + 1U;
                        b = (s + n - 1U) % SLOTS + 1U;
                } else {
                        a = SLOTS - d % SLOTS;
                        b = SLOTS - s % SLOTS;
                }
                k = a < b ? a : b;
                if (k > n) k = n;
                if (backward) {
                        ds = d + n - k;
                        ss = s + n - k;
                } else {
                        ds = d;
                        ss = s;
                        d += k;
                        s += k;
                }
                mask = FULL >> ((SLOTS - k) * BITS);
                value = (src[ss / SLOTS] >>
                    (36U - (ss % SLOTS + k) * BITS)) & mask;
                a = 36U - (ds % SLOTS + k) * BITS;
                dst[ds / SLOTS] = (dst[ds / SLOTS] & ~(mask << a)) |
                    (value << a);
                n -= k;
        }
}

int
SPLICE(kword_t *words, unsigned int *len, unsigned int capacity,
    unsigned int pos, unsigned int count, const kword_t *src,
    unsigned int added)
{
        unsigned int old, end, i, tail;

        if (!words || !len || capacity > 0777777UL || *len > capacity ||
            pos > *len || count > *len - pos ||
            added > capacity - (*len - count) || (added && !src))
                return -1;
        old = *len;
        end = old - count + added;
        if (added != count)
                packed_move(words, pos + added, words, pos + count,
                    old - pos - count, added > count);
        if (added) packed_move(words, pos, src, 0U, added, 0);
        tail = end % SLOTS;
        if (tail) {
                i = end / SLOTS;
                words[i] &= (FULL << PAD) &
                    ((FULL << PAD) << ((SLOTS - tail) * BITS));
        }
        for (i = (end + SLOTS - 1U) / SLOTS;
            i < (old + SLOTS - 1U) / SLOTS; ++i) words[i] = 0;
        *len = end;
        return 0;
}

/* Optional one-change checkpoint, independent of input and rendering.
 * Both buffers are caller-owned, distinct and have the same capacity.
 * Only occupied words are copied. The group flag coalesces insertions
 * and a change operator with its replacement text. */
void
UNDO_SAVE(struct edcore_undo *undo,const kword_t *words,
    unsigned int len,unsigned int cursor,int group)
{
        unsigned int i,n;

        if (!undo || undo->state==2) return;
        n=(len+SLOTS-1U)/SLOTS;
        for(i=0U;i<n;++i) undo->words[i]=words[i];
        undo->len=len;
        undo->cursor=cursor;
        undo->state=group?2:1;
}

int
UNDO_RESTORE(struct edcore_undo *undo,kword_t *words,unsigned int *len)
{
        unsigned int i,n;

        if(!undo || !undo->state) return -1;
        n=(undo->len+SLOTS-1U)/SLOTS;
        for(i=0U;i<n;++i) words[i]=undo->words[i];
        n=(*len+SLOTS-1U)/SLOTS;
        for(;i<n;++i) words[i]=0UL;
        *len=undo->len;
        undo->state=0;
        return 0;
}
#undef FULL
#undef FIELD
