#ifndef DAIMOS_EDCORE_H
#define DAIMOS_EDCORE_H

#include "kcore.h"

#define EDCORE_SIXBIT 6U
#define EDCORE_ASCII7 7U
#define EDCORE_ERASE (-1)

/*
 * Caller-owned packed text, MSB first, with six SIXBIT or five ASCII
 * characters per 36-bit word. ASCII leaves the low bit unused.
 * Length and capacity are character counts, not word counts; maximum
 * supported count is 0777777. Each input word must be a 36-bit value.
 * Code values are raw (SIXBIT space = 0, ASCII space = 040).
 * Supply initialized storage for ceil(capacity / slots) words.
 * The final affected word is zero-padded after a successful operation.
 * Invalid requests leave both the storage and length unchanged.
 * The two link units instantiate the same implementation; DSH needs
 * only SIXBIT and need not pay for the ASCII variant.
 */
/* A nonnegative code inserts a character; EDCORE_ERASE deletes one. */
int edcore_s6_edit(kword_t *words, unsigned int *len,
    unsigned int capacity, unsigned int pos, int code);
int edcore_a7_edit(kword_t *words, unsigned int *len,
    unsigned int capacity, unsigned int pos, int code);

/* Transcript-oriented line input. The caller owns text and state.
 * Start each new line in insert mode (command = 0, cursor = 0).
 * The display cursor must agree with cursor before each call. The text
 * consists of single-cell printable characters; no ANSI sequences or
 * expanded tabs are interpreted here.
 * CR/LF, cancellation, history and completion are caller policy.
 * Return -1 for a refused edit/unsupported command, 0 otherwise.
 */
struct edcore_line {
        unsigned int cursor;
        int command;
        int fd;
};

int edcore_s6_key(struct edcore_line *line, kword_t *words,
    unsigned int *len, unsigned int capacity, int key);
int edcore_a7_key(struct edcore_line *line, kword_t *words,
    unsigned int *len, unsigned int capacity, int key);

#endif
