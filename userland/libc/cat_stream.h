#ifndef DAIMOS_CAT_STREAM_H
#define DAIMOS_CAT_STREAM_H

#include "s6rec-stream.h"

#define U_CAT_B 1U
#define U_CAT_E 2U
#define U_CAT_N 4U
#define U_CAT_S 8U
#define U_CAT_FORMAT 15U
#define U_CAT_TEXT 16U
#define U_CAT_RAW 32U
#define U_CAT_WRITE_ERROR U_WORD_WRITE_ERROR
#define U_CAT_HEADER U_S6REC_HEADER
#define U_CAT_LENGTH_MASK U_S6REC_LENGTH_MASK

/* State belongs to the invocation, not the current input file. */
struct u_cat_state {
        kword_t number;
        unsigned int flags;
        int blank;
};

int u_cat_format(struct u_text_reader *r, int out_fd, int tty,
    struct u_cat_state *state);
#endif
