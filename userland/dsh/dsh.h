#ifndef DAIMOS_DSH_H
#define DAIMOS_DSH_H

#include "u.h"

/* Feature policy only affects interactive input, never shell grammar. */
#ifndef DSH_ENABLE_EDITOR
#define DSH_ENABLE_EDITOR 1
#endif
#ifndef DSH_ENABLE_HISTORY
#define DSH_ENABLE_HISTORY 0
#endif
#ifndef DSH_ENABLE_COMPLETION
#define DSH_ENABLE_COMPLETION 1
#endif
#if (DSH_ENABLE_EDITOR != 0 && DSH_ENABLE_EDITOR != 1) || \
    (DSH_ENABLE_HISTORY != 0 && DSH_ENABLE_HISTORY != 1) || \
    (DSH_ENABLE_COMPLETION != 0 && DSH_ENABLE_COMPLETION != 1)
#error DSH feature switches must be 0 or 1
#endif

#define DSH_S6_CHARS_PER_WORD 6U
#define DSH_S6_MAX_CHARS      64U
#define DSH_S6_MAX_WORDS      11U
#define DSH_LINE_MAX_CHARS    180U
#define DSH_LINE_MAX_WORDS     30U
#define DSH_MAX_ARGS           SYS_RUN_ARG_MAX
#define DSH_MAX_VARS           64U
#define DSH_MAX_ALIASES         8U
#define DSH_MAX_JOBS            4U
#define DSH_MAX_FUNCS           4U
#define DSH_FUNC_MAX_NODES      8U
#define DSH_FUNC_MAX_CALLS      3U
#define DSH_SCRIPT_MAX_TOKENS  32U

#define DSH_OK                  0
#define DSH_E_ARG              -1
#define DSH_E_RANGE            -2
#define DSH_E_CHAR             -3
#define DSH_E_LONG             -4
#define DSH_E_OVERFLOW         -5
#define DSH_E_SYNTAX           -6
#define DSH_ERROR               2
#define DSH_NOT_FOUND         127

struct dsh_s6 {
        unsigned int len;
        kword_t words[DSH_S6_MAX_WORDS];
};

/* Two 32-bit lanes in native 36-bit words. Shift counts stay below
 * 32 on both native and hosted builds, including character 63. */
/* A quoted word with no quoted characters (e.g. I''F) needs a
 * lexical marker for source emission. Bit 35 is outside both character
 * lanes; expansion and wildcard matching ignore it. */
#define DSH_MASK_EMPTY_QUOTE 0400000000000UL

struct dsh_mask {
        kword_t bits[2];
};

void dsh_mask_clear(struct dsh_mask *m);
void dsh_mask_set(struct dsh_mask *m, unsigned int pos);
int dsh_mask_test(const struct dsh_mask *m, unsigned int pos);

struct dsh_token {
        int type;
        struct dsh_s6 text;
        struct dsh_mask literal_mask;
        struct dsh_mask quote_mask;
};

/* Compact token records: counted SIXBIT length in RH, token type and
 * sparse mask-lane flags in LH. One pointer per logical token. */
typedef kword_t *dsh_record;
#define DSH_RECORD_TYPE_SHIFT 18U
#define DSH_RECORD_MASK_SHIFT 23U
#define DSH_RECORD_LEN(t) ((unsigned int)((t)[0] & 0777777UL))
unsigned int dsh_record_words(const kword_t *record);
/* Count, or copy forwards into a disjoint or lower-address record. */
unsigned int dsh_record_copy(const kword_t *record, kword_t *dst);
unsigned int dsh_record_pack(const struct dsh_token *value, kword_t *out);
void dsh_record_unpack(const kword_t *record, struct dsh_token *value);

struct dsh_line {
        unsigned int len;
        kword_t words[DSH_LINE_MAX_WORDS];
};

/* Native dsh_var_pdp6.s descriptor layout. Payload is the used
 * SIXBIT name words followed by the used value words. */
#define DSH_VAR_LENGTH_MASK 0177UL
#define DSH_VAR_VALUE_SHIFT 7U
#define DSH_VAR_EXPORTED 0200000000000UL

struct dsh_var {
        kword_t meta;
        kword_t *payload;
};

struct dsh_alias {
        struct dsh_s6 name;
        struct dsh_s6 value;
};

struct dsh_job {
        unsigned int pgrp;
        unsigned int last_pid;
        unsigned int remaining;
        kword_t meta;
        struct dsh_s6 command;
};

struct dsh_state {
        struct dsh_var vars[DSH_MAX_VARS];
        /* Null slots consume no heap; slot numbers remain stable. */
        struct dsh_alias *aliases[DSH_MAX_ALIASES];
        struct dsh_job *jobs[DSH_MAX_JOBS];
        struct dsh_s6 identity;
        const struct dsh_s6 *arg0;
        /* Exactly one argument view is active: native startup records
         * or a borrowed expanded argv owned by the active evaluator. */
        const struct dsh_s6 *args;
        kword_t **counted_args;
        unsigned int argc;
        unsigned int status;
        unsigned int shell_pgrp;
        unsigned int tty_attached;
        unsigned int interactive;
        unsigned int exit_requested;
        unsigned int exit_status;
        unsigned int return_requested;
        unsigned int return_status;
        unsigned int call_depth;
        unsigned int job_serial;
};

struct dsh_script {
        dsh_record *tokens;
        unsigned int words;
        unsigned int ntokens;
        unsigned int depth;
};

#define DSH_SCRIPT_INIT { 0, 0U, 0U, 0U }

void dsh_s6_clear(struct dsh_s6 *s);
void dsh_line_clear(struct dsh_line *line);
int dsh_s6_append(struct dsh_s6 *s, int ch);
int dsh_s6_get(const struct dsh_s6 *s, unsigned int pos);
int dsh_s6_copy(struct dsh_s6 *dst, const struct dsh_s6 *src);
int dsh_s6_eq_text(const struct dsh_s6 *s, const char *text);
int dsh_s6_pack(const struct dsh_s6 *s, kword_t *dst, unsigned int words);
int dsh_s6_from_counted(struct dsh_s6 *dst, const kword_t *src);
int dsh_s6_put(int fd, const struct dsh_s6 *s);
int dsh_line_get(const struct dsh_line *line, unsigned int pos);

void dsh_state_init(struct dsh_state *st, int argc, kword_t **argv,
    kword_t **envp);
int dsh_var_set(struct dsh_state *st, const struct dsh_s6 *name,
    const struct dsh_s6 *value, int exported);
int dsh_var_unset(struct dsh_state *st, const struct dsh_s6 *name);
const struct dsh_s6 *dsh_var_get(const struct dsh_state *st,
    const struct dsh_s6 *name);
int dsh_var_at(const struct dsh_state *st, unsigned int slot,
    struct dsh_s6 *name, struct dsh_s6 *value);
int dsh_expand_mask(const struct dsh_state *st, const struct dsh_s6 *in,
    const struct dsh_mask *literal_mask, struct dsh_s6 *out);
int dsh_expand_quoted(const struct dsh_state *st, const struct dsh_s6 *in,
    const struct dsh_mask *literal_mask,
    const struct dsh_mask *quote_mask, struct dsh_s6 *out,
    struct dsh_mask *out_quote_mask);
int dsh_complete_external(struct dsh_state *st, int mode,
    const struct dsh_s6 *word, struct dsh_s6 *match);
int dsh_execute_line(struct dsh_state *st, const struct dsh_line *line,
    struct dsh_script *script);
int dsh_execute_file(struct dsh_state *st, const struct dsh_s6 *path);
/* Reset an initialized script; release any unfinished token arena. */
void dsh_script_init(struct dsh_script *script);
void dsh_script_workspace_set(struct dsh_script *script);
int dsh_script_feed(struct dsh_state *st, struct dsh_script *script,
    const struct dsh_line *line, int *status, unsigned int *need_more);
int dsh_script_finish(struct dsh_state *st, struct dsh_script *script,
    int *status);

#endif
