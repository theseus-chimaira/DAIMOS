/** @file cat_stream.c
 * @brief Provide plain CAT stream forwarding and SIXBIT record header decoding.
 */
#include "s6rec-stream.h"

/* Shared S6REC forwarding.  Other native commands must not pay for
 * this path in their resident TEXT image.  Keep it in a separate DARC
 * member which is extracted only by clients of the stream API. */
int
u_s6rec_next_word(struct u_text_reader *r, kword_t *wordp)
{
        int rc;
        if (r->pos == r->used) {
                rc = dsys_read_words(r->fd, r->words, U_TEXT_READ_WORDS);
                if (rc <= 0)
                        return rc;
                if (rc > (int)U_TEXT_READ_WORDS)
                        return U_TEXT_ERROR;
                r->pos = 0U;
                r->used = (unsigned int)rc;
        }
        *wordp = r->words[r->pos++];
        return 1;
}

/** @brief Read and validate the next TEXT record header, distinguishing EOF from a malformed or failed read. */
int
u_s6rec_header(struct u_text_reader *r, kword_t *header)
{
        int rc;
        if (r == 0 || r->fd < 0)
                return U_TEXT_ERROR;
        rc = u_s6rec_next_word(r, header);
        if (rc == 0)
                return U_TEXT_EOF;
        if (rc != 1 || (*header >> 30U) != 1UL)
                return U_TEXT_ERROR;
        return 1;
}

/* Forward one complete S6REC text record without a line-sized buffer.
 * Files and pipes are native word streams, so copy the original header
 * and data in chunks from the existing reader buffer.  TTY output must
 * use WRITECHAR: its WRITE_WORDS interface accepts a whole record in
 * one call, while the bounded u_text_sink cannot hold long source lines.
 * This preserves long lines, native S6REC file format and low peak RAM. */
int
u_s6rec_copy(struct u_text_reader *r, int out_fd, int tty)
{
        kword_t header;
        kword_t word;
        int remaining, count, rc;

        if (out_fd < 0)
                return U_TEXT_ERROR;
        rc = u_s6rec_header(r, &header);
        if (rc != 1)
                return rc;

        remaining = (int)(header & U_S6REC_LENGTH_MASK);
        if (!tty) {
                /* The validated header is still in the reader buffer.
                 * Include it in the first payload write instead of a
                 * separate one-word syscall for every record. */
                --r->pos;
                remaining = 1 + (remaining + 5) / 6;
                while (remaining != 0) {
                        if (r->pos == r->used) {
                                rc = dsys_read_words(r->fd, r->words,
                                    U_TEXT_READ_WORDS);
                                if (rc <= 0 || rc > (int)U_TEXT_READ_WORDS)
                                        return U_TEXT_ERROR;
                                r->pos = 0U;
                                r->used = (unsigned int)rc;
                        }
                        count = (int)(r->used - r->pos);
                        if (count > remaining)
                                count = remaining;
                        if (u_write_words_all(out_fd,
                            &r->words[r->pos], (unsigned int)count) != 0)
                                return U_WORD_WRITE_ERROR;
                        r->pos += (unsigned int)count;
                        remaining -= count;
                }
                return 1;
        }

        while (remaining != 0) {
                if (u_s6rec_next_word(r, &word) != 1)
                        return U_TEXT_ERROR;
                count = remaining > 6 ? 6 : remaining;
                remaining -= count;
                do {
                        if (u_putc(out_fd,
                                (int)(((word >> 30U) & 077UL) + 040UL)) != 0)
                                return U_WORD_WRITE_ERROR;
                        word <<= 6U;
                } while (--count != 0);
        }
        return u_crlf(out_fd) == 0 ? 1 : U_WORD_WRITE_ERROR;
}
