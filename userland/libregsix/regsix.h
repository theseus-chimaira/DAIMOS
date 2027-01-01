#ifndef DAIMOS_REGSIX_H
#define DAIMOS_REGSIX_H
#include "kcore.h"

#define REGSIX_OK 0
#define REGSIX_NOMATCH 1
#define REGSIX_BADPAT (-1)
#define REGSIX_SPACE (-2)
#define REGSIX_UNSUPPORTED (-3)
#define REGSIX_ERE 1
#define REGSIX_CAPTURE 2
#define REGSIX_LITERAL 4
#define REGSIX_MAX_CAPTURES 9U
#define REGSIX_MAX_PROGRAM_WORDS 077777U

/* Caller owns program storage (no allocation/free), disjoint input
 * and workspace. All sizes are words except raw SIXBIT input lengths
 * and offsets. Set code and capacity before compilation; used is zero
 * on failure. The compiled program is trusted and must not be modified.
 * Execution requires 2 * ceil(used/36) workspace words, may clobber
 * workspace, and writes the half-open match only on success.
 * REGSIX_CAPTURE emits group tags for optional capture execution.
 * Ordinary execution ignores tags. Pattern backreferences are unsupported. */
struct regsix {
    kword_t *code;
    unsigned int capacity, used;
};
struct regsix_match {
    int start, end;
};
int regsix_comp(struct regsix *, const kword_t *, unsigned int, int);
/* Number of capture groups in a successfully compiled program. */
unsigned int regsix_groups(const struct regsix *);
int regsix_exec(const struct regsix *, const kword_t *, unsigned int,
                unsigned int, struct regsix_match *, kword_t *, unsigned int);
/* match has groups+1 entries, including overall match at index zero.
 * Workspace: 2*(used*groups+ceil(used/2)+ceil(used/36)) words.
 * Subject length must be below 0777777 (reserved unmatched offset).
 * First arrival at each state/position determines submatch precedence. */
/* Return required capture workspace in words, or zero for invalid sizes. */
unsigned int regsix_capture_words(const struct regsix *, unsigned int);
int regsix_captures(const struct regsix *, const kword_t *, unsigned int,
                    unsigned int, struct regsix_match *, unsigned int,
                    kword_t *, unsigned int);
/* Expand a raw replacement into disjoint storage (no initialization
 * needed). & inserts match[0], backslash digits 1-9 insert captures,
 * other escaped digits are literal. Unmatched captures insert nothing.
 * Return character count, REGSIX_BADPAT or REGSIX_SPACE.
 * Output is unspecified on error. Lengths and capacity are characters. */
int regsix_expand(kword_t *, unsigned int, const kword_t *, unsigned int,
                  const kword_t *, unsigned int, const struct regsix_match *,
                  unsigned int);
/* Match the entire subject against a raw SIXBIT pattern range [first,last).
 * Unquoted '*', '?' and bracket classes/ranges are special.
 * Leading ! negates a class; an unterminated class is literal.
 * quote is nullable; otherwise bit i%32 of word i/32 quotes digit i.
 * All offsets and lengths are at most 0777777; text and pattern must
 * be present for nonzero len and last, respectively. No program or workspace
 * is needed. Return one for a match, zero for mismatch or invalid range. */
int regsix_glob(const kword_t *, int, const kword_t *, const kword_t *,
                int, int);
#endif
