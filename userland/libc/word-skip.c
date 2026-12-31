#include "word-stream.h"

/* Failed seeks leave the cursor unchanged. Stream inputs can be skipped
 * by consuming words with the same bounded buffer used for copying. */
int
u_skip_words(int fd, kword_t offset, kword_t *buf, unsigned int capacity)
{
        unsigned int want;
        int n;

        if (capacity == 0U || buf == 0)
                return -1;
        if (dsys_seek(fd, offset, SYS_SEEK_SET) == offset)
                return 0;
        while (offset) {
                want = offset < capacity ? (unsigned int)offset : capacity;
                n = dsys_read_words(fd, buf, want);
                if (n <= 0 || (unsigned int)n > want)
                        return -1;
                offset -= (unsigned int)n;
        }
        return 0;
}
