/* The minimal interactive code is immutable and pinned for the process.
 * Its entry can call the shared resident executor and pinned parser. */
#define dsh_put_prompt dsh_int_prompt
#define dsh_getline_tty dsh_int_input
#define dsh_interactive_begin dsh_int_begin
#define dsh_interactive_enter_tty dsh_int_enter
#define dsh_history_discard dsh_int_discard
#include "dsh_interactive.c"
#include "dsh_interactive_overlay.h"

#if DSH_ENABLE_EDITOR || DSH_ENABLE_HISTORY || DSH_ENABLE_COMPLETION
#error Dynamic interactive v31 requires minimal profile
#endif

/*
 * Dispatch prompt, input and startup operations; accept a null
 * initialization request.
 */
int
dsh_interactive_entry(void *arg)
{
        struct dsh_interactive_request *r = arg;

        if (!r)
                return DSH_OK;
        switch (r->operation) {
        case DSH_INT_PROMPT:
                dsh_put_prompt(r->state, r->a);
                return DSH_OK;
        case DSH_INT_INPUT:
                return dsh_getline_tty(r->state);
        case DSH_INT_BEGIN:
                dsh_interactive_begin(r->state, (int)r->a, (int)r->b);
                return DSH_OK;
        default:
                return DSH_ERROR;
        }
}
