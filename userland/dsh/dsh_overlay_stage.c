/* Build one fixed-address, immutable overlay with the ordinary compiler.
 * The resident link uses neither of these implementation objects. */
#if DSH_OVERLAY_STAGE == 0
#define DSH_OVERLAY_INIT_ONLY 1
#elif DSH_OVERLAY_STAGE == 1
#define dsh_lex_flat dsh_ovl_lex_flat
#define dsh_parse_postfix dsh_ovl_parse_postfix
#endif
#include "dsh_overlay.h"

#if DSH_OVERLAY_STAGE == 0
#include "dsh_init.c"
/* Dispatch the startup overlay's classify and apply phases. */
int
dsh_init_entry(void *arg)
{
        struct dsh_overlay_start *r = arg;
        if (r->operation == DSH_OVERLAY_CLASSIFY)
                return dsh_start_classify(r->line, r->plan, r->argc, r->argv);
        if (r->operation == DSH_OVERLAY_APPLY) {
                dsh_start_apply(r->state, r->plan, r->argc, r->argv, r->envp);
                return DSH_OK;
        }
        return DSH_E_ARG;
}
#elif DSH_OVERLAY_STAGE == 1
/* The combined parser is loaded once, not independently for each phase. */
#include "dsh_lex.c"
#include "dsh_postfix_parse.c"
int
dsh_parse_entry(void *arg)
{
        struct dsh_overlay_parse *r = arg;

        if (r == 0)
                return DSH_OK;       /* Pin the verified final image. */
        if (r->operation == DSH_OVERLAY_LEX)
                return dsh_lex_flat(r->request.lex.line,
                    r->request.lex.capacity,
                    r->request.lex.used, r->request.lex.errpos,
                    r->request.lex.payload, r->request.lex.words);
        if (r->operation == DSH_OVERLAY_PARSE)
                return dsh_parse_postfix(r->request.parse.tokens,
                    r->request.parse.count, r->request.parse.body,
                    r->request.parse.capacity, r->request.parse.max_nodes,
                    r->request.parse.root, r->request.parse.used,
                    r->request.parse.arg_used, r->request.parse.words, 0,
                    r->request.parse.scratch);
        return DSH_E_ARG;
}
#else
#error Select DSH_OVERLAY_STAGE 0 or 1
#endif
