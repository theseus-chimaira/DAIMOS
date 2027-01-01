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

/* In-place packed mutation for line or document editors. Erase count
 * characters at pos, retaining the prefix and clearing vacated words.
 * Zero count is a no-op; invalid requests leave storage/len unchanged.
 * Replace one existing raw code without changing length. No allocation.
 */
int edcore_s6_erase_range(kword_t *words, unsigned int *len,
    unsigned int pos, unsigned int count);
int edcore_a7_erase_range(kword_t *words, unsigned int *len,
    unsigned int pos, unsigned int count);
int edcore_s6_replace(kword_t *words, unsigned int len,
    unsigned int pos, int code);
int edcore_a7_replace(kword_t *words, unsigned int len,
    unsigned int pos, int code);

/* Replace a range with a disjoint packed payload. Capacity and counts
 * are characters. Invalid requests leave the destination unchanged. */
int edcore_s6_splice(kword_t *, unsigned int *, unsigned int,
    unsigned int, unsigned int, const kword_t *, unsigned int);
int edcore_a7_splice(kword_t *, unsigned int *, unsigned int,
    unsigned int, unsigned int, const kword_t *, unsigned int);

/* Expand a SIXBIT replacement template into disjoint initialized storage.
 * Ampersand inserts the matched range; backslash quotes the next digit.
 * Return expanded character count, or -1 on invalid input/overflow. */
int edcore_s6_expand(kword_t *dst, unsigned int capacity,
    const kword_t *tpl, unsigned int count, const kword_t *text,
    const int *ranges, unsigned int groups);

/* Transcript-oriented line input. The caller owns text and state.
 * Start each new line in insert mode (command = 0, cursor = 0).
 * The display cursor must agree with cursor before each call. The text
 * consists of single-cell printable characters; no ANSI sequences or
 * expanded tabs are interpreted here.
 * CR/LF, cancellation, history and completion are caller policy.
 * Return -1 for a refused edit/unsupported command, zero for handled
 * keys, or a positive EDCORE navigation request (text/cursor unchanged).
 * Caller chooses history or document navigation and search policy.
 */
#define EDCORE_NAV_PREVIOUS   1
#define EDCORE_NAV_NEXT       2
#define EDCORE_SEARCH_BACK    3
#define EDCORE_SEARCH_FORWARD 4
#define EDCORE_SEARCH_REPEAT  5

struct edcore_line {
        unsigned int cursor;
        int command;  /* 0 insert, 1 command, r/c/d pending key */
        int fd;
};

int edcore_s6_key(struct edcore_line *line, kword_t *words,
    unsigned int *len, unsigned int capacity, int key);
int edcore_a7_key(struct edcore_line *line, kword_t *words,
    unsigned int *len, unsigned int capacity, int key);

/* Optional one-change undo. words must point to separate caller-owned
 * storage of ceil(capacity / slots) words; initialize state to zero.
 * State 1 is a closed checkpoint, 2 an active insertion/change group.
 * ESC closes the group. Command u consumes the checkpoint. Reset state
 * to zero when externally replacing the line or changing capacity.
 * No allocation, no redo, no static state; the old key ABI is retained.
 */
struct edcore_undo {
        kword_t *words;
        unsigned int len, cursor;
        int state;
};
/* Pure checkpoint/restore operations for non-transcript editors too.
 * Restore consumes state but leaves the saved cursor available. */
void edcore_s6_undo_save(struct edcore_undo *undo,const kword_t *words,
    unsigned int len,unsigned int cursor,int group);
void edcore_a7_undo_save(struct edcore_undo *undo,const kword_t *words,
    unsigned int len,unsigned int cursor,int group);
int edcore_s6_undo_restore(struct edcore_undo *undo,kword_t *words,unsigned int *len);
int edcore_a7_undo_restore(struct edcore_undo *undo,kword_t *words,unsigned int *len);
int edcore_s6_key_undo(struct edcore_line *line,kword_t *words,
    unsigned int *len,unsigned int capacity,int key,struct edcore_undo *undo);
int edcore_a7_key_undo(struct edcore_line *line,kword_t *words,
    unsigned int *len,unsigned int capacity,int key,struct edcore_undo *undo);

#endif
