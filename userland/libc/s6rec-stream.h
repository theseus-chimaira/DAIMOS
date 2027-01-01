#ifndef DAIMOS_S6REC_STREAM_H
#define DAIMOS_S6REC_STREAM_H
#include "word-stream.h"
#define U_S6REC_HEADER (1UL << 30)
#define U_S6REC_LENGTH_MASK 077777777UL
/* Borrow reader and output descriptor. */
int u_s6rec_next_word(struct u_text_reader *r, kword_t *wordp);
int u_s6rec_header(struct u_text_reader *r, kword_t *header);
int u_s6rec_copy(struct u_text_reader *r, int out_fd, int tty);
int u_s6rec_prefix(int in_fd, int out_fd, int tty, kword_t *limit, int chars);
#endif
