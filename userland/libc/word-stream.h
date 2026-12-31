#ifndef DAIMOS_WORD_STREAM_H
#define DAIMOS_WORD_STREAM_H
#include "text.h"
#define U_WORD_WRITE_ERROR (-3)
/* Borrow descriptors and caller-owned bounded scratch. */
int u_copy_words(int in_fd, int out_fd, kword_t *scratch,
    unsigned int capacity);
int u_skip_words(int fd, kword_t offset, kword_t *scratch,
    unsigned int capacity);
#endif
