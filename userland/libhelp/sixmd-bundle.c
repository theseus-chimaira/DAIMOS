/** @file sixmd-bundle.c
 * @brief Search a sorted SIXMD completion-descriptor bundle without loading its entire index.
 */
#include "sixmd-bundle.h"
#include "dsys.h"

/** @brief Binary-search a validated bundle key; read and validate the bounded descriptor, returning its word count or zero. */
unsigned int
sixmd_bundle_find(int fd, const unsigned long *key, unsigned long *words)
{
        unsigned long size, header, entry[SCB_ENTRY_WORDS], first, off;
        unsigned int lo = 0U, hi, mid, i, n;
        int cmp;

        size = dsys_seek(fd,0UL,SYS_SEEK_END);
        if (!size || size > SCB_FILE_MAX ||
            dsys_seek(fd,0UL,SYS_SEEK_SET) != 0UL ||
            dsys_read_words(fd,&header,1U) != 1)
                return 0;
        if ((header >> 18) != SCB_MAGIC ||
            ((header >> 14) & 017UL) != SCB_VERSION)
                return 0;
        hi = (unsigned int)(header & SCB_COUNT_MASK);
        first = 1UL + (unsigned long)hi * SCB_ENTRY_WORDS;
        if (first > size) return 0;
        while (lo < hi) {
                mid = lo + (hi - lo) / 2U;
                off = 1UL + (unsigned long)mid * SCB_ENTRY_WORDS;
                if (dsys_seek(fd,off,SYS_SEEK_SET) != off ||
                    dsys_read_words(fd,entry,SCB_ENTRY_WORDS) !=
                    SCB_ENTRY_WORDS) return 0;
                cmp = 0;
                for (i = 0U; i < SCB_NAME_WORDS; ++i) {
                        if (entry[i] != key[i]) {
                                cmp = entry[i] < key[i] ? -1 : 1;
                                break;
                        }
                }
                if (cmp < 0) lo = mid + 1U;
                else if (cmp > 0) hi = mid;
                else {
                        off = entry[4] & SCB_FILE_MAX;
                        n = (unsigned int)(entry[4] >> 18);
                        if (!n || n > SCD_MAX_WORDS || off < first ||
                            off > size || n > size - off ||
                            dsys_seek(fd,off,SYS_SEEK_SET) != off ||
                            dsys_read_words(fd,words,n) != (int)n ||
                            !sixmd_desc_validate(words,n)) return 0;
                        return n;
                }
        }
        return 0;
}
