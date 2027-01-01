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
#endif
