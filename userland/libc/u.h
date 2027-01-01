#ifndef DAIMOS_USER_U_H
#define DAIMOS_USER_U_H

#include "dsys.h"

#define U_PATH_WORDS 18U
#define U_MAX_ARGS SYS_RUN_ARG_MAX
#define U_ARG_WORDS 18U

struct u_io {
        int in_fd;
        int out_fd;
        int err_fd;
};

int u_putc(int fd, int ch);
int u_puts(int fd, const char *s);
int u_put_s6(int fd, const kword_t *s);
int u_put_uint(int fd, kword_t v);
int u_put_octal(int fd, kword_t v, unsigned int digits);
int u_crlf(int fd);
/* Return the actual number of words accepted before completion or failure. */
unsigned int u_write_words_count(int fd, const kword_t *words, unsigned int nwords);
int u_write_words_all(int fd, const kword_t *words, unsigned int nwords);
/* -1 denotes invalid/busy, -2 denotes optional allocator refusal. */
int u_text_sink_attach(int fd);
/* Flush pending text, keeping the sink attached; inactive is a no-op. */
int u_text_sink_flush(void);
int u_text_sink_detach(void);
int u_s6_eq(const kword_t *s, const char *text);
#if defined(__PDP10__) || defined(__COMPILER_KCC__)
/* Native heap allocation sizes are C character units. */
void *malloc(unsigned int chars);
void *memset(void *ptr, int value, unsigned long chars);
void *memcpy(void *dst, const void *src, unsigned long chars);
void *realloc(void *ptr, unsigned int chars);
void free(void *ptr);
#else
#include <stdlib.h>
#include <string.h>
#endif
int u_s6_pack(kword_t *dst, unsigned int words, const char *src);
/* Join raw SIXBIT payloads with one digit (0..63), not an ASCII byte.
 * Input tails must be zero-padded. Empty sources may be null.
 * Caller provides ceil((left_len+1+right_len)/6) destination words,
 * disjoint from both sources; total characters <= 0777777.
 * Return written word count. Output is zero-padded, without a header.
 */
unsigned int u_s6_join(kword_t *dst, const kword_t *left,
    unsigned int left_len, unsigned int separator, const kword_t *right,
    unsigned int right_len);
/* Copy count characters beginning at first, zero-pad the final word.
 * Raw SIXBIT payloads, no header. Caller guarantees first+count
 * <= source length <= 0777777 and disjoint destination with
 * ceil(count/6) words. Zero count accesses neither pointer.
 */
void u_s6_slice(kword_t *dst, const kword_t *src,
    unsigned int first, unsigned int count);
/* Replace the count and clear the unused tail of a writable counted
 * SIXBIT buffer. Capacity is payload words, excluding the header.
 * Caller guarantees len <= 6*capacity, valid storage and bounded
 * nonnegative native counts. No allocation or source overlap. */
void u_s6_truncate(kword_t *counted, unsigned int len,
    unsigned int capacity);
/* Read one raw SIXBIT digit (0..63). Caller bounds index below 2^18
 * and within the payload. No read beyond the containing word. */
unsigned int u_s6_digit(const kword_t *src, unsigned int index);
/* Search [first,len) for a SIXBIT digit (0..63), not ASCII.
 * len <= 0777777; return absolute index or -1. No read if first>=len.
 */
int u_s6_find(const kword_t *src, unsigned int len,
    unsigned int first, unsigned int digit);
/* Compare count raw SIXBIT digits at pattern[first] against source
 * positions 0 through last, inclusive. Return 1 on a match, 0 otherwise.
 * Caller bounds last+count and first+count within their respective
 * payloads, each <= 0777777 characters. Zero count accesses neither
 * payload and always matches. No allocation or writes. */
int u_s6_match(const kword_t *src, unsigned int last,
    const kword_t *pattern, unsigned int first, unsigned int count);
/* Parse unsigned raw SIXBIT digits in [first,len), radix 2..10.
 * Caller supplies valid indices (<= 0777777), source and radix;
 * max <= 077777777 ensures intermediate multiplication is safe.
 * Return value or -1 on empty range, invalid digit or exceeded max.
 * No source access if first >= len. Leading zeroes are accepted.
 */
int u_s6_uint(const kword_t *src, unsigned int len,
    unsigned int first, unsigned int radix, unsigned int max);
/* Format a full unsigned 36-bit value as a counted decimal SIXBIT
 * record, including zero. Caller supplies three words; all are written.
 * No sign, leading zeroes, or static scratch storage.
 */
void u_uint_s6(kword_t *dst, kword_t value);
int u_s6_from_dirent(kword_t *dst, unsigned int words,
    const struct vfs_dirent *ent);

#endif
