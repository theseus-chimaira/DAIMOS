/** @file sixmd-bundle.c
 * @brief Search a sorted SIXMD completion-descriptor bundle without loading its entire index.
 */
#include "sixmd-bundle.h"
#include "dsys.h"

/** @brief Binary-search a validated bundle key; read and validate the bounded descriptor, returning its word count or zero. */
unsigned int
sixmd_bundle_find(int fd, const unsigned long *key, unsigned long *words)
{
        unsigned long header, entry[SCB_ENTRY_WORDS], off;
        long size;
        int lo = 0, hi, mid, i;
        unsigned int n;
        int cmp;

        size = (long)dsys_seek(fd,0UL,SYS_SEEK_END);
        if (size <= 0 || size > (long)SCB_FILE_MAX ||
            dsys_seek(fd,0UL,SYS_SEEK_SET) != 0UL ||
            dsys_read_words(fd,&header,1U) != 1)
                return 0;
        if ((header >> 14) != (SCB_HEADER(0U) >> 14))
                return 0;
        hi = (int)(header & SCB_COUNT_MASK);
        if (hi * (int)SCB_ENTRY_WORDS >= size) return 0;
        /* The 14-bit count bounds both the midpoint sum and index offset. */
        while (lo < hi) {
                mid = (hi + lo) >> 1;
                off = 1UL + (unsigned long)mid * SCB_ENTRY_WORDS;
                if (dsys_seek(fd,off,SYS_SEEK_SET) != off ||
                    dsys_read_words(fd,entry,SCB_ENTRY_WORDS) !=
                    SCB_ENTRY_WORDS) return 0;
                cmp = 0;
                for (i = 0; i < (int)SCB_NAME_WORDS; ++i) {
                        if (entry[i] != key[i]) {
                                cmp = entry[i] < key[i] ? -1 : 1;
                                break;
                        }
                }
                if (cmp < 0) lo = mid + 1;
                else if (cmp > 0) hi = mid;
                else {
                        off = entry[SCB_NAME_WORDS] & SCB_FILE_MAX;
                        n = (unsigned int)(entry[SCB_NAME_WORDS] >> 18);
                        if (!n || n > SCD_MAX_WORDS ||
                            off <= (header & SCB_COUNT_MASK) * SCB_ENTRY_WORDS ||
                            (long)(off + n) > size ||
                            dsys_seek(fd,off,SYS_SEEK_SET) != off ||
                            dsys_read_words(fd,words,n) != (int)n ||
                            !sixmd_desc_validate(words,n)) return 0;
                        return n;
                }
        }
        return 0;
}
