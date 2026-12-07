/* Optional pinned interactive window. Reserve it before environment
 * import, and publish its entry only after a fully verified load. */
#include "dsh_interactive.h"
#include "dsh_interactive_overlay_v31.h"
#include "das_overlay_v1.h"
#include "pdp10-sixbit.h"

extern const kword_t dsh_interactive_manifest_v31[];
int dsh_overlay_reserve_streams(struct das_overlay_v1 *s);
static int (*interactive_entry)(void *);
#ifndef DAS_OVL_CHAIN_V32
static kword_t interactive_path[] = {
        16UL,
        PDP10_SIX6('/','S','Y','S','T','E'),
        PDP10_SIX6('M','/','D','S','H','I'),
        PDP10_SIX6('N','T','3','1',' ',' ')
};
#endif

int
dsh_interactive_reserve_v31(void)
{
        kword_t base, capacity;

        base = dsh_interactive_manifest_v31[2] >> 18U;
        capacity = dsh_interactive_manifest_v31[2] & 0777777UL;
        if (base < 020U || base >= 040000U || !capacity ||
            capacity > 040000U - base || (base & 01777UL) ||
            dsys_brk(0UL) != base)
                return -1;
        return dsys_brk(base + capacity) == base + capacity ? 0 : -1;
}

#ifdef DAS_OVL_CHAIN_V32
int
dsh_interactive_load_v31(struct das_overlay_v1 *loader)
{
        kword_t *window;
        int rc;

        window = (kword_t *)(dsh_interactive_manifest_v31[2] >> 18U);
        if (das_overlay_next_v32(loader, dsh_interactive_manifest_v31,
            window, (unsigned int)(dsh_interactive_manifest_v31[2] & 0777777UL)) != 0 ||
            das_overlay_call_v1(loader, 0U, 0, &rc) != 0 || rc != DSH_OK)
                return -1;
        interactive_entry = (int (*)(void *))(window +
            dsh_interactive_manifest_v31[DAS_OVL_HEADER_V1 + 2U]);
        return 0;
}
#else
int
dsh_interactive_load_v31(void)
{
        struct das_overlay_v1 loader = DAS_OVERLAY_INIT_V1;
        kword_t *window;
        int rc;

        window = (kword_t *)(dsh_interactive_manifest_v31[2] >> 18U);
        if (das_overlay_open_v1(&loader, interactive_path,
            dsh_interactive_manifest_v31, window,
            (unsigned int)(dsh_interactive_manifest_v31[2] & 0777777UL)) != 0)
                return -1;
        if (dsh_overlay_reserve_streams(&loader) != 0 ||
            das_overlay_call_v1(&loader, 0U, 0, &rc) != 0 || rc != DSH_OK) {
                (void)das_overlay_close_v1(&loader);
                return -1;
        }
        if (das_overlay_close_v1(&loader) != 0)
                return -1;
        interactive_entry = (int (*)(void *))(window +
            dsh_interactive_manifest_v31[DAS_OVL_HEADER_V1 + 2U]);
        return 0;
}
#endif

/* The minimal profile contains no mutable history data. */
void dsh_history_discard(void) {}
int dsh_interactive_enter_tty(void)
{
        return dsys_procctl(SYS_PROCCTL_TTY_SETMODE, SYS_TTY_MODE_RAW) ==
            (int)SYS_TTY_MODE_RAW ? 0 : 1;
}

static int
interactive_call(int operation, struct dsh_state *st, unsigned int a,
    unsigned int b)
{
        struct dsh_interactive_request_v31 req;

        if (!interactive_entry)
                return -1;
        req.operation = operation;
        req.state = st;
        req.a = a;
        req.b = b;
        return (*interactive_entry)(&req);
}

void dsh_put_prompt(struct dsh_state *st, unsigned int more)
{
        (void)interactive_call(DSH_INT_PROMPT, st, more, 0U);
}
int dsh_getline_tty(struct dsh_state *st)
{
        return interactive_call(DSH_INT_INPUT, st, 0U, 0U);
}
void dsh_interactive_begin(struct dsh_state *st, int login, int interactive)
{
        (void)interactive_call(DSH_INT_BEGIN, st, login, interactive);
}
