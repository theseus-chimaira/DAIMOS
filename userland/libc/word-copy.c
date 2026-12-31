#include "word-stream.h"

/** @brief Copy opaque words until EOF; distinguish read failures from incomplete writes. */
int
u_copy_words(int in_fd, int out_fd, kword_t *scratch,
    unsigned int capacity)
{
        int n;
        if (capacity == 0U || scratch == 0)
                return U_TEXT_ERROR;
        while ((n = dsys_read_words(in_fd, scratch, capacity)) > 0) {
                if ((unsigned int)n > capacity)
                        return U_TEXT_ERROR;
                if (u_write_words_all(out_fd, scratch, (unsigned int)n) != 0)
                        return U_WORD_WRITE_ERROR;
        }
        return n == 0 ? U_TEXT_EOF : U_TEXT_ERROR;
}
