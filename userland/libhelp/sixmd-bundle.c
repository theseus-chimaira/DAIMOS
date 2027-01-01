/** @file sixmd-bundle.c
 * @brief Search a sorted SIXMD completion-descriptor bundle without loading its entire index.
 */
#include "sixmd-bundle.h"
#include "dsys.h"

/** @brief Binary-search a validated bundle key; read and validate the bounded descriptor, returning its word count or zero. */
unsigned int
sixmd_bundle_find(int fd, const unsigned long *key, unsigned long *words)
{
        unsigned long entry[SCB_ENTRY_WORDS], off;
        long size;
        long bounds;
        unsigned long range;
        int hi, mid, i;
        unsigned long half;
        int n;

        size = (long)dsys_seek(fd,0UL,SYS_SEEK_END);
        if (size < 0 || size > (long)SCB_FILE_MAX ||
            dsys_seek(fd,0UL,SYS_SEEK_SET) != 0UL ||
            dsys_read_words(fd,entry,1U) != 1)
                return 0;
        if ((entry[0] >> 14) != (SCB_HEADER(0U) >> 14))
                return 0;
        hi = (int)(entry[0] & SCB_COUNT_MASK);
        if (hi * (int)SCB_ENTRY_WORDS >= size) return 0;
        /* Both file boundaries fit in a halfword; the index occupies
         * fewer than 17 bits, so signed comparisons remain valid. */
        bounds = ((unsigned long)(hi * (int)SCB_ENTRY_WORDS) << 18) |
            (unsigned long)size;
        /* Pack the first remaining index (left half) and remaining count
         * (right half). Both are bounded by the 14-bit entry count.
         * Keep the key borrowed until a match: it may alias words. */
        range = (unsigned long)hi;
next_entry:
        while (range & SCB_COUNT_MASK) {
                half = (range & SCB_COUNT_MASK) >> 1;
                mid = (int)((range >> 18) + half);
                off = (unsigned long)(1 + mid * (int)SCB_ENTRY_WORDS);
                if (dsys_seek(fd,off,SYS_SEEK_SET) != off ||
                    dsys_read_words(fd,entry,SCB_ENTRY_WORDS) !=
                    SCB_ENTRY_WORDS) return 0;
                for (i = 0; i < (int)SCB_NAME_WORDS; ++i) {
                        if (entry[i] == key[i])
                                continue;
                        if (entry[i] < key[i])
                                /* Advance the first index and reduce count.
                                 * The skipped entries cannot exceed count. */
                                range += ((half + 1) << 18) - (half + 1);
                        else
                                range = (range & ~SCB_COUNT_MASK) |
                                    half;
                        goto next_entry;
                }
                off = entry[SCB_NAME_WORDS] & SCB_FILE_MAX;
                n = (int)(entry[SCB_NAME_WORDS] >> 18);
                if (!n || n > (int)SCD_MAX_WORDS ||
                    (long)off <= (bounds >> 18) ||
                    (long)off + n > (long)(bounds & SCB_FILE_MAX) ||
                    dsys_seek(fd,off,SYS_SEEK_SET) != off ||
                    dsys_read_words(fd,words,n) != (int)n ||
                    !sixmd_desc_validate(words,n)) return 0;
                return n;
        }
        return 0;
}
