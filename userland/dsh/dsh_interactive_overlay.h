#ifndef DSH_INTERACTIVE_OVERLAY_H
#define DSH_INTERACTIVE_OVERLAY_H
#include "dsh.h"

#define DSH_INT_PROMPT 1
#define DSH_INT_INPUT  2
#define DSH_INT_BEGIN  3
struct dsh_interactive_request {
        int operation;
        struct dsh_state *state;
        unsigned int a, b;
};

/* Called before environment import, then after the parser is pinned. */
int dsh_interactive_reserve(void);
#ifdef DAS_OVL_CHAIN
struct das_overlay;
extern const kword_t dsh_interactive_manifest[];
int dsh_interactive_load(struct das_overlay *loader);
#else
int dsh_interactive_load(void);
#endif
#endif
