#ifndef DAIMOS_S6_GETOPT_V1_H
#define DAIMOS_S6_GETOPT_V1_H
#include "dsys.h"

/* Packed payload views, independent of a command's argv representation. */
struct s6opt_word {
        const kword_t *words;
        unsigned int len;
};

#define S6OPT_END_OFFSET 0777777U
#define S6OPT_BAD        (-1)
#define S6OPT_END        0
#define S6OPT_OPTION     1
#define S6OPT_UNKNOWN    2
#define S6OPT_MISSING    3

struct s6opt_result {
        unsigned int offset;  /* Input/output cursor; zero starts a group. */
        unsigned int advance; /* Number of whole arguments consumed. */
        int option;           /* ASCII character, including unknown option. */
        int silent;
        struct s6opt_word arg;
        unsigned int first;   /* First character in borrowed arg payload. */
};

/* Scan one short option. A leading colon requests silent errors; an
 * option followed by colon requires a value. Null word/next means absent.
 * No allocation, I/O, globals or mutation of argument payloads. The caller
 * advances its argument index by result.advance and retains result.offset.
 * Reset offset to zero before scanning a new argument list. */
int s6_getopt_v1(const struct s6opt_word *spec, const struct s6opt_word *word,
    const struct s6opt_word *next, struct s6opt_result *result);
#endif
