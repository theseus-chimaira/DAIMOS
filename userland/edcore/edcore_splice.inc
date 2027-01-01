/* Optional bulk range splice for packed SIXBIT and ASCII records. */
#define FULL (0777777777777UL >> PAD)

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

#undef FULL
