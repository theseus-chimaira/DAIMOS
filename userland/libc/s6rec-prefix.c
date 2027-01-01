#include "s6rec-stream.h"

/* Copy one record or its logical character prefix without read-ahead.
 * A record boundary consumes one logical character in character mode.
 * The final partial record is represented as a valid native record. */
int
u_s6rec_prefix(int in_fd, int out_fd, int tty, kword_t *limit, int chars)
{
        kword_t buf[U_TEXT_READ_WORDS];
        kword_t header, length, take, left, word;
        unsigned int n, i, j, count;
        int rc;

        rc = dsys_read_words(in_fd, &header, 1U);
        if (rc == 0)
                return U_TEXT_EOF;
        if (rc != 1 || (header >> 30U) != 1UL)
                return U_TEXT_ERROR;
        length = header & U_S6REC_LENGTH_MASK;
        take = length;
        if (chars && take > *limit)
                take = *limit;
        if (!tty) {
                header = U_S6REC_HEADER | take;
                if (u_write_words_all(out_fd, &header, 1U))
                        return U_WORD_WRITE_ERROR;
        }
        left = take;
        while (left) {
                n = (unsigned int)((left + 5UL) / 6UL);
                if (n > U_TEXT_READ_WORDS)
                        n = U_TEXT_READ_WORDS;
                rc = dsys_read_words(in_fd, buf, n);
                if (rc <= 0 || rc > (int)n)
                        return U_TEXT_ERROR;
                n = (unsigned int)rc;
                if (!tty) {
                        if (left < (kword_t)n * 6UL)
                                buf[n - 1U] &= ~0UL << (6U * (6U - (unsigned int)(left % 6UL)));
                        if (u_write_words_all(out_fd, buf, n))
                                return U_WORD_WRITE_ERROR;
                } else {
                        for (i = 0U; i < n; ++i) {
                                word = buf[i];
                                count = left > 6UL ? 6U : (unsigned int)left;
                                for (j = 0U; j < count; ++j) {
                                        if (u_putc(out_fd, (int)((word >> 30U) & 077UL) + 040))
                                                return U_WORD_WRITE_ERROR;
                                        word <<= 6U;
                                }
                                left -= count;
                        }
                        continue;
                }
                if (left <= (kword_t)n * 6UL)
                        left = 0;
                else
                        left -= (kword_t)n * 6UL;
        }
        if (tty && (!chars || *limit > length) && u_crlf(out_fd))
                return U_WORD_WRITE_ERROR;
        if (chars)
                *limit -= *limit > length ? length + 1UL : take;
        else
                --*limit;
        return 1;
}
