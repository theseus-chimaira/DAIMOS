#ifndef DAIMOS_DSH_H
#define DAIMOS_DSH_H

#include "u.h"

/* Profile policy: minimal omits selected optional language features. */
#ifndef DSH_MINIMAL_PROFILE
#define DSH_MINIMAL_PROFILE 0
#endif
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
#define DSH_RUN_LOCAL_WORDS    40U
#define DSH_MAX_ARGS           SYS_RUN_ARG_MAX
#define DSH_ARGV_ARENA_V316_WORDS 1U
void dsh_argv_extra_init_v316(kword_t *);
#define DSH_MAX_VARS           64U
#define DSH_MAX_ALIASES         8U
#define DSH_MAX_JOBS            2U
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
/* Decode only the four sparse mask lanes. The text remains borrowed
 * from the original record. masks[0] is literal, masks[1] is quote. */
void dsh_record_masks(const kword_t *record, struct dsh_mask masks[2]);

struct dsh_line {
        unsigned int len;
        kword_t words[DSH_LINE_MAX_WORDS];
};

/* Native descriptor: LH holds occupancy/export flags and two seven-bit
 * lengths; RH holds the 18-bit heap pointer. Zero denotes a free slot.
 * Hosted tests retain a full host pointer without truncating it. */
#define DSH_VAR_LENGTH_MASK 0177UL
#define DSH_VAR_NAME_SHIFT 18U
#define DSH_VAR_VALUE_SHIFT 25U
#define DSH_VAR_EXPORTED 0200000000000UL
#define DSH_VAR_LOCAL    0040000000000UL
#define DSH_VAR_HIDDEN   0100000000000UL

struct dsh_var {
        kword_t meta;
#if !defined(__PDP10__) && !defined(__COMPILER_KCC__)
        kword_t *payload;
#endif
};

#if defined(__PDP10__) || defined(__COMPILER_KCC__)
#define DSH_VAR_PAYLOAD(v) ((kword_t *)(unsigned long)((v)->meta & 0777777UL))
typedef char dsh_var_native_word_check[
    sizeof(struct dsh_var) == sizeof(kword_t) ? 1 : -1];
#else
#define DSH_VAR_PAYLOAD(v) ((v)->payload)
#endif

/* NAME=VALUE is bounded to 64 characters. Two counted records
 * need at most 12 payload words and two headers in total. Keep
 * fixed pair capacity so replacement never requires allocation. */
#define DSH_ALIAS_PAIR_WORDS 14U

/* Native process IDs/groups fit eight bits; pipeline admission is at
 * most eight stages. The job status/state/TTY metadata uses 14 bits.
 * These are existing bounds, not smaller resource limits. */
#if DSH_MINIMAL_PROFILE && defined(__PDP10__) && !defined(__COMPILER_KCC__)
#define DSH_PACKED_STATE_V371 1
#endif
struct dsh_job_progress {
#ifdef DSH_PACKED_STATE_V371
        unsigned int pgrp : 8;
        unsigned int last_pid : 8;
        unsigned int remaining : 4;
        unsigned int meta : 14;
#else
        unsigned int pgrp;
        unsigned int last_pid;
        unsigned int remaining;
        kword_t meta;
#endif
};

struct dsh_job {
        struct dsh_job_progress progress;
        kword_t label[2];
};

struct dsh_state {
#ifdef DSH_PACKED_STATE_V371
        /* Four stable 16-slot chunks. Even chunk pointers occupy the
         * left halfword; odd chunk pointers occupy the right halfword.
         * Empty slots are searched in their original numeric order. */
        kword_t vars[2];
#else
        struct dsh_var vars[DSH_MAX_VARS];
#endif
        /* Null slots consume no heap; slot numbers remain stable. */
        kword_t *aliases[DSH_MAX_ALIASES];
        struct dsh_job *jobs[DSH_MAX_JOBS];
#ifdef DSH_PACKED_STATE_V371
        /* Borrow the admitted counted startup record, or the worker's
         * own decoded snapshot. Both owners outlive shell evaluation. */
        const kword_t *identity;
#else
        struct dsh_s6 identity;
#endif
        /* Borrowed plain counted records, owned by startup or evaluator. */
        kword_t **counted_args;
#ifdef DSH_PACKED_STATE_V371
        unsigned int status;
        /* One 36-bit word: existing RUN argc <=24, pgrp <=255,
         * four booleans, two exit codes, call depth 0..3,
         * and the most recent of the two job slots. */
        unsigned int argc : 5;
        unsigned int shell_pgrp : 8;
        unsigned int tty_attached : 1;
        unsigned int interactive : 1;
        unsigned int exit_requested : 1;
        unsigned int exit_status : 8;
        unsigned int return_requested : 1;
        unsigned int return_status : 8;
        unsigned int call_depth : 2;
        unsigned int job_recent_v219 : 1;
#else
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
        unsigned int job_recent_v219;
#endif
        struct dsh_job job_storage_v220[DSH_MAX_JOBS];
};

#ifdef DSH_PACKED_STATE_V371
static inline const struct dsh_var *
dsh_var_at_v383(const struct dsh_state *st, unsigned int i)
{
        kword_t pair = st->vars[i >> 5U];
        unsigned int addr = (unsigned int)((i & 16U ? pair : pair >> 18U) & 0777777UL);
        const struct dsh_var *chunk = (const struct dsh_var *)(unsigned long)addr;
        return chunk ? chunk + (i & 15U) : 0;
}
#else
#define dsh_var_at_v383(st,i) (&(st)->vars[i])
#endif

struct dsh_script {
        kword_t *tokens; /* Consecutive packed records, owned by the script. */
};

#define DSH_SCRIPT_INIT { 0 }

void dsh_s6_clear(struct dsh_s6 *s);
/* Script feed owns packed tokens before evaluation. Completion uses
 * only local scratch and never enters the executor while editing. */
/* No scratch member is live across a recursive descent. */
struct dsh_glob_scratch_v233 {
        struct dsh_s6 name;
        union {
                struct vfs_dirent ent;
                struct vfs_stat stbuf;
        } io;
        kword_t record[U_PATH_WORDS];
};

union dsh_transient_v43 {
        struct dsh_line line;
        kword_t run[DSH_RUN_LOCAL_WORDS];
        struct dsh_glob_scratch_v233 glob;
};
extern union dsh_transient_v43 dsh_transient_v43;
#define dsh_input_line (dsh_transient_v43.line)

struct u_text_reader;
int dsh_read_line_fd_v329(int fd);
void dsh_line_clear(struct dsh_line *line);
int dsh_s6_append(struct dsh_s6 *s, int ch);
/* Append significant characters from a disjoint source to a cleared/
 * canonical destination. On overflow append only the fitting prefix.
 * Counted input may carry token metadata and up to 66 text-reader chars. */
int dsh_s6_append_s6(struct dsh_s6 *dst, const struct dsh_s6 *src);
int dsh_s6_append_record(struct dsh_s6 *dst, const kword_t *src);
int dsh_record_get(const kword_t *record, unsigned int pos);
int dsh_s6_get(const struct dsh_s6 *s, unsigned int pos);
int dsh_s6_copy(struct dsh_s6 *dst, const struct dsh_s6 *src);
/* Compare counted lengths and significant SIXBIT bits only. The record
 * may have only the used words; its header must be a plain length. */
int dsh_s6_equal(const struct dsh_s6 *a, const struct dsh_s6 *b);
int dsh_s6_equal_record(const struct dsh_s6 *s, const kword_t *record);
int dsh_s6_eq_text(const struct dsh_s6 *s, const char *text);
int dsh_s6_pack(const struct dsh_s6 *s, kword_t *dst, unsigned int words);
int dsh_s6_from_counted(struct dsh_s6 *dst, const kword_t *src);
int dsh_s6_put(int fd, const struct dsh_s6 *s);
int dsh_line_get(const struct dsh_line *line, unsigned int pos);

void dsh_state_init(struct dsh_state *st, int argc, kword_t **argv,
    kword_t **envp);
/* Native counted-record entry. Both lengths must be plain and bounded;
 * the payloads remain borrowed only through synchronous store. */
/* Raw SIXBIT ranges are borrowed only during these calls. */
int dsh_copy_range_v200(struct dsh_s6 *,const kword_t *,unsigned int,unsigned int);
int dsh_find_equal_v232(const kword_t *,unsigned int);
int dsh_split_assignment_v232(const kword_t *,unsigned int,unsigned int,
    struct dsh_s6 *,struct dsh_s6 *);
int dsh_var_set_counted_v213(struct dsh_state *,const kword_t *,
    const kword_t *,int);
int dsh_var_set(struct dsh_state *st, const struct dsh_s6 *name,
    const struct dsh_s6 *value, int exported);
/* LOCAL uses the same lookup and replacement primitive as assignment.
 * The caller validates the operands and retains the old descriptor. */
struct dsh_var *dsh_var_slot_v208(struct dsh_state *,const struct dsh_s6 *);
int dsh_var_shadow_v208(struct dsh_var *,const struct dsh_s6 *,
    const struct dsh_s6 *);
int dsh_var_unset(struct dsh_state *st, const struct dsh_s6 *name);
/* Shell assignment, including special-variable cursor reset. */
int dsh_assign_var(struct dsh_state *st, const struct dsh_s6 *name,
    const struct dsh_s6 *value, int exported);
/* Borrow a visible value until its binding is changed. Empty values
 * return a nonnull pointer with length zero; a missing/hidden value
 * returns NULL. The view has no counted header or unused padding. */
const kword_t *dsh_var_view_v209(const struct dsh_state *,
    const struct dsh_s6 *, unsigned int *);
int dsh_s6_append_words_v209(struct dsh_s6 *, unsigned int,
    const kword_t *);
int dsh_expand_record(struct dsh_state *st, const kword_t *record,
    struct dsh_s6 *out, struct dsh_mask *out_quote_mask);
/* Expand a stored prompt template, with a virtual PWD and escaped dollars. */
#if !DSH_MINIMAL_PROFILE
int dsh_expand_prompt(struct dsh_state *st,
    const struct dsh_s6 *pattern, struct dsh_s6 *out);
#endif
#if DSH_ENABLE_COMPLETION
int dsh_complete(int mode, const struct dsh_s6 *word, struct dsh_s6 *match);
int dsh_candidate_v193(const struct dsh_s6 *word,const struct dsh_s6 *candidate,
    struct dsh_s6 *match,unsigned int start,int found,int directory);
int dsh_complete_command_v193(const struct dsh_s6 *word,struct dsh_s6 *match);
int dsh_complete_path_v193(unsigned int kind,const struct dsh_s6 *word,
    struct dsh_s6 *match);
int dsh_complete_line_v193(const struct dsh_line *line,struct dsh_s6 *word,
    struct dsh_s6 *match);
#endif
/* Shared private FILE ownership, including optional interactive clients. */
int dsh_fd_open(kword_t *path, unsigned int flags);
int dsh_fd_close(int fd);
int dsh_fd_status(struct dsh_state *st, int rc);
#define dsh_trap_collect() 0
#define dsh_trap_poll(st) ((void)(st),0)
int dsh_trap_finish(struct dsh_state *st, int status);
int dsh_execute_line(struct dsh_state *st, const struct dsh_line *line,
    struct dsh_script *script);
int dsh_execute_file(struct dsh_state *st, const struct dsh_s6 *path);
/* Reset an initialized script; release any unfinished token arena. */
void dsh_script_init(struct dsh_script *script);
void dsh_script_workspace_set(struct dsh_script *script);
/* Private reader state. Mode 0 stdin/file, 1 tty, 2 single line. */
struct dsh_pull_v217 {
        struct dsh_state *st;
        struct dsh_script *script;
        int fd;
        const struct dsh_line *line;
        int mode,read_rc;
};
int dsh_pull_line_v217(struct dsh_pull_v217 *);
int dsh_script_pull_fd_v329(struct dsh_state *,struct dsh_script *,
    const struct dsh_line *,int,int,int *,int *);

int dsh_charclass_v234(int ch);
int dsh_name_char_v269(int ch,int first);
void dsh_diag_line_v235(const char *);
#endif

#include "dsh_bounded_s6_v334.h"
