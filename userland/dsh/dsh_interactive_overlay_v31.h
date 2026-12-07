#ifndef DSH_INTERACTIVE_OVERLAY_V31_H
#define DSH_INTERACTIVE_OVERLAY_V31_H
#include "dsh.h"

#define DSH_INT_PROMPT 1
#define DSH_INT_INPUT  2
#define DSH_INT_BEGIN  3
struct dsh_interactive_request_v31 {
        int operation;
        struct dsh_state *state;
        unsigned int a, b;
};

/* Called before environment import, then after the parser is pinned. */
int dsh_interactive_reserve_v31(void);
#ifdef DAS_OVL_CHAIN_V32
struct das_overlay_v1;
extern const kword_t dsh_interactive_manifest_v31[];
int dsh_interactive_load_v31(struct das_overlay_v1 *loader);
#else
int dsh_interactive_load_v31(void);
#endif
#endif
