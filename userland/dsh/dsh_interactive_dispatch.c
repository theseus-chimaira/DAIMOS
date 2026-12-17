/* Optional pinned interactive window. Reserve it before environment
 * import, and publish its entry only after a fully verified load. */
#include "dsh_interactive.h"
#include "dsh_interactive_overlay.h"
#include "das_overlay.h"
#include "pdp10-sixbit.h"

extern const kword_t dsh_interactive_manifest[];
int dsh_overlay_reserve_streams(struct das_overlay *s);
static int (*interactive_entry)(void *);
#ifndef DAS_OVL_CHAIN
static kword_t interactive_path[] = {
        14UL,
        PDP10_SIX6('/','S','Y','S','T','E'),
        PDP10_SIX6('M','/','D','S','H','I'),
        PDP10_SIX6('N','T',' ',' ',' ',' ')
};
#endif

/* Validate the manifest window and reserve its exact fixed BRK extent. */
int
dsh_interactive_reserve(void)
{
        kword_t base, capacity;

        base = dsh_interactive_manifest[2] >> 18U;
        capacity = dsh_interactive_manifest[2] & 0777777UL;
        if (base < 020U || base >= 040000U || !capacity ||
            capacity > 040000U - base || (base & 01777UL) ||
            dsys_brk(0UL) != base)
                return -1;
        return dsys_brk(base + capacity) == base + capacity ? 0 : -1;
}

#ifdef DAS_OVL_CHAIN
/*
 * Initialize the pinned interactive image and publish its entry after
 * successful loader operations.
 */
int
dsh_interactive_load(struct das_overlay *loader)
{
        kword_t *window;
        int rc;

        window = (kword_t *)(dsh_interactive_manifest[2] >> 18U);
        if (das_overlay_next(loader, dsh_interactive_manifest,
            window, (unsigned int)(dsh_interactive_manifest[2] & 0777777UL)) != 0 ||
            das_overlay_call(loader, 0U, 0, &rc) != 0 || rc != DSH_OK)
                return -1;
        interactive_entry = (int (*)(void *))(window +
            dsh_interactive_manifest[DAS_OVL_HEADER + 2U]);
        return 0;
}
#else
/*
 * Initialize the pinned interactive image and publish its entry after
 * successful loader operations.
 */
int
dsh_interactive_load(void)
{
        struct das_overlay loader = DAS_OVERLAY_INIT;
        kword_t *window;
        int rc;

        window = (kword_t *)(dsh_interactive_manifest[2] >> 18U);
        if (das_overlay_open(&loader, interactive_path,
            dsh_interactive_manifest, window,
            (unsigned int)(dsh_interactive_manifest[2] & 0777777UL)) != 0)
                return -1;
        if (dsh_overlay_reserve_streams(&loader) != 0 ||
            das_overlay_call(&loader, 0U, 0, &rc) != 0 || rc != DSH_OK) {
                (void)das_overlay_close(&loader);
                return -1;
        }
        if (das_overlay_close(&loader) != 0)
                return -1;
        interactive_entry = (int (*)(void *))(window +
            dsh_interactive_manifest[DAS_OVL_HEADER + 2U]);
        return 0;
}
#endif

/* The minimal profile contains no mutable history data. */
void dsh_history_discard(void) {}
/* Request RAW terminal mode and require kernel confirmation. */
int dsh_interactive_enter_tty(void)
{
        return dsys_procctl(SYS_PROCCTL_TTY_SETMODE, SYS_TTY_MODE_RAW) ==
            (int)SYS_TTY_MODE_RAW ? 0 : 1;
}

/* Invoke the published interactive entry with an operation request. */
static int
interactive_call(int operation, struct dsh_state *st, unsigned int a,
    unsigned int b)
{
        struct dsh_interactive_request req;

        if (!interactive_entry)
                return -1;
        req.operation = operation;
        req.state = st;
        req.a = a;
        req.b = b;
        return (*interactive_entry)(&req);
}

/* Forward a primary or continuation prompt request to the pinned image. */
void dsh_put_prompt(struct dsh_state *st, unsigned int more)
{
        (void)interactive_call(DSH_INT_PROMPT, st, more, 0U);
}
/* Read one terminal input line through the pinned entry. */
int dsh_getline_tty(struct dsh_state *st)
{
        return interactive_call(DSH_INT_INPUT, st, 0U, 0U);
}
/* Forward login and interactive startup flags to the pinned image. */
void dsh_interactive_begin(struct dsh_state *st, int login, int interactive)
{
        (void)interactive_call(DSH_INT_BEGIN, st, login, interactive);
}
