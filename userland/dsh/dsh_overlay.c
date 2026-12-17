/* DSH-specific dispatch on the shared, verified DOVL loader.
 * The last image is pinned for the lifetime of the shell. Closing its
 * descriptor before execution preserves the existing pipe/FD budget. */
#include "dsh_overlay.h"
#include "das_overlay.h"
#include "pdp10-sixbit.h"
#ifdef DSH_DYNAMIC_INTERACTIVE
#include "dsh_interactive_overlay.h"
#endif

#ifndef DSH_OVERLAY_WINDOW
#error Set the measured overlay window size
#endif

/* These names are the shared packer ABI, not DAS-specific state. */
kword_t das_overlay_window[DSH_OVERLAY_WINDOW];
extern const kword_t das_overlay_manifest[];
static int (*parser_entry)(void *);

static kword_t bundle_path[] = {
        14UL,
        PDP10_SIX6('/','S','Y','S','T','E'),
        PDP10_SIX6('M','/','D','S','H','O'),
        PDP10_SIX6('V','L',' ',' ',' ',' ')
};

/* OPEN can return an unused standard-stream slot. Move the descriptor
 * above those slots without changing the caller's original streams.
 * The temporary copies share the same open-file cursor. */
int
dsh_overlay_reserve_streams(struct das_overlay *s)
{
        int copies[3];
        unsigned int n;
        int fd;

        n = 0U;
        while (s->fd < 3) {
                fd = dsys_dup(s->fd);
                if (fd < 0)
                        break;
                copies[n++] = s->fd;
                s->fd = fd;
        }
        while (n != 0U)
                (void)dsys_close(copies[--n]);
        return s->fd >= 3 ? 0 : -1;
}

/*
 * Load the startup overlay, classify before allocation, apply state, pin
 * the parser and optionally load the interactive image.
 */
int
dsh_start_prepare(struct dsh_state *st, struct dsh_line *line,
    struct dsh_start_plan *plan, int argc, kword_t **argv, kword_t **envp)
{
        struct das_overlay loader = DAS_OVERLAY_INIT;
        struct dsh_overlay_start request;
        int rc;

        request.operation = DSH_OVERLAY_CLASSIFY;
        request.state = st;
        request.line = line;
        request.plan = plan;
        request.argc = argc;
        request.argv = argv;
        request.envp = envp;
#ifdef DAS_OVL_CHAIN
        if (das_overlay_open_chain(&loader, bundle_path,
            das_overlay_manifest, das_overlay_window,
            DSH_OVERLAY_WINDOW,
            (unsigned int)(dsh_interactive_manifest[3] & 0777777UL)) != 0)
                goto fail;
#else
        if (das_overlay_open(&loader, bundle_path,
            das_overlay_manifest, das_overlay_window,
            DSH_OVERLAY_WINDOW) != 0)
                goto fail;
#endif
        if (dsh_overlay_reserve_streams(&loader) != 0 ||
            das_overlay_call(&loader, 0U, &request, &rc) != 0)
                goto close_fail;
        if (rc != DSH_OK) {
                (void)das_overlay_close(&loader);
                return rc;
        }
        /* Classification did not allocate. Future optional windows can
         * reserve their fixed BRK address here. The same INIT image is
         * still active, so applying the plan performs no overlay read. */
#ifdef DSH_DYNAMIC_INTERACTIVE
        if ((plan->login || plan->interactive) &&
            dsh_interactive_reserve() != 0)
                goto close_fail;
#endif
        request.operation = DSH_OVERLAY_APPLY;
        if (das_overlay_call(&loader, 0U, &request, &rc) != 0 ||
            rc != DSH_OK)
                goto close_fail;
        if (das_overlay_call(&loader, 1U, 0, &rc) != 0 ||
            rc != DSH_OK)
                goto close_fail;
#ifdef DAS_OVL_CHAIN
        if ((plan->login || plan->interactive) &&
            dsh_interactive_load(&loader) != 0)
                goto close_fail;
#endif
        if (das_overlay_close(&loader) != 0)
                goto fail;
        /* No later replacement is possible: the parser is now immutable
         * resident code, verified by the loader, with no open bundle fd. */
        parser_entry = (int (*)(void *))(das_overlay_window +
            das_overlay_manifest[DAS_OVL_HEADER +
            DAS_OVL_RECORD + 2U]);
#if defined(DSH_DYNAMIC_INTERACTIVE) && !defined(DAS_OVL_CHAIN)
        if ((plan->login || plan->interactive) &&
            dsh_interactive_load() != 0)
                goto fail;
#endif
        return DSH_OK;

close_fail:
        (void)das_overlay_close(&loader);
fail:
        (void)u_puts(2, "DSH: OVERLAY");
        (void)u_crlf(2);
        return DSH_ERROR;
}

/* Forward a bounded flat lexer request to the published parser overlay. */
int
dsh_lex_flat(const struct dsh_line *line,
    unsigned int max_tokens, unsigned int *ntokens, int *errpos, kword_t *payload, unsigned int *words)
{
        struct dsh_overlay_parse r;

        r.operation = DSH_OVERLAY_LEX;
        r.request.lex.line = line;
        r.request.lex.capacity = max_tokens;
        r.request.lex.used = ntokens;
        r.request.lex.errpos = errpos;
        r.request.lex.payload = payload;
        r.request.lex.words = words;
        return (*parser_entry)(&r);
}

/*
 * Forward a bounded postfix parse request to the pinned parser without the
 * optional diagnostic structure.
 */
int
dsh_parse_postfix(const kword_t *tokens, unsigned int ntokens,
    kword_t *body, unsigned int capacity, unsigned int max_nodes,
    unsigned int *root, unsigned int *used, unsigned int *arg_used,
    unsigned int *words, struct dsh_parse_diag *diag, kword_t *scratch)
{
        struct dsh_overlay_parse r;

        (void)diag;
        r.operation = DSH_OVERLAY_PARSE;
        r.request.parse.tokens = tokens;
        r.request.parse.count = ntokens;
        r.request.parse.body = body;
        r.request.parse.capacity = capacity;
        r.request.parse.max_nodes = max_nodes;
        r.request.parse.root = root;
        r.request.parse.used = used;
        r.request.parse.arg_used = arg_used;
        r.request.parse.words = words;
        r.request.parse.scratch = scratch;
        return (*parser_entry)(&r);
}
