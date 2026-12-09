#include "sixmd-bundle-v192.h"
#include "dsys.h"

unsigned int
sixmd_bundle_find_v192(int fd, const unsigned long *key, unsigned long *words)
{
        unsigned long size, header, entry[SCB_ENTRY_WORDS_V192], first, off;
        unsigned int lo = 0U, hi, mid, i, n;
        int cmp;

        size = dsys_seek(fd,0UL,SYS_SEEK_END);
        if (!size || size > SCB_FILE_MAX_V192 ||
            dsys_seek(fd,0UL,SYS_SEEK_SET) != 0UL ||
            dsys_read_words(fd,&header,1U) != 1)
                return 0;
        if ((header >> 18) != SCB_MAGIC_V192 ||
            ((header >> 14) & 017UL) != SCB_VERSION_V192)
                return 0;
        hi = (unsigned int)(header & SCB_COUNT_MASK_V192);
        first = 1UL + (unsigned long)hi * SCB_ENTRY_WORDS_V192;
        if (first > size) return 0;
        while (lo < hi) {
                mid = lo + (hi - lo) / 2U;
                off = 1UL + (unsigned long)mid * SCB_ENTRY_WORDS_V192;
                if (dsys_seek(fd,off,SYS_SEEK_SET) != off ||
                    dsys_read_words(fd,entry,SCB_ENTRY_WORDS_V192) !=
                    SCB_ENTRY_WORDS_V192) return 0;
                cmp = 0;
                for (i = 0U; i < SCB_NAME_WORDS_V192; ++i) {
                        if (entry[i] != key[i]) {
                                cmp = entry[i] < key[i] ? -1 : 1;
                                break;
                        }
                }
                if (cmp < 0) lo = mid + 1U;
                else if (cmp > 0) hi = mid;
                else {
                        off = entry[4] & SCB_FILE_MAX_V192;
                        n = (unsigned int)(entry[4] >> 18);
                        if (!n || n > SCD_MAX_WORDS_V189 || off < first ||
                            off > size || n > size - off ||
                            dsys_seek(fd,off,SYS_SEEK_SET) != off ||
                            dsys_read_words(fd,words,n) != (int)n ||
                            !sixmd_desc_validate_v189(words,n)) return 0;
                        return n;
                }
        }
        return 0;
}
