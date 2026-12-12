#ifndef DAIMOS_CAT_STREAM_V20261212_1_H
#define DAIMOS_CAT_STREAM_V20261212_1_H

#include "text.h"

#define U_CAT_B 1U
#define U_CAT_E 2U
#define U_CAT_N 4U
#define U_CAT_S 8U
#define U_CAT_FORMAT 15U
#define U_CAT_TEXT 16U
#define U_CAT_RAW 32U
#define U_CAT_WRITE_ERROR (-3)
#define U_CAT_HEADER (1UL << 30)
#define U_CAT_LENGTH_MASK 077777777UL

/* State belongs to the invocation, not the current input file. */
struct u_cat_state_v1 {
        kword_t number;
        unsigned int flags;
        int blank;
};

/* Borrow the reader and output FD. No descriptor ownership transfer. */
int u_cat_next_word_v1(struct u_text_reader *r, kword_t *wordp);
int u_cat_header_v1(struct u_text_reader *r, kword_t *header);
int u_cat_plain_v1(struct u_text_reader *r, int out_fd, int tty);
int u_cat_format_v1(struct u_text_reader *r, int out_fd, int tty,
    struct u_cat_state_v1 *state);
/* Raw copying uses caller-owned scratch; returns EOF or a distinct error. */
int u_copy_words_v1(int in_fd, int out_fd, kword_t *scratch,
    unsigned int capacity);

#endif
