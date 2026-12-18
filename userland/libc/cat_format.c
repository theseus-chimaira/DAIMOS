/** @file cat_format.c
 * @brief Format SIXBIT text records and copy opaque word streams with bounded output buffering.
 */
#include "cat_stream.h"

/* Small independent output accumulator. The record length is known from
 * its header, so even transformed lines never need a line-sized buffer. */
struct cat_output {
        int fd;
        int tty;
        int bits;
        unsigned int used;
        kword_t word;
        kword_t words[U_TEXT_READ_WORDS];
};

/** @brief Write the accumulated words and clear the buffer only after a successful complete write. */
static int
cat_flush(struct cat_output *o)
{
        if (u_write_words_all(o->fd, o->words, o->used) != 0)
                return -1;
        o->used = 0U;
        return 0;
}

/** @brief Append one output word, flushing when the bounded output buffer fills. */
static int
cat_word(struct cat_output *o, kword_t word)
{
        o->words[o->used++] = word;
        return o->used == U_TEXT_READ_WORDS ? cat_flush(o) : 0;
}

/* Append up to six left-aligned digits, keeping the pending output word
 * left-aligned as well. Clear unused input bits (formatted records are
 * canonical). A full input word now costs at most one output-word splice,
 * not six calls through the character accumulator. */
static int
cat_packed(struct cat_output *o, kword_t word, int count)
{
        int free, bits;

        if (count == 0)
                return 0;
        if (o->tty) {
                do {
                        if (u_putc(o->fd, (int)((word >> 30U) & 077UL) + 040))
                                return -1;
                        word <<= 6U;
                } while (--count != 0);
                return 0;
        }
        bits = count * 6;
        if (bits != 36)
                word &= 0777777777777UL << (36 - bits);
        free = 36 - o->bits;
        o->word |= word >> o->bits;
        if (bits < free) {
                o->bits += bits;
                return 0;
        }
        if (cat_word(o, o->word) != 0)
                return -1;
        o->bits = bits - free;
        o->word = o->bits != 0 ?
            (word << free) & 0777777777777UL : 0UL;
        return 0;
}

/** @brief Read text records, apply the requested numbering, blank-line squeezing and end markers, and emit the selected output representation. */
int
u_cat_format(struct u_text_reader *r, int out_fd, int tty,
    struct u_cat_state *state)
{
        struct cat_output o;
        kword_t header, word, number[3];
        int remaining, count, prefix, digits, flags, rc;

        rc = u_cat_header(r, &header);
        if (rc != 1)
                return rc;
        /* S6REC lengths are 24-bit; signed native integers suffice. */
        remaining = (int)(header & U_CAT_LENGTH_MASK);
        flags = (int)state->flags;
        if (remaining == 0 && (flags & U_CAT_S) && state->blank)
                return 1;
        state->blank = remaining == 0;
        prefix = digits = 0;
        if ((flags & (U_CAT_B | U_CAT_N)) &&
            (!(flags & U_CAT_B) || remaining != 0)) {
                /* Refuse overflow rather than silently wrap numbering. */
                if (state->number == 0777777777777UL)
                        return U_TEXT_ERROR;
                u_uint_s6(number, ++state->number);
                digits = (int)number[0];
                prefix = (digits < 6 ? 6 : digits) + 1;
        }
        count = prefix + ((flags & U_CAT_E) != 0U);
        if (remaining > (int)U_CAT_LENGTH_MASK - count)
                return U_TEXT_ERROR;
        o.fd = out_fd;
        o.tty = tty;
        o.bits = 0;
        o.used = 0U;
        o.word = 0UL;
        if (!tty && cat_word(&o, U_CAT_HEADER | (kword_t)(remaining + count)) != 0)
                return U_CAT_WRITE_ERROR;
        if (prefix != 0) {
                if (cat_packed(&o, 0UL, prefix - digits - 1) ||
                    cat_packed(&o, number[1], digits > 6 ? 6 : digits) ||
                    (digits > 6 && cat_packed(&o, number[2], digits - 6)) ||
                    cat_packed(&o, 0UL, 1))
                        return U_CAT_WRITE_ERROR;
        }
        while (remaining != 0) {
                if (u_cat_next_word(r, &word) != 1)
                        return U_TEXT_ERROR;
                count = remaining > 6 ? 6 : remaining;
                if (cat_packed(&o, word, count) != 0)
                        return U_CAT_WRITE_ERROR;
                remaining -= count;
        }
        if ((flags & U_CAT_E) && cat_packed(&o,
            (kword_t)('$' - 040) << 30U, 1) != 0)
                return U_CAT_WRITE_ERROR;
        if (tty)
                return u_crlf(out_fd) == 0 ? 1 : U_CAT_WRITE_ERROR;
        if (o.bits != 0 && cat_word(&o, o.word) != 0)
                return U_CAT_WRITE_ERROR;
        return cat_flush(&o) == 0 ? 1 : U_CAT_WRITE_ERROR;
}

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
                        return U_CAT_WRITE_ERROR;
        }
        return n == 0 ? U_TEXT_EOF : U_TEXT_ERROR;
}
