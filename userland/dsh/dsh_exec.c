/* DSH command evaluation, descriptor ownership, launch packets, job control
 * and script execution over counted SIXBIT and postfix records. */

#include "dsh.h"

/* Plain counted SIXBIT literals; equality ignores unused tail bits. */
static const kword_t dsh_word_dash[]={01UL,0150000000000UL};
static const kword_t dsh_word_end_options[]={02UL,0151500000000UL};
static const kword_t dsh_word_verbose[]={02UL,0156600000000UL};
static const kword_t dsh_word_alias[]={05UL,0415451416300UL};
static const kword_t dsh_word_exit[]={04UL,0457051640000UL};
static const kword_t dsh_word_optarg[]={06UL,0576064416247UL};
static const kword_t dsh_word_optind[]={06UL,0576064515644UL};
#include "dsh_lex.h"
#include "dsh_postfix.h"
#if !DSH_MINIMAL_PROFILE
static int dsh_here_valid(const kword_t *);
#endif
#include "dsh_pipe_ir.h"
#include "text.h"
#include "dsh_heap.h"
#include "dsh_interactive.h"
#include "s6_getopt.h"


#define DSH_REC_WORDS (DSH_S6_MAX_WORDS + 1U)
#define DSH_RUN_WORDS 192U
/* Internal launch mode; never sent as a RUN process-group flag. */
#define DSH_REPLACE 3U
#define DSH_PIPE_MAX_STAGES ((DSH_PARSE_MAX_NODES + 1U) / 2U)

#define DSH_JOB_STATUS_MASK      0377UL
#define DSH_JOB_STATE_SHIFT      8U
#define DSH_JOB_STATE_MASK       03UL
#define DSH_JOB_TTY_SHIFT       10U
#define DSH_JOB_TTY_MASK         017UL
#define DSH_JOB_TTY_NONE         017U
#define DSH_JOB_SERIAL_SHIFT    14U
#define DSH_JOB_SERIAL_MASK 0777777UL

#define DSH_JOB_RUNNING           0U
#define DSH_JOB_STOPPED           1U
#define DSH_JOB_DONE              2U

/* Short requests and synchronous path operations share fixed scratch.
 * Wide RUN requests allocate only their preflight size, never 192 words
 * unconditionally. No nested shell evaluation occurs while it is live. */
#define dsh_run_block (dsh_transient.run)
/* Path syscalls and RUN consume their input synchronously. A path record
 * is never live while constructing the RUN request (path is an s6 value). */
#define dsh_path_record dsh_run_block
/* AST memory is acquired for the actual parse, not charged to every shell
 * process at EXEC time.  Nested evaluation retains its own live arena. */
static unsigned int dsh_nodes_active;
static unsigned int dsh_pipeline_worker_active;
#if DSH_MINIMAL_PROFILE
/* Top-level background group worker: separate from pipeline TTY rules. */
static unsigned int dsh_background_group_active;
#endif
#if DSH_MINIMAL_PROFILE
static int dsh_launch_pipeline_worker_minimal(struct dsh_state *,unsigned int,
    kword_t **,unsigned int,unsigned int,int *,int);
#define dsh_launch_pipeline_worker(st,argc,argv,mode,pgrp,pid,builtin,body,words) \
        dsh_launch_pipeline_worker_minimal(st,argc,argv,mode,pgrp,pid,builtin)
#else
static int dsh_launch_pipeline_worker(struct dsh_state *,unsigned int,
    kword_t **,unsigned int,unsigned int,int *,int,const kword_t *,unsigned int);
#endif
static struct dsh_script *dsh_script_workspace;

/* Low 16 bits track executor-owned FILEs, not inherited descriptors.
 * A failed standard-stream rollback sets the spare bit. The evaluator
 * then terminates instead of executing another command with damaged FDs. */
#define DSH_FD_BROKEN 0200000U
static unsigned int dsh_owned_fds;

/*
 * Mark a successful descriptor acquisition as executor-owned and return the
 * descriptor unchanged.
 */
static int
dsh_fd_own(int fd)
{
        if (fd >= 0)
                dsh_owned_fds |= 1U << fd;
        return fd;
}

/*
 * Close a descriptor, clear its ownership bit on success and mark failed
 * standard-stream closure as fatal to continued evaluation.
 */
int
dsh_fd_close(int fd)
{
        int rc = dsys_close(fd);
        if (rc == 0)
                dsh_owned_fds &= ~(1U << fd);
        else if (fd < 3)
                dsh_owned_fds |= DSH_FD_BROKEN;
        return rc;
}

/* OPEN/DUP/PIPE use the lowest free slot. Keep private descriptors
 * above stderr even when the caller inherited a closed standard stream.
 * DUP2(fd,fd) is a nonmutating descriptor-presence check. The shell is
 * single-threaded, so an absent slot remains absent until our DUP2. */
static int
dsh_fd_private(int fd)
{
        int dest;

        dsh_fd_own(fd);
        if (fd < 0 || fd >= 3)
                return fd;
        for (dest = 3; dest < 16; ++dest)
                if (dsys_dup2(dest, dest) < 0)
                        break;
        if (dest < 16 && dsys_dup2(fd, dest) == dest) {
                dsh_fd_own(dest);
                if (dsh_fd_close(fd) == 0)
                        return dest;
                (void)dsh_fd_close(dest);
        } else
                (void)dsh_fd_close(fd);
        return -1;
}

/*
 * Open a path as a private descriptor, refusing acquisition after a
 * standard-stream rollback failure.
 */
int
dsh_fd_open(kword_t *path, unsigned int flags)
{
        if (dsh_owned_fds & DSH_FD_BROKEN)
                return -1;
        return dsh_fd_private(dsys_open(path, flags));
}

/*
 * Duplicate a descriptor and move the copy above the standard streams if
 * necessary.
 */
static int
dsh_fd_dup(int fd)
{
        return dsh_fd_private(dsys_dup(fd));
}

/*
 * Acquire both pipe ends as private descriptors, cleaning up partial
 * acquisition failures and returning the packed read/write pair.
 */
static kword_t
dsh_fd_pipe(void)
{
        kword_t pair;
        int r, w;
        if (dsh_owned_fds & DSH_FD_BROKEN)
                return (kword_t)-1;
        pair = dsys_pipe();
        if (pair == (kword_t)-1)
                return pair;
        r = (int)(pair >> 18U);
        w = (int)(pair & 0777777UL);
        dsh_fd_own(w);
        r = dsh_fd_private(r);
        if (r < 0) {
                (void)dsh_fd_close(w);
                return (kword_t)-1;
        }
        w = dsh_fd_private(w);
        if (w < 0) {
                (void)dsh_fd_close(r);
                return (kword_t)-1;
        }
        return ((kword_t)r << 18U) | (kword_t)w;
}

/*
 * Convert a broken standard-stream state into a shell exit request;
 * otherwise preserve the supplied status.
 */
int
dsh_fd_status(struct dsh_state *st, int rc)
{
        if (dsh_owned_fds & DSH_FD_BROKEN) {
                st->exit_requested = 1U;
                st->exit_status = DSH_ERROR;
                return DSH_ERROR;
        }
        return rc;
}


/*
 * Locate the indexed counted argument record within a validated postfix
 * node.
 */
static const kword_t *
ir58_arg(const kword_t *node, unsigned int i)
{
        node=PF62_START(node);
        while(i--)
                node += dsh_record_words(node);
        return node;
}

struct dsh_function_store {
        /* Counted name follows the postfix root. Null means free.
         * The preceding root owns the span and node count, so neither
         * a second allocation pointer nor a cached count is needed. */
        const kword_t *name;
};

static struct dsh_function_store dsh_functions[DSH_MAX_FUNCS];
/* Function definitions are optional: no persistent IR before first DEF. */
static unsigned int dsh_function_nodes_used;

static int dsh_wild_match(const struct dsh_s6 *value,
    const struct dsh_s6 *pattern, const struct dsh_mask *quote_mask,
    int first, int last);
static int dsh_job_admit(struct dsh_state *st);
static int dsh_job_store(struct dsh_state *st,
    const struct dsh_job_progress *progress,const kword_t *command);
static int dsh_builtin_jobs(struct dsh_state *st, unsigned int argc);
static int dsh_builtin_job_control(struct dsh_state *,unsigned int,kword_t **,int);
static int dsh_execute_counted_file(struct dsh_state *st, kword_t *path);
static int dsh_exec_node(struct dsh_state *st,
    const kword_t *root);

/* Definitions fill the first vacant slot and never delete a slot.
 * Replacement publishes only after successful allocation and copy.
 * The occupied slots therefore form a dense prefix. Return a match
 * or its vacant insertion slot; lookup-only callers check the name. */
static struct dsh_function_store *
dsh_find_function(const struct dsh_s6 *name)
{
        struct dsh_function_store *slot;
        for (slot = dsh_functions; slot != dsh_functions+DSH_MAX_FUNCS; ++slot) {
                if (!slot->name)
                        return slot;
                if (dsh_s6_equal_record(name, slot->name))
                        return slot;
        }
        return 0;
}

/* Both definitions and admitted worker functions own exactly one
 * postfix body plus a plain counted name. Publish only after copying. */
static int
dsh_store_function(struct dsh_function_store *slot,
    const kword_t *root,const kword_t *name)
{
        int words=PF62_SPAN(*root), needed=PF62_COUNT(*root);
        int old=slot->name?PF62_COUNT(slot->name[-1]):0;
        const kword_t *start=PF62_START(root);
        kword_t *body;
        int i;

        if((unsigned int)((int)dsh_function_nodes_used-old+needed)>
            DSH_FUNC_MAX_NODES)
                return DSH_ERROR;
        body=dsh_heap_alloc(words+dsh_record_words(name));
        if(!body) return DSH_ERROR;
        for(i=0;i<words;++i) body[i]=start[i];
        (void)dsh_record_copy(name,body+words);
        if(old) dsh_heap_free((kword_t *)PF62_START(slot->name-1));
        slot->name=body+words;
        dsh_function_nodes_used=dsh_function_nodes_used-old+needed;
        return 0;
}

/*
 * Decode a function definition and store its body, refusing replacement of
 * an existing definition during an active function call.
 */
static int
dsh_define_function(struct dsh_state *st,const kword_t *n)
{
        struct dsh_s6 name;
        const kword_t *root;
        struct dsh_function_store *slot;
        if(!PF62_ARGC(*n) || !(root=pf62_child(n,0U)) ||
            dsh_s6_from_counted(&name,ir58_arg(n,0))) return DSH_ERROR;
        slot=dsh_find_function(&name);
        if(!slot || (slot->name && st->call_depth)) return DSH_ERROR;
        return dsh_store_function(slot,root,(const kword_t *)&name);
}

/* Loop control is local to the active script/function frame. A positive
 * request breaks N loops; a negative request continues the Nth loop.
 * Every crossed loop consumes exactly one level. No nonlocal jump can
 * bypass an evaluator's FILE, argv, or script cleanup. */
static unsigned int dsh_loop_depth;
static int dsh_loop_request;

/* Test whether exit, return or loop control is pending. */
static int
dsh_flow_pending(const struct dsh_state *st)
{
        return st->exit_requested || st->return_requested || dsh_loop_request;
}

/* 0: ordinary evaluation, 1: continue this loop, -1: leave this loop. */
static int
dsh_loop_flow(const struct dsh_state *st)
{
        if (st->exit_requested || st->return_requested)
                return -1;
        if (dsh_loop_request < 0)
                return ++dsh_loop_request == 0 ? 1 : -1;
        if (dsh_loop_request > 0) {
                --dsh_loop_request;
                return -1;
        }
        return 0;
}

/* Four explicit locals per function frame; saved descriptors own their
 * original payloads until unwind. An unset local reserves its slot and
 * name, so restoration never allocates and cannot fail under pressure. */
#define DSH_LOCAL_MAX 4U
struct dsh_local_save {
        struct dsh_var *slot;
        struct dsh_var old;
};
struct dsh_local_frame {
        unsigned int used;
        /* OPTIND can be declared LOCAL at most once in this frame. */
        unsigned int opt_offset;
        struct dsh_local_save saved[DSH_LOCAL_MAX];
};
static struct dsh_local_frame *dsh_local_frame;
static unsigned int dsh_opt_offset;

/*
 * Release local variable payloads and restore shadowed slots in reverse
 * order, including the saved option cursor.
 */
static void
dsh_local_restore(struct dsh_local_frame *frame)
{
        struct dsh_local_save *save;
        struct dsh_var *var;
        while (frame->used != 0U) {
                save = &frame->saved[--frame->used];
                var = save->slot;
                dsh_heap_free(DSH_VAR_PAYLOAD(var));
                *var = save->old;
        }
        if(frame->opt_offset!=(unsigned int)-1)
                dsh_opt_offset=frame->opt_offset;
}

/* READ, GETOPTS and LOCAL admit the same named-variable grammar.
 * Bare assignment/export retain their existing separate name contract. */
static int
dsh_name_valid(const kword_t *name)
{
        unsigned int i;
        int ch;
        if (!name || !name[0] || name[0]>DSH_S6_MAX_CHARS) return 0;
        for (i=0U;i<name[0];++i) {
                ch=dsh_record_get(name,i);
                if (!dsh_name_char(ch,i==0U)) return 0;
        }
        return 1;
}

/*
 * Create a bounded local variable shadow, saving the previous slot and
 * resetting the option cursor when localizing OPTIND.
 */
static int
dsh_local_set(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        struct dsh_local_frame *frame=dsh_local_frame;
        struct dsh_local_save *save;
        struct dsh_var *var;
        const struct dsh_s6 *name,*value;
        static const kword_t empty[]={0};
        unsigned int i;

        if (!frame || frame->used>=DSH_LOCAL_MAX || argc<2U || argc>3U ||
            !dsh_name_valid(argv[1]))
                return DSH_ERROR;
        name=(const struct dsh_s6 *)argv[1];
        if(argc==3U && argv[2][0]>DSH_S6_MAX_CHARS) return DSH_ERROR;
        value=(const struct dsh_s6 *)(argc==3U?argv[2]:empty);
        var=dsh_var_slot(st,name);
        if (!var) return DSH_ERROR;
        for (i=0U;i<frame->used;++i)
                if (frame->saved[i].slot==var) return DSH_ERROR;
        save=&frame->saved[frame->used];
        save->slot=var;
        save->old=*var;
        if (dsh_var_shadow(var,name,value)) return DSH_ERROR;
        ++frame->used;
        if (dsh_s6_equal_record(name,dsh_word_optind)) {
                frame->opt_offset=dsh_opt_offset;
                dsh_opt_offset=0U;
        }
        return 0;
}

/*
 * Evaluate a stored function with a borrowed argument view and local frame,
 * restoring caller arguments, locals and loop depth on return.
 */
static int
dsh_exec_function(struct dsh_state *st, const struct dsh_function_store *fn,
    unsigned int argc, kword_t **argv)
{
        kword_t **saved_counted;
        unsigned int saved_argc;
        int status;
        unsigned int saved_depth;
        struct dsh_local_frame frame;
        struct dsh_local_frame *saved_frame;

        if (st->call_depth >= DSH_FUNC_MAX_CALLS || argc == 0U)
                return DSH_ERROR;
        saved_argc = st->argc;
        saved_counted = st->counted_args;
        /* The caller owns argv until evaluation returns. SHIFT changes
         * only this view, never the outer argument records. $0 retains
         * the shell or script identity across function calls. */
        st->counted_args = argv + 1U;
        st->argc = argc - 1U;
        frame.used = 0U;
        frame.opt_offset=(unsigned int)-1;
        saved_frame = dsh_local_frame;
        dsh_local_frame = &frame;
        ++st->call_depth;
        st->return_requested = 0U;
        st->return_status = 0U;
        saved_depth = dsh_loop_depth;
        dsh_loop_depth = 0U;
        status = dsh_exec_node(st, fn->name-1U);
        dsh_loop_depth = saved_depth;
        if (st->return_requested) {
                status = (int)st->return_status;
                st->return_requested = 0U;
        }
        dsh_local_restore(&frame);
        dsh_local_frame = saved_frame;
        --st->call_depth;
        st->counted_args = saved_counted;
        st->argc = saved_argc;
        return status;
}

#define DSH_WAIT_INTERRUPTED (-3)

/* A single one-shot EXIT handler in the existing stable function table.
 * Asynchronous process events retain native default behavior. */
static unsigned int dsh_exit_trap;
/*
 * Register or clear the one-shot EXIT handler using a defined function's
 * stable table slot.
 */
static int
dsh_trap_set(struct dsh_state *st,unsigned int argc,kword_t **argv)
{
        struct dsh_s6 name;
        const struct dsh_function_store *fn;
        (void)st;
        if(argc!=3U || dsh_s6_from_counted(&name,argv[1]) ||
            !dsh_s6_equal_record(&name,dsh_word_exit) ||
            dsh_s6_from_counted(&name,argv[2])) return DSH_ERROR;
        if(dsh_s6_equal_record(&name,dsh_word_dash)) dsh_exit_trap=0U;
        else {
                fn=dsh_find_function(&name);
                if(!fn || !fn->name) return DSH_ERROR;
                dsh_exit_trap=(unsigned int)(fn-dsh_functions)+1U;
        }
        return 0;
}

/*
 * Run the pending EXIT handler once and preserve the original exit status
 * unless the handler requests another exit.
 */
int
dsh_trap_finish(struct dsh_state *st,int status)
{
        kword_t *argv[1];
        unsigned int slot=dsh_exit_trap;
        if(st->exit_requested) status=(int)st->exit_status;
        st->exit_requested=0U;
        st->status=(unsigned int)status;
        if(slot) {
                dsh_exit_trap=0;
                argv[0]=(kword_t *)dsh_functions[slot-1U].name;
                (void)dsh_exec_function(st,&dsh_functions[slot-1U],1U,argv);
                dsh_exit_trap=0;
        }
        return st->exit_requested?(int)st->exit_status:status;
}


/* All shell assignments of OPTIND, including an assignment of its current
 * value, reset the partial-option cursor. The scanner itself owns no state. */


static int
dsh_var_publish(const struct dsh_s6 *name,int rc)
{
        if(rc==0 && dsh_s6_equal_record(name,dsh_word_optind)) dsh_opt_offset=0U;
        return rc;
}
/*
 * Assign a shell variable and apply the shared successful-assignment OPTIND
 * reset rule.
 */
int
dsh_assign_var(struct dsh_state *st,const struct dsh_s6 *name,
    const struct dsh_s6 *value,int exported)
{
        return dsh_var_publish(name,dsh_var_set(st,name,value,exported));
}
/*
 * Remove a shell variable and apply the shared successful-update OPTIND
 * reset rule.
 */
static int
dsh_unset_var(struct dsh_state *st,const struct dsh_s6 *name)
{
        return dsh_var_publish(name,dsh_var_unset(st,name));
}

/* Adapt the borrowed shell argument view without copying any payload. */
static const struct s6opt_word *
dsh_opt_word(kword_t **args, unsigned int count,
    unsigned int index, struct s6opt_word *word)
{
        if ((int)index >= (int)count)
                return 0;
        word->len = (unsigned int)args[index][0];
        word->words = args[index] + 1U;
        return word;
}

/* GETOPTS is a shell adapter, not another option scanner. Only publication
 * and diagnostics depend on shell variables and native standard streams. */
/* Emit one complete diagnostic record. Native regular files and word
 * pipes do not accept terminal WRITECHAR text as an S6REC line. */
static const kword_t dsh_diag_unknown_option[]={031UL,0474564576064UL,0633200655653UL,0565767560057UL,0606451575632UL,00UL};
static const kword_t dsh_diag_missing_argument[]={033UL,0474564576064UL,0633200555163UL,0635156470041UL,0624765554556UL,0643200000000UL};
static const kword_t dsh_diag_not_found[]={020UL,0446350320056UL,0576400465765UL,0564432000000UL};
/* CD: CANNOT CHDIR: <path> */
static const kword_t dsh_diag_chdir[]={022UL,0434432004341UL,0565657640043UL,0504451623200UL};
/*
 * Emit a counted diagnostic to stderr, using console text or an S6REC
 * record according to the descriptor.
 */
static void
dsh_diagnostic(const kword_t *prefix,const struct dsh_s6 *suffix)
{
        kword_t rec[1U+(DSH_S6_MAX_CHARS+32U+5U)/6U];
        kword_t tail[DSH_S6_MAX_WORDS];
        unsigned int n=(unsigned int)prefix[0]+suffix->len;
        if(dsys_isatty(2)>=0) {
                (void)u_put_s6(2,prefix);
                (void)dsh_s6_put(2,suffix);
                (void)u_crlf(2);
                return;
        }
        (void)u_text_sink_flush();
        /* The existing join requires canonical padding in both sources. */
        u_s6_slice(tail,suffix->words,0U,suffix->len);
        (void)u_s6_join(rec+1U,prefix+1U,(unsigned int)prefix[0]-1U,
            0U,tail,suffix->len);
        rec[0]=(1UL<<30U)|n;
        (void)u_write_words_all(2,rec,1U+dsh_q6(n+5U));
}

/*
 * Scan the next counted option with the common SIXBIT scanner and update
 * the result variable, OPTARG, OPTIND and partial-option cursor.
 */
static int
dsh_getopts(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        const struct dsh_s6 *name;
        struct dsh_s6 value;
        kword_t special[2];
        struct s6opt_word spec, word, next;
        struct s6opt_result r;
        const kword_t *v;
        unsigned int vlen;
        kword_t **args;
        unsigned int count, index;
        int ch, kind;

        if((int)argc<3 || !dsh_name_valid(argv[2])) return 2;
        name=(const struct dsh_s6 *)argv[2];
        if (dsh_s6_equal_record(name,dsh_word_optind) || dsh_s6_equal_record(name,dsh_word_optarg))
                return 2;
        /* Both special names fit in one packed word. */
        special[0]=6U;
        special[1] = 0576064515644UL;
        v = dsh_var_view(st, (const struct dsh_s6 *)special, &vlen);
        r.offset = v == 0 ? 0U : dsh_opt_offset;
        index = 1U;
        if (v != 0) {
                ch = u_s6_uint(v, vlen, 0U, 10U, DSH_MAX_ARGS + 1U);
                if (ch <= 0)
                        return 2;
                index = (unsigned int)ch;
        }
        args = (int)argc > 3 ? argv + 3U : st->counted_args;
        count = (int)argc > 3 ? argc - 3U : st->argc;
        spec.words = argv[1] + 1U;
        spec.len = (unsigned int)argv[1][0];
        kind = s6_getopt(&spec,
            dsh_opt_word(args, count, index - 1U, &word),
            dsh_opt_word(args, count, index, &next), &r);
        if (kind == S6OPT_BAD)
                return 2;
        index += r.advance;
        dsh_s6_clear(&value);
        if (r.arg.words != 0) {
                value.len = r.arg.len;
                u_s6_slice(value.words, r.arg.words, r.first, r.arg.len);
        } else if (kind == S6OPT_UNKNOWN || kind == S6OPT_MISSING) {
                (void)dsh_s6_append(&value,r.option);
                if (!r.silent) {
                        dsh_diagnostic(kind == S6OPT_UNKNOWN ?
                            dsh_diag_unknown_option : dsh_diag_missing_argument,&value);
                }
                r.option = r.silent && kind == S6OPT_MISSING ? ':' : '?';
        }
        /* A present but empty option value is not an unset OPTARG. */
        special[1] = 0576064416247UL;
        if (r.arg.words != 0 || (r.silent && kind >= S6OPT_UNKNOWN)) {
                if (dsh_var_set(st, (const struct dsh_s6 *)special, &value, -1) != 0)
                        return 2;
        } else if (dsh_var_unset(st, (const struct dsh_s6 *)special) != 0)
                return 2;
        dsh_s6_clear(&value);
        (void)dsh_s6_append(&value, r.option);
        if (dsh_var_set(st, name, &value, -1) != 0)
                return 2;
        special[1] = 0576064515644UL;
#ifdef DSH_NATIVE_RUN
        {
                kword_t digits[3];
                u_uint_s6(digits,(kword_t)index);
                if(dsh_var_set_counted(st,special,digits,-1)!=0) return 2;
        }
#else
        dsh_s6_clear(&value);
        if (index >= 10U)
                (void)dsh_s6_append(&value, '0' + (int)(index / 10U));
        (void)dsh_s6_append(&value, '0' + (int)(index % 10U));
        if (dsh_var_set(st, (const struct dsh_s6 *)special, &value, -1) != 0)
                return 2;
#endif
        dsh_opt_offset = r.offset;
        return kind == S6OPT_END;
}

/* Numeric builtins borrow a validated plain counted argv record. */
static int
dsh_parse_octal(const kword_t *s, unsigned int *vp)
{
        int v;
        if (s[0] > 3U)
                return -1;
        v = u_s6_uint(s+1, (unsigned int)s[0], 0U, 8U, 0777U);
        if (v < 0)
                return -1;
        *vp = (unsigned int)v;
        return 0;
}

/*
 * Parse bounded decimal digits from the specified position in a counted
 * argument.
 */
static int
dsh_parse_uint(const kword_t *s, unsigned int first, unsigned int *vp)
{
        int v;
        /* Preserve the former prefix guard, including the final digit. */
        v = u_s6_uint(s+1, (unsigned int)s[0], first, 10U, 077777U * 10U + 9U);
        if (v < 0)
                return -1;
        *vp = (unsigned int)v;
        return 0;
}

/*
 * Evaluate a source file with inherited or explicit positional arguments
 * and restore the caller's argument view and loop depth.
 */
static int
dsh_builtin_source(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        kword_t **saved_counted;
        unsigned int savedc;
        int rc;
        unsigned int saved_depth;

        if (argc < 2U)
                return 2;
        savedc = st->argc;
        saved_counted = st->counted_args;
        /* Without explicit arguments, inherit the caller's view. In
         * either case the caller's complete view is restored on return. */
        if (argc > 2U) {
                st->counted_args = argv + 2U;
                st->argc = argc - 2U;
        }
        saved_depth = dsh_loop_depth;
        dsh_loop_depth = 0U;
        rc = dsh_execute_counted_file(st, argv[1]);
        dsh_loop_depth = saved_depth;
        st->counted_args = saved_counted;
        st->argc = savedc;
        return rc;
}

/* Keep stable slot indices for listing and replacement. */
static unsigned int
dsh_alias_find(const struct dsh_state *st, const struct dsh_s6 *name)
{
        unsigned int i;

        for (i = 0U; i < DSH_MAX_ALIASES; ++i)
                if (st->aliases[i] != 0 &&
                    dsh_s6_equal_record(name, st->aliases[i]))
                        break;
        return i;
}

/* Plain counted alias records have no quote-mask words. */
static const kword_t *
dsh_alias_value(const kword_t *pair)
{
        return pair+1U+dsh_q6((unsigned int)pair[0]+5U);
}

/* Copy the counted name and value records consecutively into an alias pair. */
static void
dsh_alias_store(kword_t *pair,const kword_t *name,
    const kword_t *value)
{
        unsigned int words=dsh_record_copy(name,pair);
        (void)dsh_record_copy(value,pair+words);
}

/* One authoritative builtin-name table, shared by ordinary execution
 * and the pipeline-child admission check. The enum follows table order. */
enum dsh_builtin_id {
        DSH_BI_ASSIGNMENT = -2, /* pipeline-only language operation */
        DSH_BI_NONE = -1,
        DSH_BI_EXIT,
        DSH_BI_CD,
        DSH_BI_UNSET,
        DSH_BI_EXPORT,
        DSH_BI_UMASK,
        DSH_BI_SHIFT,
        DSH_BI_READ,
        DSH_BI_SOURCE,
        DSH_BI_DOT,
        DSH_BI_RETURN,
        DSH_BI_JOBS,
        DSH_BI_WAIT,
        DSH_BI_FG,
        DSH_BI_BG,
        DSH_BI_ALIAS,
        DSH_BI_EXEC,
        DSH_BI_WHENCE,
        DSH_BI_UNALIAS,
        DSH_BI_COMMAND,
        DSH_BI_GETOPTS,
        DSH_BI_BREAK,
        DSH_BI_CONTINUE,
        DSH_BI_TRAP,
        DSH_BI_LOCAL
};

static const kword_t dsh_builtin_meta[][2] = {
        { 0457051640000UL, 0000000000004UL }, /* EXIT */
        { 0434400000000UL, 0000000000002UL }, /* CD */
        { 0655663456400UL, 0000000000045UL }, /* UNSET */
        { 0457060576264UL, 0000000000046UL }, /* EXPORT */
        { 0655541635300UL, 0000000000005UL }, /* UMASK */
        { 0635051466400UL, 0000000000025UL }, /* SHIFT */
        { 0624541440000UL, 0000000000044UL }, /* READ */
        { 0635765624345UL, 0000000000366UL }, /* SOURCE */
        { 0160000000000UL, 0000000000361UL }, /* . */
        { 0624564656256UL, 0000000000366UL }, /* RETURN */
        { 0525742630000UL, 0000000000364UL }, /* JOBS */
        { 0674151640000UL, 0000000000364UL }, /* WAIT */
        { 0464700000000UL, 0000000000362UL }, /* FG */
        { 0424700000000UL, 0000000000362UL }, /* BG */
        { 0415451416300UL, 0000000000105UL }, /* ALIAS */
        { 0457045430000UL, 0000000000364UL }, /* EXEC */
        { 0675045564345UL, 0000000000366UL }, /* WHENCE */
        { 0655641545141UL, 0630000000107UL }, /* UNALIAS */
        { 0435755554156UL, 0440000000367UL }, /* COMMAND */
        { 0474564576064UL, 0630000000067UL }, /* GETOPTS */
        { 0426245415300UL, 0000000000365UL }, /* BREAK */
        { 0435756645156UL, 0654500000370UL }, /* CONTINUE */
        { 0646241600000UL, 0000000000364UL }, /* TRAP */
        { 0545743415400UL, 0000000000365UL }, /* LOCAL */
};

/*
 * Classify a bounded SIXBIT command name using the shared builtin metadata
 * table.
 */
static int
dsh_builtin_id(const struct dsh_s6 *name)
{
        int len=(int)name->len,shift,i;
        kword_t first,second;
        if(len<1 || len>8) return DSH_BI_NONE;
        first=name->words[0];
        second=(kword_t)len;
        if(len<=6) {
                shift=(int)dsh_mul6((unsigned int)(6-len));
                first=(first>>shift)<<shift;
        } else {
                shift=(int)dsh_mul6((unsigned int)(12-len));
                second|=(name->words[1]>>shift)<<shift;
        }
        for(i=0;i<24;++i)
                if(first==dsh_builtin_meta[i][0] &&
                    second==(dsh_builtin_meta[i][1]&~0360UL))
                        return i;
        return DSH_BI_NONE;
}

/* READ consumes one bounded record, never reads ahead on shared stdin.
 * Validate every destination before consuming input. A single destination
 * receives the original line; multiple destinations split on SIXBIT space.
 * A nonempty terminal partial EOF is assigned with status 1. */
static int
dsh_read_builtin(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        struct dsh_s6 line, value;
        unsigned int i, pos, end, first;
        int ch, status = 0;

        if (argc < 2U || argc > DSH_MAX_ARGS)
                return DSH_ERROR;
        for (i = 1U; i < argc; ++i) {
                if (!dsh_name_valid(argv[i])) return DSH_ERROR;
        }
        if (dsys_isatty(0) < 0) {
                ch = u_text_getpacked_fd(0,line.words,DSH_S6_MAX_WORDS);
                if (ch < 0)
                        return dsh_trap_collect() ? DSH_ERROR : 1;
                if (ch > (int)DSH_S6_MAX_CHARS) return 1;
                line.len = (unsigned int)ch;
        } else {
                dsh_s6_clear(&line);
                for (;;) {
                        ch = dsys_readchar(0);
                        if (ch < 0 || ch == 004) {
                                if (dsh_trap_collect()) return DSH_ERROR;
                                if ((ch != -2 && ch != 004) || !line.len)
                                        return 1;
                                status = 1;
                                break;
                        }
                        if (ch == '\r' || ch == '\n') break;
                        if (ch >= 'a' && ch <= 'z') ch -= 'a' - 'A';
                        /* An out-of-range length is a terminal-only overflow
                         * sentinel. Drain to the boundary before returning. */
                        if (ch >= 040 && ch <= 0137 &&
                            line.len<=DSH_S6_MAX_CHARS &&
                            dsh_s6_append(&line,ch) != 0)
                                line.len=DSH_S6_MAX_CHARS+1U;
                }
                /* Drain oversized terminal lines, including their boundary. */
                if (line.len>DSH_S6_MAX_CHARS) return 1;
        }
        pos=0U;
        end=line.len;
        if(argc==2U)
                return dsh_assign_var(st,(const struct dsh_s6 *)argv[1],&line,0)?1:status;
        while(end && dsh_s6_get(&line,end-1U)==' ') --end;
        ++argv;
        while(--argc) {
                while(pos<end && dsh_s6_get(&line,pos)==' ') ++pos;
                first=pos;
                if(argc==1U) pos=end;
                else {
                        int next=u_s6_find(line.words,end,pos,0U);
                        pos=next<0?end:(unsigned int)next;
                }
                if(dsh_copy_range(&value,line.words,first,pos)) return 1;
                if(dsh_assign_var(st,(const struct dsh_s6 *)*argv++,&value,0)) return 1;
        }
        return status;
}

/* Fixed strings are materialized only for the existing mutable
 * variable/alias API, never for numeric or job-control builtins. */
/* Counted operands are already admitted by the evaluator. Borrow the
 * name directly; only split assignments and owned values need scratch. */
static int
dsh_builtin_variables(struct dsh_state *st,unsigned int argc,
    kword_t **argv,int builtin)
{
        struct dsh_s6 name,value;
        const struct dsh_s6 *word;
        const kword_t *v;
        unsigned int vlen,i;
        int eq;

        if (builtin==DSH_BI_ALIAS && argc==1U) {
                for(i=0U;i<DSH_MAX_ALIASES;++i)
                        if(st->aliases[i]) {
                                (void)u_put_s6(1,st->aliases[i]);
                                (void)u_putc(1,'=');
                                (void)u_put_s6(1,dsh_alias_value(st->aliases[i]));
                                (void)u_crlf(1);
                        }
                return 0;
        }
        if(argc!=2U) return DSH_ERROR;
        word=(const struct dsh_s6 *)argv[1];
        if(!word || word->len>DSH_S6_MAX_CHARS) return DSH_ERROR;
        if(builtin==DSH_BI_UNSET) return dsh_unset_var(st,word)!=0;
        if(builtin==DSH_BI_UNALIAS) {
                i=dsh_alias_find(st,word);
                if(i!=DSH_MAX_ALIASES) {
                        dsh_heap_free(st->aliases[i]);
                        st->aliases[i]=0;
                }
                return 0;
        }
        eq=dsh_find_equal(word->words,word->len);
        if(eq<0 && builtin==DSH_BI_EXPORT) {
                v=dsh_var_view(st,word,&vlen);
                dsh_s6_clear(&value);
                if(v) (void)dsh_s6_append_words(&value,vlen,v);
                return dsh_assign_var(st,word,&value,1)!=0;
        }
        if(eq<0 || (eq==0 && builtin==DSH_BI_ALIAS) ||
            dsh_split_assignment(word->words,word->len,(unsigned int)eq,
                &name,&value)) return DSH_ERROR;
        if(builtin==DSH_BI_EXPORT) return dsh_assign_var(st,&name,&value,1)!=0;
        i=dsh_alias_find(st,&name);
        if(i==DSH_MAX_ALIASES) {
                for(i=0U;i<DSH_MAX_ALIASES;++i)
                        if(!st->aliases[i]) break;
                if(i==DSH_MAX_ALIASES) return 1;
                st->aliases[i]=dsh_heap_alloc(DSH_ALIAS_PAIR_WORDS);
                if(!st->aliases[i]) return 1;
        }
        dsh_alias_store(st->aliases[i],(const kword_t *)&name,
            (const kword_t *)&value);
        return 0;
}

/* All records are validated by the expansion or worker admission path. */
static const struct dsh_s6 *
dsh_name_view(const kword_t *record)
{
        if(!record || record[0]>DSH_S6_MAX_CHARS) return 0;
        return (const struct dsh_s6 *)record;
}

static int
dsh_exec_replace(struct dsh_state *,unsigned int,kword_t **,const struct dsh_s6 **);
static int dsh_whence(struct dsh_state *,unsigned int,kword_t **);

/* Print the current creation mask or set a validated octal mask. */
static int
dsh_umask(unsigned int argc,kword_t **argv)
{
        unsigned int mask;
        if (argc == 1U) {
                int old = dsys_umask(0U);
                if (old < 0)
                        return 1;
                (void)dsys_umask((unsigned int)old);
                return u_put_octal(1, (kword_t)old, 3U) != 0 ||
                    u_crlf(1) != 0;
        }
        if (argc != 2U || dsh_parse_octal(argv[1], &mask) != 0)
                return 2;
        return dsys_umask(mask & 0777U) < 0;
}

/* Shared numeric admission and native builtin dispatch. The V212
 * resident micro-operation variants cost more than this native path. */
static int
dsh_operations(struct dsh_state *st,unsigned int argc,
    kword_t **argv,int builtin,const struct dsh_s6 **name)
{
        unsigned int code;
        switch(builtin) {
        case DSH_BI_EXIT: case DSH_BI_RETURN: case DSH_BI_SHIFT:
        case DSH_BI_BREAK: case DSH_BI_CONTINUE:
                if(argc>2U || (builtin==DSH_BI_RETURN && !st->call_depth))
                        return 2;
                code=(builtin==DSH_BI_EXIT || builtin==DSH_BI_RETURN)?
                    st->status:1U;
                if(argc==2U && dsh_parse_uint(argv[1],0U,&code)) return 2;
                if(builtin==DSH_BI_EXIT || builtin==DSH_BI_RETURN) {
                        code&=0377U;
                        if(builtin==DSH_BI_EXIT) {
                                st->exit_requested=1;
                                st->exit_status=code;
                                return 0;
                        }
                        st->return_requested=1;
                        st->return_status=code;
                        return (int)code;
                }
                if(builtin==DSH_BI_SHIFT) {
                        if(code>st->argc) return 1;
                        if(code) {st->counted_args+=code;st->argc-=code;}
                        return 0;
                }
                if(!code || code>dsh_loop_depth) return 2;
                dsh_loop_request=builtin==DSH_BI_BREAK?(int)code:-(int)code;
                return 0;
        case DSH_BI_CD:
                if(argc!=2U) return 1;
                if(dsys_chdir(argv[1])==0) return 0;
                dsh_diagnostic(dsh_diag_chdir,(const struct dsh_s6 *)argv[1]);
                return 1;
        case DSH_BI_UMASK: return dsh_umask(argc,argv);
        case DSH_BI_UNSET: case DSH_BI_EXPORT:
        case DSH_BI_ALIAS: case DSH_BI_UNALIAS:
                return dsh_builtin_variables(st,argc,argv,builtin);
        case DSH_BI_READ: return dsh_read_builtin(st,argc,argv);
        case DSH_BI_SOURCE: case DSH_BI_DOT: return dsh_builtin_source(st,argc,argv);
        case DSH_BI_JOBS: return dsh_builtin_jobs(st,argc);
        case DSH_BI_WAIT: case DSH_BI_FG: case DSH_BI_BG:
                return dsh_builtin_job_control(st,argc,argv,builtin);
        case DSH_BI_EXEC: return dsh_exec_replace(st,argc,argv,name);
        case DSH_BI_WHENCE: return dsh_whence(st,argc,argv);
        case DSH_BI_GETOPTS: return dsh_getopts(st,argc,argv);
        case DSH_BI_TRAP: return dsh_trap_set(st,argc,argv);
        case DSH_BI_LOCAL: return dsh_local_set(st,argc,argv);
        default: return -1;
        }
}

/*
 * Open and evaluate a script through the supplied parser workspace, reset
 * its state and close the owned file on completion or failure.
 */
static int
dsh_execute_file_with_script(struct dsh_state *st, kword_t *path,
    struct dsh_script *script)
{
        int read_rc;
        int fd;
        int n;
        int rc;
        int status;

        fd = dsh_fd_open(path, SYS_O_RDONLY);
        if (fd < 0)
                return dsh_fd_status(st, 1);
        dsh_script_init(script);
        rc = 0;
        status = 0;
        for (;;) {
                /* Feed copies the line into the token arena before any
                 * evaluation. Nested SOURCE may reuse this input scratch. */
                n = dsh_read_line_fd(fd);
                if (n == U_TEXT_EOF)
                        break;
                if (n < 0) {
                        rc = dsh_trap_collect() ? DSH_ERROR : 1;
                        break;
                }
                rc=dsh_script_pull_fd(st,script,&dsh_input_line,
                    fd,0,&status,&read_rc);
                if(rc) {
                        rc=read_rc && read_rc!=U_TEXT_EOF ?
                            (dsh_trap_collect()?DSH_ERROR:1):DSH_ERROR;
                        break;
                }
                st->status = (unsigned int)status;
                if (st->exit_requested)
                        break;
        }
        if(!rc && !st->exit_requested) rc=status;
        dsh_script_init(script);
        if (dsh_fd_close(fd) != 0 && rc == 0)
                rc = DSH_ERROR;
        return rc;
}

/* Supply an outer script workspace when no reusable workspace is active. */
static int
dsh_execute_file_outer(struct dsh_state *st, kword_t *path)
{
        struct dsh_script script = DSH_SCRIPT_INIT;

        return dsh_execute_file_with_script(st, path, &script);
}

/*
 * Evaluate a counted script path, reusing the active parser workspace when
 * available.
 */
static int
dsh_execute_counted_file(struct dsh_state *st, kword_t *path)
{
        /* Parsing is complete before evaluation starts, so an executing
         * script's token arena is free while SOURCE runs.  Reuse that arena
         * for nested SOURCE calls rather than stacking another 32-token
         * workspace on the PDP-6's fixed 02000-word user stack. */
        if (dsh_script_workspace != 0)
                return dsh_execute_file_with_script(st, path,
                    dsh_script_workspace);
        return dsh_execute_file_outer(st, path);
}

/*
 * Adapt a shell SIXBIT path to the counted file executor without retaining
 * the caller's path beyond OPEN.
 */
int
dsh_execute_file(struct dsh_state *st, const struct dsh_s6 *path)
{
#ifdef DSH_NATIVE_RUN
        /* The native fixed SIXBIT layout is a plain counted prefix.
         * OPEN synchronously consumes it before any nested evaluation. */
        if(!path || path->len>6U*DSH_S6_MAX_WORDS) return 1;
        return dsh_execute_counted_file(st,(kword_t *)path);
#else
        if (dsh_s6_pack(path, dsh_path_record, U_PATH_WORDS) != 0)
                return 1;
        return dsh_execute_counted_file(st, dsh_path_record);
#endif
}

/* Publish the parser workspace available for nested script execution. */
void
dsh_script_workspace_set(struct dsh_script *script)
{
        dsh_script_workspace = script;
}

#ifdef DSH_NATIVE_RUN
/* V65 native leaves consume canonical plain counted records and the
 * one-word native variable descriptor. No lexer masks or host pointers. */
extern int dsh_append_record(kword_t *,unsigned int,unsigned int *,
    const kword_t *);
extern int dsh_append_env_record(kword_t *,unsigned int,unsigned int *,
    const struct dsh_var *);
#else
/* Append a plain counted record. Both ordinary commands and private
 * DSH workers use the same argument representation. */
static int
dsh_append_record(kword_t *block, unsigned int limit, unsigned int *used,
    const kword_t *record)
{
        unsigned int n;

        /* Records are already validated, plain counted SIXBIT values;
         * the shared native copy uses BLT rather than a C word loop. */
        n = dsh_record_words(record);
        if (*used + n > DSH_RUN_WORDS)
                return -1;
        if (*used + n <= limit)
                (void)dsh_record_copy(record, block + *used);
        *used += n;
        return 0;
}

/* Append NAME=VALUE directly from the compact variable payload. The
 * packed value is shifted into the name's final word; zero padding is
 * canonical in dsh_var_pdp6.s. Do not shift by a full machine word. */
static int
dsh_append_env_record(kword_t *block, unsigned int limit, unsigned int *used,
    const struct dsh_var *var)
{
        unsigned int nl, vl, nw, vw, words, i, pos, shift;
        kword_t *dst;
        const kword_t *src;

        nl = (unsigned int)((var->meta >> DSH_VAR_NAME_SHIFT) &
            DSH_VAR_LENGTH_MASK);
        vl = (unsigned int)((var->meta >> DSH_VAR_VALUE_SHIFT) &
            DSH_VAR_LENGTH_MASK);
        if (nl > DSH_S6_MAX_CHARS || vl > DSH_S6_MAX_CHARS ||
            nl + 1U + vl > SYS_RUN_ARG_MAX_CHARS ||
            nl + 1U + vl > (U_ARG_WORDS - 1U) * 6U || DSH_VAR_PAYLOAD(var) == 0)
                return -1;
        /* The validated lengths fit signed int; no full-word unsigned
         * division is needed for these nonnegative word counts. */
        words = (unsigned int)(((int)nl + (int)vl + 6) / 6);
        if (*used + 1U + words > DSH_RUN_WORDS)
                return -1;
        if (*used + 1U + words > limit) {
                *used += 1U + words;
                return 0;
        }
        dst = block + *used + 1U;
        src = DSH_VAR_PAYLOAD(var);
        nw = (unsigned int)(((int)nl + 5) / 6);
        vw = (unsigned int)(((int)vl + 5) / 6);
        for (i = 0U; i < nw; ++i)
                dst[i] = src[i];
        for (; i < words; ++i)
                dst[i] = 0;
        dst[nl / 6U] |= (kword_t)('=' - 040) << (30U - 6U * (nl % 6U));
        src += nw;
        pos = (unsigned int)(((int)nl + 1) / 6);
        shift = 6U * (unsigned int)(((int)nl + 1) % 6);
        for (i = 0U; i < vw; ++i) {
                dst[pos] |= src[i] >> shift;
                ++pos;
                if (shift != 0U && pos < words)
                        dst[pos] |= (src[i] << (36U - shift)) & 0777777777777UL;
        }
        block[*used] = nl + 1U + vl;
        *used += 1U + words;
        return 0;
}

#endif

/* One admission/footer path for ordinary RUN and opaque worker RUN.
 * Count-only or short capacity leaves the header/maps untouched. */
static unsigned int
dsh_run_map_count(unsigned int mask)
{
        return (mask&1U)+((mask>>1U)&1U)+(mask>>2U);
}

/*
 * Determine which standard streams require RUN descriptor mappings, testing
 * inherited slots for presence.
 */
static unsigned int
dsh_run_fdmask(int infd,int outfd)
{
        unsigned int mask=7U;
        if (infd==0 && dsys_dup2(0,0)<0) mask&=~1U;
        if (outfd==1 && dsys_dup2(1,1)<0) mask&=~2U;
        if (dsys_dup2(2,2)<0) mask&=~4U;
        return mask;
}

/*
 * Count or append descriptor mappings and finalize a bounded RUN request
 * header.
 */
static int
dsh_run_finish(kword_t *block,unsigned int limit,unsigned int used,
    unsigned int argc,unsigned int envc,int infd,int outfd,
    unsigned int mask,unsigned int mode,unsigned int pgrp)
{
        struct sys_run *run;
        unsigned int maps=dsh_run_map_count(mask);
        if (used+maps>DSH_RUN_WORDS) return -1;
        if (used+maps>limit) return (int)(used+maps);
        if (mask&1U) block[used++]=SYS_RUN_FD_MAP(0U,(unsigned int)infd);
        if (mask&2U) block[used++]=SYS_RUN_FD_MAP(1U,(unsigned int)outfd);
        if (mask&4U) block[used++]=SYS_RUN_FD_MAP(2U,2U);
        run=(struct sys_run *)block;
        run->version_words=SYS_RUN_HEADER(SYS_RUN_VERSION,used);
        run->flags=mode;
        run->pgrp=pgrp;
        run->fdmap_count=maps;
        run->argc=argc;
        run->envc=envc;
        return (int)used;
}

struct dsh_pipe_writer {
        kword_t *block;
        /* All indices are bounded by DSH_RUN_WORDS. Count past the
         * writable prefix but never past the admission bound. */
        int used,limit,capacity,chunks,left;
};
#if DSH_MINIMAL_PROFILE
static int dsh_pipe_snapshot(struct dsh_pipe_writer *,struct dsh_state *,unsigned int);
#else
static int dsh_pipe_snapshot(struct dsh_pipe_writer *,struct dsh_state *);
#endif
static int dsh_pipe_payload(struct dsh_pipe_writer *,unsigned int,kword_t **,
    const kword_t *,unsigned int);

/* Shared counted path/identity for all DSH worker modes.  The snapshot
 * adds its own mode record after the ordinary path and identity. */
static const kword_t dsh_worker_prefix[]={020UL,0176371636445UL,
    0551745704543UL,0174463500000UL,3UL,0446350000000UL,
    5UL,0156021242000UL};

struct dsh_launch_view {
        struct dsh_state *st;
        const kword_t *path;
        unsigned int argc;
        kword_t **counted;
        int infd;
        int outfd;
        unsigned int fdmask;
        unsigned int pgrp_mode;
        unsigned int pgrp;
#if DSH_MINIMAL_PROFILE
        unsigned int sections;
#endif
};

/*
 * Count or encode a bounded RUN, EXEC or worker snapshot packet from
 * borrowed arguments and environment state.
 */
static int
dsh_build_view(kword_t *block,unsigned int limit,
    const struct dsh_launch_view *req)
{
        unsigned int argc=req->argc;
        unsigned int used;
        unsigned int envc;
        unsigned int i;

        if(!req->path) {
                /* Snapshot packets share admission and completion but not
                 * the ordinary argv/environment record encoding. */

                struct dsh_pipe_writer w;
                w.block=block;
                w.used=SYS_RUN_FIXED_WORDS+sizeof(dsh_worker_prefix)/sizeof(dsh_worker_prefix[0]);
                w.limit=DSH_RUN_WORDS-3U;
                w.capacity=(int)limit;
                w.chunks=w.left=0;
                if(!argc || argc>DSH_MAX_ARGS ||
#if DSH_MINIMAL_PROFILE
                    dsh_pipe_snapshot(&w,req->st,req->sections) ||
#else
                    dsh_pipe_snapshot(&w,req->st) ||
#endif
                    dsh_pipe_payload(&w,argc,req->counted,0,0U) ||
                    w.chunks+2>(int)SYS_RUN_ARG_MAX) return -1;
                if(w.used<=(int)limit)
                        for(i=0U;i<sizeof(dsh_worker_prefix)/sizeof(dsh_worker_prefix[0]);++i)
                                block[SYS_RUN_FIXED_WORDS+i]=dsh_worker_prefix[i];
                used=(unsigned int)w.used;
                argc=(unsigned int)w.chunks+2U;
                envc=0U;
                goto finish;
        }
        used = req->pgrp_mode == DSH_REPLACE ? SYS_EXEC_FIXED_WORDS :
            SYS_RUN_FIXED_WORDS;
        if (req->path[0]>DSH_S6_MAX_CHARS || dsh_append_record(block, limit, &used, req->path) != 0)
                return -1;
        for (i = 0U; i < argc; ++i)
                if (dsh_append_record(block, limit, &used, req->counted[i]) != 0)
                        return -1;
        envc = 0U;
        for (i = 0U; i < DSH_MAX_VARS; ++i) {
                const struct dsh_var *var = dsh_var_at(req->st,i);
                if (!var || (var->meta & DSH_VAR_EXPORTED) == 0UL)
                        continue;
                if (dsh_append_env_record(block, limit, &used,var) != 0)
                        return -1;
                ++envc;
        }
        /* Both launch ABIs use the same req->counted req->path/argv/env stream.
         * EXEC needs neither a process-group request nor fd mappings. */
        if (req->pgrp_mode == DSH_REPLACE) {
                if (used <= limit) {
                        block[0] = SYS_RUN_HEADER(SYS_EXEC_VERSION, used);
                        block[1] = SYS_EXEC_ARGC(argc, dsh_owned_fds & SYS_EXEC_FD_MASK);
                        block[2] = envc;
                }
                return (int)used;
        }
finish:
        return dsh_run_finish(block,limit,used,argc,envc,req->infd,req->outfd,
            req->fdmask,req->pgrp_mode,req->pgrp);
}

/* Existing normal packet interface (also used by differential tests). */
#define dsh_build_run(b,l,s,p,a,v,i,o,f,m,g) \
        dsh_build_view(b,l,&(struct dsh_launch_view){s,(const kword_t *)(p),a,v,i,o,f,m,g,0U})

/* Namespace presence is the same stopping rule used after failed RUN.
 * Lookup reports the candidate, not an assertion that its DXR is valid. */
static int
dsh_path_exists(const kword_t *path)
{
        struct vfs_stat statbuf;

        /* STAT reads a plain counted pathname, not a fixed S6 object.
         * All callers own it through the synchronous syscall. */
        return path[0]<=DSH_S6_MAX_CHARS &&
            dsys_stat((kword_t *)path,&statbuf)==0;
}

/* Print a candidate path if it exists, otherwise report command not found. */
static int
dsh_query_path(const struct dsh_s6 *path)
{
        if (!dsh_path_exists((const kword_t *)path))
                return DSH_NOT_FOUND;
        return dsh_s6_put(1, path) != 0 || u_crlf(1) != 0;
}

/*
 * Build a RUN or EXEC packet in short scratch or an exact-sized allocation,
 * submit it and distinguish not-found from other launch failures.
 */
static int
dsh_launch_request(struct dsh_state *st, const kword_t *path,
    unsigned int argc, kword_t **counted, int infd, int outfd,
    unsigned int pgrp_mode, unsigned int pgrp, int *pidp,unsigned int sections)
{
        struct dsh_launch_view req;
        kword_t *block;
        int words, pid;
        unsigned int fdmask = 7U;

        /* Explicit redirections are live private descriptors. Only the
         * inherited standard slots can be absent. Probe them once, not
         * again when the counted request needs a larger allocation. */
        if (pgrp_mode != DSH_REPLACE)
                fdmask=dsh_run_fdmask(infd,outfd);

        /* Pack into the short scratch in one pass. Once the running
         * length exceeds its capacity, the builder only counts. The
         * partial block is never submitted. A wide request is then
         * packed exactly once into the full-sized allocation. */
        req.st=st;
        req.path=path;
        req.argc=argc;
        req.counted=counted;
        req.infd=infd;
        req.outfd=outfd;
        req.fdmask=fdmask;
        req.pgrp_mode=pgrp_mode;
        req.pgrp=pgrp;
#if DSH_MINIMAL_PROFILE
        req.sections=sections;
#else
        (void)sections;
#endif
        block = dsh_run_block;
        words = dsh_build_view(block, DSH_RUN_LOCAL_WORDS,&req);
        if (words < 0)
                return DSH_ERROR;
        if ((unsigned int)words > DSH_RUN_LOCAL_WORDS) {
                block = dsh_heap_alloc((unsigned int)words);
                if (block == 0)
                        return DSH_ERROR;
                if (dsh_build_view(block, (unsigned int)words,&req) != words) {
                        dsh_heap_free(block);
                        return DSH_ERROR;
                }
        }
        /* RUN returns a PID. Successful EXEC never returns to this image. */
        if (pgrp_mode == DSH_REPLACE)
                pid = dsys_exec((struct sys_exec_args *)block);
        else
                pid = dsys_run((struct sys_run *)block);
        if (block != dsh_run_block)
                dsh_heap_free(block);
        if (pgrp_mode == DSH_REPLACE || pid < 0) {
                /* RUN/EXEC deliberately has one compact failure return.  Preserve
                 * the shell's 127=not-found / 126=found-but-not-runnable
                 * distinction by checking namespace existence only on this
                 * slow failure path. */
                if (!path) return DSH_ERROR;
                if (dsh_path_exists(path))
                        return 126;
                return DSH_NOT_FOUND;
        }
        if (pidp != 0)
                *pidp = pid;
        return 0;
}

#define dsh_launch_path(s,p,a,v,i,o,m,g,r) \
        dsh_launch_request(s,(const kword_t *)(p),a,v,i,o,m,g,r,0U)

/* Join a PATH component and command name into a bounded SIXBIT path. */
static int
dsh_make_path(struct dsh_s6 *out, const kword_t *dirs,
    unsigned int first, unsigned int last, const struct dsh_s6 *cmd)
{
        if (dsh_copy_range(out, dirs, first, last) != 0)
                return -1;
        if (out->len != 0U && dsh_s6_get(out, out->len - 1U) != '/' &&
            dsh_s6_append(out, '/') != 0)
                return -1;
        return dsh_s6_append_s6(out,cmd);
}

/* The shell does not evaluate commands while resolving PATH. The
 * variable owner remains live across synchronous RUN/STAT packing. */
static const kword_t *
dsh_path_view(struct dsh_state *st,unsigned int *len)
{
        static const struct dsh_s6 name={4U,{0604164500000UL}};
        return dsh_var_view(st,&name,len);
}

/* Ordinary commands have already installed their standard FDs.
 * Only the streamed worker transport needs explicit RUN FD maps.
 * Lookup and launch share a single candidate operation. */
static int
dsh_launch_candidate(struct dsh_state *st,const struct dsh_s6 *path,
    unsigned int argc,kword_t **argv,unsigned int mode,unsigned int pgrp,
    int *pidp)
{
        if(!argc) return dsh_query_path(path);
        return dsh_launch_path(st,path,argc,argv,0,1,mode,pgrp,pidp);
}

/*
 * Resolve an explicit path or search colon-separated PATH components,
 * stopping on any result other than not found.
 */
static int
dsh_launch_external(struct dsh_state *st,unsigned int argc,
    kword_t **argv,const struct dsh_s6 *name,unsigned int mode,
    unsigned int pgrp,int *pidp)
{
        struct dsh_s6 path;
        const kword_t *pval;
        unsigned int len;
        unsigned int i,range;
        int rc;

        if(u_s6_find(name->words,name->len,0U,'/'-040)>=0)
                return dsh_launch_candidate(st,name,argc,argv,
                    mode,pgrp,pidp);
        pval=dsh_path_view(st,&len);
        if(!pval || len>DSH_S6_MAX_CHARS) return DSH_NOT_FOUND;
        /* Both coordinates are bounded by DSH_S6_MAX_CHARS + 1.
         * Keep the PATH length and next component start in one word. */
        range=len<<18U;
        for(;;) {
                int next=u_s6_find(pval,range>>18U,range&0777777U,':'-040);
                i=next<0?(range>>18U):(unsigned int)next;
                if(dsh_make_path(&path,pval,range&0777777U,i,name)) return DSH_ERROR;
                range=(range&~0777777U)|(i+1U);
                rc=dsh_launch_candidate(st,&path,argc,argv,mode,pgrp,pidp);
                if(rc!=DSH_NOT_FOUND || (range&0777777U)>(range>>18U))
                        return rc;
        }
}

/* WHENCE and COMMAND -V inspect one name using the ordinary resolution
 * order, including the single alias preprocessing step. No RUN or WAIT. */
static int
dsh_whence(struct dsh_state *st, unsigned int argc, kword_t **argv)
{
        struct dsh_s6 name;
        const struct dsh_function_store *fn;
        unsigned int i;
        int builtin;
        const char *kind;

        if (argc != 2U || dsh_s6_from_counted(&name, argv[1]) != 0 ||
            name.len == 0U)
                return DSH_ERROR;
        builtin = dsh_builtin_id(&name);
        if (builtin != DSH_BI_ALIAS) {
                i = dsh_alias_find(st, &name);
                if (i != DSH_MAX_ALIASES)
                        return u_puts(1, "ALIAS ") != 0 ||
                            u_put_s6(1,dsh_alias_value(st->aliases[i])) != 0 ||
                            u_crlf(1) != 0;
        }
        if (builtin != DSH_BI_NONE)
                kind = "BUILTIN ";
        else {
                fn = dsh_find_function(&name);
                if (fn == 0 || !fn->name)
                        /* argc zero selects lookup rather than launch. */
                        return dsh_launch_external(st, 0U, 0, &name,
                            SYS_RUN_PGRP_INHERIT, 0U, 0);
                kind = "FUNCTION ";
        }
        return u_puts(1, kind) != 0 || dsh_s6_put(1, &name) != 0 ||
            u_crlf(1) != 0;
}

/* TTY mode changes must occur while the shell still owns foreground.
 * A noninteractive worker must not seize its parent's foreground TTY. */
static void
dsh_tty_give(struct dsh_state *st, unsigned int pgrp, unsigned int mode)
{
        (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE, mode);
        if (st->tty_attached)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETFG, pgrp);
}

/*
 * Return foreground terminal ownership to the shell and restore raw mode
 * for interactive editing.
 */
static void
dsh_tty_take(struct dsh_state *st)
{
        if (st->tty_attached)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETFG, st->shell_pgrp);
        if (st->interactive)
                (void)dsys_procctl(SYS_PROCCTL_TTY_SETMODE, SYS_TTY_MODE_RAW);
}

/*
 * Read the current terminal mode or return the job-mode sentinel on
 * failure.
 */
static unsigned int
dsh_tty_mode(void)
{
        int mode;

        mode = dsys_procctl(SYS_PROCCTL_TTY_GETMODE, 0U);
        return mode < 0 ? DSH_JOB_TTY_NONE : (unsigned int)mode & 07U;
}

/* Replace this image, preserving identity and installed standard FDs.
 * The kernel closes our private descriptors only after commit. On any
 * ordinary failure the normal builtin unwind still owns all descriptors. */
static int
dsh_exec_replace(struct dsh_state *st, unsigned int argc, kword_t **argv,
    const struct dsh_s6 **namep)
{
        unsigned int mode = DSH_JOB_TTY_NONE;
        int rc;
        const struct dsh_s6 *name;

        if (argc < 2U || !(name=dsh_name_view(argv[1])))
                return DSH_ERROR;
        ++argv;
        --argc;
        if (dsh_s6_equal_record(name,dsh_word_end_options)) {
                if (--argc == 0U || !(name=dsh_name_view(*++argv)))
                        return DSH_ERROR;
        } else if (name->len != 0U && (name->words[0]>>30U)==015U)
                return DSH_ERROR;
        *namep=name;
        if (name->len == 0U)
                return DSH_ERROR;
        if (st->interactive) {
                mode = dsh_tty_mode();
                if (mode == DSH_JOB_TTY_NONE ||
                    dsys_procctl(SYS_PROCCTL_TTY_SETMODE, SYS_TTY_MODE_COOKED) !=
                    (int)SYS_TTY_MODE_COOKED)
                        return DSH_ERROR;
        }
        rc = dsh_launch_external(st, argc, argv, name,
            DSH_REPLACE, 0U, 0);
        if (mode != DSH_JOB_TTY_NONE &&
            dsys_procctl(SYS_PROCCTL_TTY_SETMODE, mode) != (int)mode)
                return DSH_ERROR;
        return rc;
}

/* Fresh foreground commands and pipelines share ownership/wait logic.
 * A worker waits for its exact child and ignores stop notifications. */
static int dsh_wait_fresh(struct dsh_state *,unsigned int,
    unsigned int,unsigned int,const kword_t *,int);

/*
 * Admit and launch an external command, transfer the interactive terminal
 * when needed and wait for its exact child.
 */
static int
dsh_run_external(struct dsh_state *st, unsigned int argc,
    kword_t **argv, const struct dsh_s6 *name)
{
        int pid,rc;
        if(!dsh_job_admit(st)) return DSH_ERROR;
        rc=dsh_launch_external(st,argc,argv,name,
            dsh_pipeline_worker_active ? SYS_RUN_PGRP_INHERIT : SYS_RUN_PGRP_NEW,
            0U,&pid);
        if(rc) return rc;
        if(st->interactive)
                dsh_tty_give(st,(unsigned int)pid,SYS_TTY_MODE_COOKED);
        return dsh_wait_fresh(st,(unsigned int)pid,(unsigned int)pid,
            1U,(const kword_t *)name,1);
}

/* Match the deliberately small DSH wildcard language.  A quote-mask bit
 * suppresses wildcard meaning for the corresponding pattern character. */
/* Range offsets remain in the original pattern and quotation mask.
 * All lengths are bounded by DSH_S6_MAX_CHARS. */
static int
dsh_wild_match(const struct dsh_s6 *value, const struct dsh_s6 *pattern,
    const struct dsh_mask *quote_mask, int first, int last)
{
        /* The two bounded backtracking coordinates fit in one word:
         * LH is the pattern position after the most recent unquoted '*',
         * RH is its current value position. Zero means no star.
         * Retry increments RH only while a value character remains. */
        int vi = 0, pi = first;
        unsigned int retry = 0U;
        int pc;

        for (;;) {
                if (pi < last) {
                        pc = dsh_s6_get(pattern, pi);
                        if ((pc == '*' || pc == '?') &&
                            !dsh_mask_test(quote_mask, pi)) {
                                if (pc == '*') {
                                        ++pi;
                                        retry = ((unsigned int)pi << 18U) | (unsigned int)vi;
                                        continue;
                                }
                                if (vi >= (int)value->len)
                                        goto no_match;
                        } else {
                                if (vi >= (int)value->len)
                                        goto no_match;
                                if (pc != dsh_s6_get(value, vi))
                                        goto retry_match;
                        }
                        ++pi;
                        ++vi;
                        continue;
                }
                /* A terminal unquoted star consumes all remaining text. */
                if (pi == last && ((retry && (int)(retry>>18U)==last) ||
                    vi >= (int)value->len)) return 1;
                if (vi >= (int)value->len) goto no_match;
retry_match:
                if (!retry)
                        goto no_match;
                ++retry;
                pi = (int)(retry >> 18U);
                vi = (int)(retry & 0777777U);
        }
no_match:
        return 0;
}

/* Each command frame owns its complete pointer vector. All admitted
 * argument records have ordinary heap ownership. No promotion or
 * shared arena state is needed, and no live record is moved. */
struct dsh_argv {
        unsigned int argc;
        kword_t *index[DSH_MAX_ARGS];
};

/* Initialize an empty owned argument vector. */
static void
dsh_argv_init(struct dsh_argv *v)
{
        v->argc=0U;
}

/*
 * Allocate and pack one counted argument record into the specified vector
 * slot.
 */
static int
dsh_argv_store(struct dsh_argv *v,unsigned int slot,
    const struct dsh_s6 *word)
{
        unsigned int n=1U+dsh_q6(word->len+5U);
        kword_t *p=dsh_heap_alloc(n);
        v->index[slot]=p;
        return !p || dsh_s6_pack(word,p,n)!=0 ? -1 : 0;
}

/*
 * Insert a bounded argument slot, shift the remaining pointers and allocate
 * the new record.
 */
static int
dsh_argv_insert(struct dsh_argv *v,unsigned int slot,
    const struct dsh_s6 *word)
{
        unsigned int i;
        if((int)v->argc>=(int)DSH_MAX_ARGS) return -1;
        for(i=v->argc;(int)i>(int)slot;--i) v->index[i]=v->index[i-1U];
        ++v->argc;
        return dsh_argv_store(v,slot,word);
}

/*
 * Release an owned argument record and compact the remaining vector
 * pointers.
 */
static void
dsh_argv_erase(struct dsh_argv *v,unsigned int slot)
{
        dsh_heap_free(v->index[slot]);
        --v->argc;
        while((int)slot<(int)v->argc) {
                v->index[slot]=v->index[slot+1U];
                ++slot;
        }
}

/*
 * Replace the first argument with bounded alias words in place, preserving
 * tail arguments and their quote masks.
 */
static int
dsh_alias_expand(struct dsh_state *st, struct dsh_argv *v,
    struct dsh_mask *quote_masks)
{
        const kword_t *value;
        struct dsh_s6 word;
        int i, p, first, replc, rest, in_word;

        if (v->argc == 0U)
                return 0;
        (void)dsh_s6_from_counted(&word, v->index[0]);
        if (dsh_s6_equal_record(&word,dsh_word_alias))
                return 0;
        i = dsh_alias_find(st, &word);
        if (i == DSH_MAX_ALIASES)
                return 0;
        value = dsh_alias_value(st->aliases[i]);
        replc = in_word = 0U;
        for (p = 0U; p < (int)value[0]; ++p) {
                if (dsh_record_get(value, p) == ' ')
                        in_word = 0U;
                else if (in_word == 0U) {
                        ++replc;
                        in_word = 1U;
                }
        }
        if (replc == 0U || replc+(int)v->argc-1>(int)DSH_MAX_ARGS)
                return -1;
        dsh_argv_erase(v, 0U);
        rest = v->argc;
        while (rest != 0U) {
                --rest;
                v->index[replc + rest] = v->index[rest];
                quote_masks[replc + rest] = quote_masks[rest + 1U];
        }
        v->argc += replc;
        for (i = 0U; i < replc; ++i)
                v->index[i] = 0;
        i = p = 0U;
        while (p < (int)value[0]) {
                while (p < (int)value[0] && dsh_record_get(value, p) == ' ')
                        ++p;
                first = p;
                {
                        int next=u_s6_find(value+1U,(int)value[0],p,0U);
                        p=next<0?(int)value[0]:next;
                }
                if (first == p)
                        break;
                if (dsh_copy_range(&word,value+1U,first,p) != 0 ||
                    dsh_argv_store(v, i, &word) != 0)
                        return -1;
                dsh_mask_clear(&quote_masks[i++]);
        }
        return 0;
}

/* Test for an unquoted wildcard in a SIXBIT word. */
static int
dsh_has_wild(const struct dsh_s6 *s, const struct dsh_mask *quote_mask)
{
        unsigned int i;
        int ch;

        for (i = 0U; (int)i < (int)s->len; ++i) {
                ch = dsh_s6_get(s, i);
                if ((ch == '*' || ch == '?') &&
                    !dsh_mask_test(quote_mask, i))
                        return 1;
        }
        return 0;
}

/* Restore the canonical zero tail required by SIXBIT append. */
#ifdef DSH_NATIVE_TRUNCATE
/* The canonical native counted record has one word of length followed
 * by the SIXBIT payload. saved lengths originate from this buffer. */
typedef char dsh_truncate_layout[
    sizeof(unsigned int)==sizeof(kword_t) &&
    sizeof(struct dsh_s6)==(DSH_S6_MAX_WORDS+1U)*sizeof(kword_t) ? 1 : -1];
/*
 * Truncate a path prefix and restore canonical zero padding for subsequent
 * append operations.
 */
static void
dsh_prefix_rewind(struct dsh_s6 *s,unsigned int len)
{
        u_s6_truncate((kword_t *)s,len,DSH_S6_MAX_WORDS);
}
#else
/*
 * Truncate a path prefix and restore canonical zero padding for subsequent
 * append operations.
 */
static void
dsh_prefix_rewind(struct dsh_s6 *s,unsigned int len)
{
        unsigned int i=len/6U,shift;
        s->len=len;
        if(len%6U) {
                shift=(6U-len%6U)*6U;
                s->words[i]=(s->words[i]>>shift)<<shift;
                ++i;
        }
        while(i<DSH_S6_MAX_WORDS) s->words[i++]=0;
}
#endif

/*
 * Append a path separator unless the prefix is empty or consists of the
 * root separator.
 */
static int
dsh_prefix_separator(struct dsh_s6 *s)
{
        if(s->len && !(s->len==1U && (s->words[0]>>30U)==017U))
                return dsh_s6_append(s,'/');
        return 0;
}

/*
 * Walk literal and wildcard path components, enumerate matching directory
 * entries and append bounded argument results. The caller admits only
 * patterns containing an unquoted wildcard, so every completed path
 * needs existence verification. The existing transient directory scratch
 * is shared by recursive calls; an entry is copied before recursing.
 */
static int
dsh_glob_walk(const struct dsh_s6 *pattern,const struct dsh_mask *quote_mask,
    int pos,struct dsh_s6 *prefix,
    struct dsh_argv *out,unsigned int *countp)
{
        struct dsh_glob_scratch *scratch=&dsh_transient.glob;
        unsigned int span;
        int first,i,ch,wildcard,fd,rc;

next_component:
        while(pos<(int)pattern->len && dsh_s6_get(pattern,pos)=='/') ++pos;
        if(pos>=(int)pattern->len) {
#ifdef DSH_NATIVE_RUN
                if(dsys_stat((kword_t *)prefix,&scratch->io.stbuf)) return 0;
#else
                if(dsh_s6_pack(prefix,scratch->record,U_PATH_WORDS) ||
                    dsys_stat(scratch->record,&scratch->io.stbuf)) return 0;
#endif
                if(dsh_argv_insert(out,*countp,prefix)) return -1;
                ++*countp;
                return 0;
        }
        first=pos;
        wildcard=0;
        while(pos<(int)pattern->len) {
                ch=dsh_s6_get(pattern,pos);
                if(ch=='/') break;
                if((ch=='*' || ch=='?') && !dsh_mask_test(quote_mask,pos))
                        wildcard=1;
                ++pos;
        }
        if(!wildcard) {
                if(dsh_prefix_separator(prefix)) return -1;
                for(i=first;i<pos;++i)
                        if(dsh_s6_append(prefix,dsh_s6_get(pattern,i)))
                                return -1;
                goto next_component;
        }
        if(!prefix->len) {
                scratch->record[0]=1U;
                scratch->record[1]=016UL<<30;
        }
#ifdef DSH_NATIVE_RUN
        /* The prefix is canonical, at most 64 chars and remains live
         * until OPEN returns. The directory-entry scratch is independent. */
        fd=dsh_fd_open(prefix->len?(kword_t *)prefix:scratch->record,SYS_O_RDONLY);
#else
        else if(dsh_s6_pack(prefix,scratch->record,U_PATH_WORDS)) return 0;
        fd=dsh_fd_open(scratch->record,SYS_O_RDONLY);
#endif
        if(fd<0) return 0;
        /* Keep the component start and the prefix rewind length in one
         * word. Both are bounded by DSH_S6_MAX_CHARS. */
        span=((unsigned int)first<<18U)|prefix->len;
        while(dsys_dirread(fd,&scratch->io.ent)>0) {
                const struct dsh_s6 *entry;
                if(u_s6_from_dirent(scratch->record,U_PATH_WORDS,&scratch->io.ent)) continue;
#ifdef DSH_NATIVE_RUN
                if(scratch->record[0]>DSH_S6_MAX_CHARS) continue;
                entry=(const struct dsh_s6 *)scratch->record;
#else
                if(dsh_s6_from_counted(&scratch->name,scratch->record)) continue;
                entry=&scratch->name;
#endif
                if(!dsh_wild_match(entry,pattern,quote_mask,(int)(span>>18U),pos))
                        continue;
                if(dsh_prefix_separator(prefix) ||
                    dsh_s6_append_words(prefix,entry->len,entry->words))
                        rc=-1;
                else rc=dsh_glob_walk(pattern,quote_mask,pos,prefix,out,countp);
                dsh_prefix_rewind(prefix,span&0777777U);
                if(rc) {
                        (void)dsh_fd_close(fd);
                        return -1;
                }
        }
        (void)dsh_fd_close(fd);
        return 0;
}

/*
 * Expand unquoted wildcard arguments in place, preserving an original
 * pattern if no match is found.
 */
static int
dsh_glob_argv(struct dsh_argv *v, const struct dsh_mask *quote_masks)
{
        struct dsh_s6 pattern, prefix;
        unsigned int j, pos, matches;
        /* Each original argument consumes exactly one quote mask, even
         * when expansion changes the owned vector length. */
        int left = (int)v->argc;

        pos = 0U;
        for (; left > 0; --left, ++quote_masks) {
                (void)dsh_s6_from_counted(&pattern, v->index[pos]);
                if (!dsh_has_wild(&pattern, quote_masks)) {
                        ++pos;
                        continue;
                }
                dsh_argv_erase(v, pos);
                dsh_s6_clear(&prefix);
                j = 0U;
                if (pattern.len != 0U && dsh_s6_get(&pattern, 0U) == '/') {
                        if (dsh_s6_append(&prefix, '/') != 0)
                                return -1;
                        j = 1U;
                }
                matches = pos;
                if (dsh_glob_walk(&pattern, quote_masks, j, &prefix,
                    v, &pos) != 0)
                        return -1;
                if (pos == matches) {
                        if (dsh_argv_insert(v, pos, &pattern) != 0)
                                return -1;
                        ++pos;
                }
        }
        return 0;
}

/* -1 means unchanged, -2 means originally closed. The save slot is
 * published only after DUP2 successfully changes its target. A refused
 * restore leaves the original saved descriptor owned until process exit. */
static void
dsh_builtin_fd_restore(int saved, int fd)
{
        if (saved == -2) {
                if (dsys_close(fd) != 0)
                        dsh_owned_fds |= DSH_FD_BROKEN;
        } else if (saved >= 0) {
                if (dsys_dup2(saved, fd) < 0)
                        dsh_owned_fds |= DSH_FD_BROKEN;
                else
                        (void)dsh_fd_close(saved);
        }
}

/*
 * Save the previous target descriptor or its absent state, then duplicate a
 * source into the target.
 */
static int
dsh_builtin_fd_set(int source, int target, int *save)
{
        int saved;

        if (source == target)
                return 0;
        if (dsys_dup2(target, target) < 0)
                saved = -2;
        else {
                saved = dsh_fd_dup(target);
                if (saved < 0)
                        return -1;
        }
        if (dsys_dup2(source, target) < 0) {
                if (saved >= 0)
                        (void)dsh_fd_close(saved);
                return -1;
        }
        *save = saved;
        return 0;
}

/* Convert a packed token path to the plain counted syscall format. */
static void
dsh_record_path(const kword_t *record)
{
        /* RUN scratch has room for a complete admitted token, including
         * all four mask lanes. OPEN consumes only the counted prefix. */
        (void)dsh_record_copy(record,dsh_path_record);
        dsh_path_record[0]=DSH_RECORD_LEN(record);
}

/* Pipeline provenance remains part of the V140 worker wire contract.
 * Regular-file sharing is now explicit, not inferred from that mask. */
static unsigned int dsh_pipe_mask;

#if !DSH_MINIMAL_PROFILE
/* A valid document fits the native eight-word ring; synchronous prefill
 * cannot block waiting for a reader. Validate opaque worker input too. */
static int
dsh_here_valid(const kword_t *record)
{
        unsigned int n=DSH_RECORD_LEN(record),i=0U,k;
        if (!DSH_RECORD_QUOTED(record) || (record[0]>>DSH_RECORD_MASK_SHIFT) ||
            n>6U*DSH_HERE_WORDS || n%6U) return 0;
        n/=6U;
        while (i<n) {
                kword_t h=record[1U+i];
                if ((h>>30U)!=1UL || (h&0777777UL)>42UL || (h&((kword_t)07777UL<<18U))) return 0;
                k=1U+((unsigned int)(h&0777777UL)+5U)/6U;
                if (k>n-i) return 0;
                i+=k;
        }
        return 1;
}

#endif

/* One save per destination, even when it is replaced more than once. */
static int
dsh_redirect_fd(int source,int target,int *save)
{
        if (*save == -1) return dsh_builtin_fd_set(source,target,save);
        return dsys_dup2(source,target) < 0 ? -1 : 0;
}

/*
 * Flush buffered text and restore saved standard descriptors in reverse
 * order.
 */
static void
dsh_redirect_restore(const int *saved)
{
        int i;
        (void)u_text_sink_flush();
        for (i=2;i>=0;--i) dsh_builtin_fd_restore(saved[i],i);
}

/*
 * Apply one file, descriptor-duplication or supported here-record
 * redirection, tracking pipe state and closing temporary descriptors.
 */
static int
dsh_redirect_one(const kword_t *record,int *saved)
{
        int type=DSH_RECORD_TYPE(record),target,fd,rc;
        unsigned int flags;
#if !DSH_MINIMAL_PROFILE
        if (type==DSH_T_HERE) {
                kword_t pair;
                int rd,wr;
                if (!dsh_here_valid(record)) return -1;
                pair=dsh_fd_pipe();
                if (pair==(kword_t)-1) return -1;
                rd=(int)(pair>>18U); wr=(int)(pair&0777777UL);
                rc=u_write_words_all(wr,record+1U,DSH_RECORD_LEN(record)/6U);
                if (dsh_fd_close(wr)!=0) rc=-1;
                if (!rc) rc=dsh_redirect_fd(rd,0,&saved[0]);
                if (!rc) dsh_pipe_mask |= 1U;
                if (dsh_fd_close(rd)!=0) rc=-1;
                return rc;
        }
#endif
        target = type == DSH_T_REDIR_IN ? 0 :
            (type == DSH_T_ERR_OUT || type == DSH_T_ERR_APPEND || type == DSH_T_ERR_DUP) ? 2 : 1;
        if (DSH_IS_DUP(type)) {
                int source=3-target;
                if (dsys_dup2(source,source|SYS_DUP2_SHARE_CURSOR)<0)
                        return -2;
                rc=dsh_redirect_fd(source,target,&saved[target]);
                if (!rc) {
                        dsh_pipe_mask &= ~(1U<<target);
                        if (dsh_pipe_mask & (1U<<source)) dsh_pipe_mask |= 1U<<target;
                }
                return rc;
        }
        flags = target == 0 ? SYS_O_RDONLY : SYS_O_WRONLY | SYS_O_CREAT |
            ((type == DSH_T_APPEND || type == DSH_T_ERR_APPEND) ? SYS_O_APPEND : SYS_O_TRUNC);
        dsh_record_path(record);
        fd=dsh_fd_open(dsh_path_record,flags);
        if (fd<0) return -1;
        if (dsys_dup2(fd,fd|SYS_DUP2_SHARE_CURSOR)<0) rc=-2;
        else rc=dsh_redirect_fd(fd,target,&saved[target]);
        if (!rc) dsh_pipe_mask &= ~(1U<<target);
        if (dsh_fd_close(fd)!=0) rc=-1;
        return rc;
}

/*
 * Install pipeline base descriptors and ordered redirections, rolling back
 * saved standard streams and pipe provenance on failure. Return the
 * previous three-bit provenance mask on success, -1 on failure.
 */
static int
dsh_open_node_fds(unsigned int flags,const kword_t *paths,int basein,int baseout,int *saved)
{
        unsigned int i;
        int rc=-1,old=(int)dsh_pipe_mask;
        saved[0]=saved[1]=saved[2]=-1;
        if (u_text_sink_flush()!=0) return -1;
        if (dsh_redirect_fd(basein,0,&saved[0]) ||
            dsh_redirect_fd(baseout,1,&saved[1])) goto fail;
        if (basein!=0) dsh_pipe_mask |= 1U;
        if (baseout!=1) dsh_pipe_mask |= 2U;
        for (i=0U;i<(flags&DSH_REDIR_COUNT);++i) {
                rc=dsh_redirect_one(paths,saved);
                if (rc) goto fail;
                paths+=dsh_record_words(paths);
        }
        return old;
fail:
        dsh_redirect_restore(saved);
        dsh_pipe_mask=(unsigned int)old;
        if (rc==-2) {
                dsh_diag_line("DSH: CANNOT SHARE FILE POSITION");
        }
        return -1;
}

/* Both worker modes enter the ordinary counted RUN path. The path and
 * fixed argv records are immutable in use; the syscall's pointer type
 * is not const-qualified. The caller retains the optional command
 * record until RUN has synchronously copied it. */
static int
dsh_launch_worker(struct dsh_state *st, kword_t *command,
    int infd, int outfd, int *pidp)
{
        /* /SYSTEM/EXEC/DSH, DSH, -S in native SIXBIT. */

        static const kword_t capture[] = { 02UL, 0156300000000UL };
        static const kword_t wire[] = { 7UL, 0155162156626UL, 0220000000000UL };
        kword_t *argv[3];

        argv[0] = (kword_t *)dsh_worker_prefix+4U;
        argv[1] = (kword_t *)wire;
        if (command != 0) {
                argv[1] = (kword_t *)capture;
                argv[2] = command;
        }
        return dsh_launch_path(st, dsh_worker_prefix, command != 0 ? 3U : 2U,
            argv, infd, outfd, SYS_RUN_PGRP_NEW |
                (command ? 0U : SYS_RUN_SCOPED), 0U, pidp);
}

/* Read while the worker runs: waiting before draining can deadlock a full
 * pipe.  Do not retain excess output, but always consume through EOF. */
static int
dsh_capture_subst(struct dsh_state *st, const kword_t *command,
    struct dsh_s6 *result)
{
        kword_t rec[DSH_REC_WORDS];
        kword_t pair;
        kword_t status;
        int separator;
        int readfd;
        int writefd;
        int pid;
        int n;
        int rc;
        int overflow;

        /* The parser joins only unquoted words into this record.
         * RUN needs a plain length header, without the token type. */
        if (DSH_RECORD_LEN(command) > DSH_S6_MAX_CHARS ||
            (command[0] >> DSH_RECORD_MASK_SHIFT) != 0UL)
                return DSH_ERROR;
        (void)dsh_record_copy(command, rec);
        rec[0] = DSH_RECORD_LEN(command);
        pair = dsh_fd_pipe();
        if (pair == (kword_t)-1)
                return DSH_ERROR;
        readfd = (int)((pair >> 18U) & 0777777UL);
        writefd = (int)(pair & 0777777UL);
        rc = dsh_launch_worker(st, rec, 0, writefd, &pid);
        (void)dsh_fd_close(writefd);
        if (rc != 0) {
                (void)dsh_fd_close(readfd);
                return rc;
        }
        dsh_s6_clear(result);
        overflow = 0;
        separator = 0;
        while ((n = u_text_getpacked_fd(readfd,rec+1U,
            DSH_REC_WORDS-1U)) >= 0) {
                rec[0]=(kword_t)n;
                if (overflow)
                        continue;
                /* Every successful iteration leaves exactly one pending
                 * separator; after overflow only drain the reader. */
                if ((separator && dsh_s6_append(result,' ')) ||
                    dsh_s6_append_record(result,rec)) overflow=1;
                separator=1;
        }
        if (n != U_TEXT_EOF)
                overflow = 1;
        if (dsh_fd_close(readfd) != 0)
                overflow = 1;
        if (dsh_trap_collect()) {
                overflow = 1;
                (void)dsys_procctl(SYS_PROCCTL_EVENT_PGRP,
                    SYS_EVENT_ARG(pid, SYS_EVENT_TERM));
        }
        for (;;) {
                rc = dsys_wait((unsigned int)pid, &status, 0U);
                if (rc < 0) {
                        if (!dsh_trap_collect()) break;
                        overflow = 1;
                        (void)dsys_procctl(SYS_PROCCTL_EVENT_PGRP,
                            SYS_EVENT_ARG(pid, SYS_EVENT_TERM));
                        continue;
                }
                if (SYS_WAIT_STATUS_KIND(status) == SYS_WAIT_EXITED) break;
                (void)dsys_procctl(SYS_PROCCTL_EVENT_PGRP,
                    SYS_EVENT_ARG(pid, SYS_EVENT_TERM));
        }
        if (rc != pid || overflow ||
            SYS_WAIT_STATUS_KIND(status) != SYS_WAIT_EXITED ||
            SYS_WAIT_STATUS_VALUE(status) != 0U)
                return DSH_ERROR;
        return 0;
}

/* Each expansion is evaluated exactly once into one scratch word. */
static int
dsh_expand_node_argv(struct dsh_state *st, const kword_t *n,
    struct dsh_argv *v, const kword_t **paths)
{
        struct dsh_mask quote_masks[DSH_MAX_ARGS];
        struct dsh_s6 word;
        unsigned int i, argc=PF62_ARGC(*n), flags=PF62_SIMPLE_FLAGS(*n);
        const kword_t *p=PF62_START(n);

        if (argc > DSH_MAX_ARGS)
                return -1;
        for (i = 0U; i < argc; ++i) {
                if ((flags & DSH_SUBST_ARG) && i == DSH_SUBST_INDEX(flags)) {
                        if (dsh_capture_subst(st, p, &word) != 0)
                                return -1;
                        dsh_mask_clear(&quote_masks[i]);
                } else if (dsh_expand_record(st, p, &word, &quote_masks[i]) != 0)
                        return -1;
                if (dsh_argv_insert(v, v->argc, &word) != 0)
                        return -1;
                p += dsh_record_words(p);
        }
        *paths = p;
        if (dsh_alias_expand(st, v, quote_masks) != 0)
                return -1;
        return dsh_glob_argv(v, quote_masks);
}

/*
 * Split a counted assignment and publish its name and value through the
 * shared variable update path.
 */
static int
dsh_exec_assignment(struct dsh_state *st, const struct dsh_s6 *word,
    unsigned int eq)
{
        struct dsh_s6 name;
        struct dsh_s6 value;

        if (dsh_split_assignment(word->words,word->len,eq, &name, &value) != 0)
                return DSH_ERROR;
        return dsh_assign_var(st, &name, &value, 0) != 0;
}

/*
 * Dispatch expanded arguments to a builtin, function, external command or
 * pipeline worker, managing redirections and text-sink ownership.
 * The two native pairs carry the admitted nonnegative base FDs and
 * the bounded RUN mode/process group, respectively.
 */
static int
dsh_exec_simple_expanded(struct dsh_state *st, unsigned int argc,
    kword_t **argv, kword_t fds, kword_t group, int *pidp,
    const kword_t *paths, unsigned int flags)
{
        const struct dsh_s6 *name;
        int saved[3];
        int oldpipes;
        int builtin;
        kword_t **original_argv=argv;
        int rc;
        const struct dsh_function_store *fn = 0;

        if (dsh_owned_fds & DSH_FD_BROKEN)
                return dsh_fd_status(st, DSH_ERROR);
        if (argc == 0U)
                return pidp ? 126 : 0;
        if (!(name=dsh_name_view(argv[0])))
                return DSH_ERROR;
        /* Builtins cannot be shadowed by a function. Assignments are
         * language operations, not external command lookup. */
        builtin = dsh_builtin_id(name);
        /* COMMAND bypasses functions and does not expand a second alias.
         * Strip prefixes from the counted vector, without reevaluation.
         * The vector displacement also records whether COMMAND appeared. */
        while (builtin == DSH_BI_COMMAND) {
                if (--argc == 0U || !(name=dsh_name_view(*++argv)))
                        return DSH_ERROR;
                if (dsh_s6_equal_record(name,dsh_word_verbose)) {
                        builtin = DSH_BI_WHENCE;
                        break;
                }
                if (dsh_s6_equal_record(name,dsh_word_end_options)) {
                        if (--argc == 0U || !(name=dsh_name_view(*++argv)))
                                return DSH_ERROR;
                } else if (name->len != 0U && (name->words[0]>>30U)==015U)
                        return DSH_ERROR;
                builtin = dsh_builtin_id(name);
        }
        if (builtin == DSH_BI_NONE && argv == original_argv) {
                fn = dsh_find_function(name);
                if (fn != 0 && !fn->name) fn = 0;
                if (fn == 0 && argc == 1U) {
                        int eq = dsh_find_equal(name->words,name->len);
                        if (eq > 0) {
                                if (!pidp)
                                        return dsh_exec_assignment(st,name,(unsigned int)eq);
                                builtin = DSH_BI_ASSIGNMENT;
                        }
                }
        }
        /* Flush the current text sink before a redirection changes FD 1.
         * Inactive sinks are a no-op; failure must not replace the image. */
        if (builtin == DSH_BI_EXEC && !pidp && u_text_sink_flush() != 0)
                return DSH_ERROR;
        /* Save the three pipe bits just before changing the descriptors.
         * Bit 3 is private to this frame: it records sink ownership. */
        oldpipes=dsh_open_node_fds(flags, paths, (int)(fds>>18U),
            (int)(fds&0777777UL), saved);
        if (oldpipes < 0) return dsh_fd_status(st,1);
        if (pidp) {
                if (builtin != DSH_BI_NONE || fn)
                        /* Workers replay the entire original counted vector. */
                        rc = dsh_launch_pipeline_worker(st,
                            argc + (unsigned int)(argv - original_argv),
                            original_argv,(unsigned int)(group>>18U),
                            (unsigned int)(group&0777777UL),pidp,builtin,0,0U);
                else
                        rc = dsh_launch_external(st, argc, argv, name,
                            (unsigned int)(group>>18U),
                            (unsigned int)(group&0777777UL),pidp);
        } else {
                /* Existing text ABI: builtins emit S6REC on non-TTY stdout.
                 * A containing function or capture may already own the sink. */
                if ((fn || builtin!=DSH_BI_NONE) && dsys_isatty(1)<0) {
                        rc=u_text_sink_attach(1);
                        if (rc < -1) {
                                rc=DSH_ERROR;
                                goto sink_cleanup;
                        }
                        if (rc==0) oldpipes|=010U;
                }
                {
                        if (fn != 0)
                                rc = dsh_exec_function(st, fn, argc, argv);
                        else
                                rc=dsh_operations(st,argc,argv,builtin,&name);
                }
                rc = dsh_fd_status(st, rc);
                if (rc < 0)
                        rc = dsh_run_external(st, argc, argv, name);
        }
        if (rc == DSH_NOT_FOUND) {
                if (builtin == DSH_BI_WHENCE) {
                        const struct dsh_s6 *arg=dsh_name_view(argv[1]);
                        if(arg) name=arg;
                }
                dsh_diagnostic(dsh_diag_not_found,name);
        }
        if ((oldpipes&010U) && u_text_sink_detach()!=0) rc=DSH_ERROR;
sink_cleanup:
        dsh_redirect_restore(saved);
        dsh_pipe_mask=oldpipes&7U;
        rc = dsh_fd_status(st,rc);
        return rc;
}

/* Only builtins materialize operands; no builtin reads beyond slot 2.
 * SOURCE borrows its complete counted positional view. */
static int
dsh_exec_simple_node(struct dsh_state *st, const kword_t *n,
    int basein, int baseout, unsigned int pgrp_mode,
    unsigned int pgrp, int *pidp)
{
        struct dsh_argv v;
        const kword_t *paths;
        int rc;

        dsh_argv_init(&v);
        if (dsh_expand_node_argv(st, n, &v, &paths) != 0)
                rc = DSH_ERROR;
        else {
                rc = dsh_exec_simple_expanded(st, v.argc, v.index,
                    ((kword_t)basein<<18U)|(unsigned int)baseout,
                    ((kword_t)pgrp_mode<<18U)|pgrp, pidp, paths,
                    PF62_SIMPLE_FLAGS(*n));
        }
        while(v.argc) dsh_heap_free(v.index[--v.argc]);
        return rc;
}

/* Extract the saved exit status from packed job metadata. */
static unsigned int
dsh_job_status(const struct dsh_job_progress *job)
{
        return (unsigned int)(job->meta & DSH_JOB_STATUS_MASK);
}

/* Extract the current job state from packed job metadata. */
static unsigned int
dsh_job_state(const struct dsh_job_progress *job)
{
        return (unsigned int)((job->meta >> DSH_JOB_STATE_SHIFT) &
            DSH_JOB_STATE_MASK);
}

/* Extract the saved terminal mode from packed job metadata. */
static unsigned int
dsh_job_tty_mode(const struct dsh_job_progress *job)
{
        return (unsigned int)((job->meta >> DSH_JOB_TTY_SHIFT) &
            DSH_JOB_TTY_MASK);
}

/* Replace the job-state field without changing other packed metadata. */
static void
dsh_job_set_state(struct dsh_job_progress *job, unsigned int state)
{
#if defined(__GNUC__) && defined(DSH_NATIVE_RUN) && !defined(DSH_PACKED_STATE)
        __asm__ volatile ("dpb %1,[POINT 2,%0,27]"
                : "+m"(job->meta) : "r"(state) : "cc");
#else
        job->meta &= ~((kword_t)DSH_JOB_STATE_MASK << DSH_JOB_STATE_SHIFT);
        job->meta |= (kword_t)(state & DSH_JOB_STATE_MASK) <<
            DSH_JOB_STATE_SHIFT;
#endif
}

/* Replace the exit-status field without changing other packed metadata. */
static void
dsh_job_set_status(struct dsh_job_progress *job, unsigned int status)
{
#if defined(__GNUC__) && defined(DSH_NATIVE_RUN) && !defined(DSH_PACKED_STATE)
        __asm__ volatile ("dpb %1,[POINT 8,%0,35]"
                : "+m"(job->meta) : "r"(status) : "cc");
#else
        job->meta &= ~(kword_t)DSH_JOB_STATUS_MASK;
        job->meta |= (kword_t)(status & DSH_JOB_STATUS_MASK);
#endif
}

/*
 * Replace the saved terminal-mode field without changing other packed
 * metadata.
 */
static void
dsh_job_set_tty(struct dsh_job_progress *job, unsigned int tty_mode)
{
#if defined(__GNUC__) && defined(DSH_NATIVE_RUN) && !defined(DSH_PACKED_STATE)
        __asm__ volatile ("dpb %1,[POINT 4,%0,25]"
                : "+m"(job->meta) : "r"(tty_mode) : "cc");
#else
        job->meta &= ~((kword_t)DSH_JOB_TTY_MASK << DSH_JOB_TTY_SHIFT);
        job->meta |= (kword_t)(tty_mode & DSH_JOB_TTY_MASK) <<
            DSH_JOB_TTY_SHIFT;
#endif
}

/* Mark a fixed job-table slot vacant. */
static void
dsh_job_release(struct dsh_state *st,unsigned int slot)
{
        st->jobs[slot]=0;
}

/* At most two independent live job groups. Workers' exact scoped
 * children are not new independent jobs. Admission precedes RUN,
 * so a STOP can always publish without allocating memory. */
static int
dsh_job_admit(struct dsh_state *st)
{
        if(dsh_pipeline_worker_active || !st->jobs[0] || !st->jobs[1])
                return 1;
        dsh_diag_line("DSH: JOB TABLE FULL");
        return 0;
}

/*
 * Publish progress in a free fixed job slot and retain a bounded label for
 * job reporting.
 */
static int
dsh_job_store(struct dsh_state *st,
    const struct dsh_job_progress *progress,const kword_t *command)
{
        unsigned int i;
        struct dsh_job *job;
        for(i=0;i<2U;++i)
                if(!st->jobs[i]) break;
        if(i==2U) return -1;
        job=&st->job_storage[i];
        job->progress=*progress;
        /* A job label borrows only the admitted record's first word.
         * Preserve the old invalid-length/empty-label behavior. */
        job->label[0]=command?DSH_RECORD_LEN(command):0U;
        if(job->label[0]>DSH_S6_MAX_CHARS) job->label[0]=0U;
        if(job->label[0]>6U) job->label[0]=6U;
        job->label[1]=job->label[0]?command[1]:0U;
        st->jobs[i]=job;
        st->job_recent=i;
        return (int)i;
}

/* Common wait-event engine. The caller owns progress, not the engine.
 * Poll drains available events; a blocking wait returns on completion,
 * stop (unless ignored), interruption, or a permanent syscall error.
 * The return code describes the wait itself, not the child's exit code.
 * Blocking callers retain the full native status separately. The
 * persistent job descriptor keeps its existing eight-bit status field.
 * exact_mode: 0 group/job wait, 1 isolated worker child, 2 ordinary child. */
static int
dsh_wait_events(struct dsh_job_progress *j,unsigned int selector,
    unsigned int flags,int exact_mode,unsigned int *full_status)
{
        kword_t status;
        int pid;
        unsigned int kind;
        while(j->remaining) {
                pid=dsys_wait(selector,&status,flags);
                if(pid<=0) {
                        if(flags) return 0;
                        if(pid<0 && dsh_trap_collect()) return DSH_WAIT_INTERRUPTED;
                        return DSH_ERROR;
                }
                if(!(selector&SYS_WAIT_PGRP_FLAG) && (unsigned int)pid!=selector)
                        return DSH_ERROR;
                kind=SYS_WAIT_STATUS_KIND(status);
                if(kind==SYS_WAIT_EXITED) {
                        --j->remaining;
                        if((unsigned int)pid==j->last_pid) {
                                unsigned int value=SYS_WAIT_STATUS_VALUE(status);
                                dsh_job_set_status(j,value);
                                if(full_status) *full_status=value;
                        }
                        if(!j->remaining) dsh_job_set_state(j,DSH_JOB_DONE);
                } else if(kind==SYS_WAIT_STOPPED) {
                        if(exact_mode!=1) {
                                dsh_job_set_state(j,DSH_JOB_STOPPED);
                                if(!flags) return 1;
                        }
                } else {
                        /* The ordinary single-child wait preserves its
                         * original unexpected-event failure contract. */
                        if(exact_mode==2) return DSH_ERROR;
                        if(kind==SYS_WAIT_CONTINUED)
                                dsh_job_set_state(j,DSH_JOB_RUNNING);
                }
        }
        return 0;
}

/*
 * Wait for a newly launched child or group, publish interrupted or stopped
 * progress as needed and reclaim the interactive terminal.
 */
static int
dsh_wait_fresh(struct dsh_state *st,unsigned int pgrp,
    unsigned int last_pid,unsigned int count,const kword_t *label,
    int exact)
{
        struct dsh_job_progress j;
        unsigned int selector,mode,full_status=0;
        int rc;
        j.pgrp=pgrp;
        j.last_pid=last_pid;
        j.remaining=count;
        j.meta=0;
        selector=pgrp|(exact?0U:SYS_WAIT_PGRP_FLAG);
        do {
                rc=dsh_wait_events(&j,selector,0U,
                    exact?(dsh_pipeline_worker_active?1:2):0,&full_status);
                if(rc!=1 && rc!=DSH_WAIT_INTERRUPTED) break;
                mode=DSH_JOB_TTY_NONE;
                if((st->tty_attached && (st->interactive || exact)) ||
                    (exact && rc==DSH_WAIT_INTERRUPTED && st->interactive))
                        mode=dsh_tty_mode();
                dsh_job_set_state(&j,rc==1?DSH_JOB_STOPPED:DSH_JOB_RUNNING);
                dsh_job_set_tty(&j,mode);
                if(dsh_job_store(st,&j,label)>=0) break;
                if(rc==1) {rc=DSH_ERROR;break;}
                /* No slot: retain ownership and defer trap delivery. */
        } while(1);
        if(st->interactive) dsh_tty_take(st);
        if(rc==DSH_WAIT_INTERRUPTED) return DSH_ERROR;
        return rc?rc:(int)full_status;
}

/* Resolve an explicit slot or pgrp, or the newest eligible job.
 * Slot numbers and process group numbers are distinct namespaces. */
static int
dsh_job_find(struct dsh_state *st, unsigned int argc, kword_t **argv,
    int stopped_only, int include_done)
{
        unsigned int number,state,n;
        int i,explicit_slot,explicit_group;

        if (argc > 2U)
                return -2;
        explicit_slot = -1;
        explicit_group = 0;
        number = 0U;
        if (argc == 2U) {
                if (dsh_record_get(argv[1], 0U) == '%') {
                        if (dsh_parse_uint(argv[1], 1U, &number) != 0 ||
                            number == 0U || number > DSH_MAX_JOBS)
                                return -2;
                        explicit_slot = (int)number - 1;
                } else {
                        if (dsh_parse_uint(argv[1], 0U, &number) != 0)
                                return -2;
                        explicit_group = 1;
                }
        }
        /* Two slots: test the newer one first, then the other.
         * A reused slot is newer only on publication of a new job. */
        for(n=0U;n<2U;++n) {
                i=(int)(st->job_recent^n);
                struct dsh_job *job = st->jobs[i];

                if (!job || (explicit_slot >= 0 && i != explicit_slot) ||
                    (explicit_group && job->progress.pgrp != number))
                        continue;
                state = dsh_job_state(&job->progress);
                if ((!include_done && state == DSH_JOB_DONE) ||
                    (stopped_only && state != DSH_JOB_STOPPED))
                        continue;
                return i;
        }
        return -1;
}

/* Refresh an existing unfinished job with a nonblocking wait. */
static void
dsh_job_poll_one(struct dsh_state *st,unsigned int slot)
{
        struct dsh_job *job=st->jobs[slot];
        if(job && dsh_job_state(&job->progress)!=DSH_JOB_DONE)
                (void)dsh_wait_events(&job->progress,
                    (dsh_pipeline_worker_active?0U:SYS_WAIT_PGRP_FLAG) |
                    job->progress.pgrp,SYS_WAIT_NOHANG,0,0);
}

/*
 * Poll and list occupied job slots, releasing completed jobs after
 * reporting.
 */
static int
dsh_builtin_jobs(struct dsh_state *st, unsigned int argc)
{
        unsigned int i;
        unsigned int state;

        if (argc != 1U)
                return 2;
        for (i = 0U; i < DSH_MAX_JOBS; ++i)
                dsh_job_poll_one(st, i);
        for (i = 0U; i < DSH_MAX_JOBS; ++i) {
                if (!st->jobs[i])
                        continue;
                state = dsh_job_state(&st->jobs[i]->progress);
                (void)u_putc(1, '%');
                (void)u_put_uint(1, (kword_t)(i + 1U));
                (void)u_putc(1, ' ');
                (void)u_puts(1, state == DSH_JOB_STOPPED ? "STOPPED" :
                    state == DSH_JOB_DONE ? "DONE" : "RUNNING");
                if (state == DSH_JOB_DONE) {
                        (void)u_putc(1, ' ');
                        (void)u_put_uint(1,
                            (kword_t)dsh_job_status(&st->jobs[i]->progress));
                }
                if (st->jobs[i]->label[0] != 0U) {
                        (void)u_putc(1, ' ');
                        (void)u_put_s6(1, st->jobs[i]->label);
                }
                (void)u_crlf(1);
                if (state == DSH_JOB_DONE)
                        dsh_job_release(st, i);
        }
        return 0;
}

/* Both FG and BG resume a stopped group and publish only after CONT. */
static int
dsh_job_continue(struct dsh_job_progress *j)
{
        if (dsys_procctl(SYS_PROCCTL_EVENT_PGRP,
            SYS_EVENT_ARG(j->pgrp,SYS_EVENT_CONT)) < 0) return 1;
        dsh_job_set_state(j,DSH_JOB_RUNNING);
        return 0;
}

/*
 * Wait for a stored job, optionally manage foreground terminal ownership
 * and preserve stopped progress when appropriate.
 */
static int
dsh_wait_job_slot(struct dsh_state *st, unsigned int slot, int foreground)
{
        struct dsh_job *job;
        int rc;
        unsigned int full_status;

        job = st->jobs[slot];
        if (job == 0)
                return 0;
        dsh_job_poll_one(st, slot);
        if (dsh_job_state(&job->progress) == DSH_JOB_DONE) {
                rc = (int)dsh_job_status(&job->progress);
                dsh_job_release(st, slot);
                return rc;
        }
        if (foreground && st->tty_attached) {
                unsigned int mode;

                /* TTY_SETMODE is permitted only to the current foreground
                 * process group.  Restore the stopped job's terminal-global
                 * mode while DSH still owns the TTY, then hand foreground
                 * ownership to the job before CONT. A background job that
                 * has never owned the TTY needs ordinary cooked mode. */
                mode = dsh_job_tty_mode(&job->progress);
                if (mode == DSH_JOB_TTY_NONE)
                        mode = SYS_TTY_MODE_COOKED;
                dsh_tty_give(st, job->progress.pgrp, mode);
        }
        if (dsh_job_state(&job->progress) == DSH_JOB_STOPPED) {
                if (!foreground) return 1;
                if (dsh_job_continue(&job->progress)) {
                        if (st->tty_attached) dsh_tty_take(st);
                        return 1;
                }
        }
        full_status=dsh_job_status(&job->progress);
        rc=dsh_wait_events(&job->progress,
            (dsh_pipeline_worker_active?0U:SYS_WAIT_PGRP_FLAG) |
            job->progress.pgrp,0U,0,&full_status);
        if(rc==DSH_WAIT_INTERRUPTED)
                dsh_job_set_state(&job->progress,DSH_JOB_RUNNING);
        if(rc==1 || rc==DSH_WAIT_INTERRUPTED)
                dsh_job_set_tty(&job->progress,DSH_JOB_TTY_NONE);
        if (foreground && st->tty_attached) {
                unsigned int mode;

                mode = dsh_tty_mode();
                if (mode != DSH_JOB_TTY_NONE &&
                    (rc == DSH_WAIT_INTERRUPTED ||
                    dsh_job_state(&job->progress) == DSH_JOB_STOPPED))
                        dsh_job_set_tty(&job->progress, mode);
                dsh_tty_take(st);
        }
        if(rc==DSH_WAIT_INTERRUPTED) return DSH_ERROR;
        if(!rc) rc=(int)full_status;
        if(dsh_job_state(&job->progress)!=DSH_JOB_STOPPED || rc!=1)
                dsh_job_release(st,slot);
        return rc;
}

/* WAIT without a selector consumes all jobs. FG/BG retain their
 * worker refusal and their distinct eligible-state filters. */
static int
dsh_builtin_job_control(struct dsh_state *st,unsigned int argc,
    kword_t **argv,int op)
{
        unsigned int i;
        int slot,status=0;
        if (op==DSH_BI_WAIT) {
                if (argc>2U) return 2;
                if (argc!=2U) {
                        for(i=0U;i<DSH_MAX_JOBS;++i)
                                if(st->jobs[i]) status=dsh_wait_job_slot(st,i,0);
                        return status;
                }
        } else if (dsh_pipeline_worker_active) return 126;
        slot=dsh_job_find(st,argc,argv,op==DSH_BI_BG,op==DSH_BI_WAIT);
        if(slot<0) return -slot;
        if(op==DSH_BI_BG) return dsh_job_continue(&st->jobs[slot]->progress);
        return dsh_wait_job_slot(st,(unsigned int)slot,op==DSH_BI_FG);
}

/* Flatten a pipeline tree into a bounded vector of simple command stages. */
static int
dsh_pipeline_collect(const kword_t *n,const kword_t **stages,int *countp)
{
        if (PF62_TYPE(*n) == DSH_N_PIPE) {
                if (dsh_pipeline_collect(pf62_child(n,0U),stages,countp) != 0 ||
                    dsh_pipeline_collect(pf62_child(n,1U),stages,countp) != 0)
                        return -1;
                return 0;
        }
        if (PF62_TYPE(*n) != DSH_N_SIMPLE || *countp >= (int)DSH_PIPE_MAX_STAGES)
                return -1;
        stages[(*countp)++] = n;
        return 0;
}

/* A scoped child retains its complete subtree until EXIT. Retry only
 * temporary kernel transitions; never address the enclosing group. */
static int
dsh_wait_inner_pipeline(const int *pids,unsigned int count,int cancel);

/*
 * Publish a background job or cancel its exact children if no slot is
 * available; report its slot number on success.
 */
static int
dsh_publish_background(struct dsh_state *st, unsigned int pgrp,
    const int *pids, unsigned int count, const kword_t *label)
{
        struct dsh_job_progress j;
        int slot,own_sink=0;

        j.pgrp=pgrp;
        j.last_pid=(unsigned int)pids[count-1U];
        j.remaining=count;
        j.meta=(kword_t)DSH_JOB_TTY_NONE<<DSH_JOB_TTY_SHIFT;
        slot=dsh_job_store(st,&j,label);
        if (slot < 0) {
                dsh_diag_line("DSH: JOB TABLE FULL");
                (void)dsh_wait_inner_pipeline(pids,count,1);
                return DSH_ERROR;
        }
        if(dsh_pipeline_worker_active && dsys_isatty(1)<0) {
                int sink_rc=u_text_sink_attach(1);
                /* The job is already published; output is best effort. */
                if (sink_rc < -1) return 0;
                own_sink=sink_rc==0;
        }
        (void)u_putc(1, '%');
        (void)u_put_uint(1, (kword_t)((unsigned int)slot + 1U));
        (void)u_crlf(1);
        if(own_sink) (void)u_text_sink_detach();
        else if(dsh_pipeline_worker_active) (void)u_text_sink_flush();
        return 0;
}

static int dsh_exec_background_group(struct dsh_state *st,
    const kword_t *group);

/* Nested foreground pipelines belong to the enclosing job's group.
 * Only wait for direct stage children. On partial launch failure close
 * endpoints first, then terminate the started stages, not the group. */
static int
dsh_wait_inner_pipeline(const int *pids,unsigned int count,int cancel)
{
        unsigned int i,refused=0U,pass;
        kword_t status;
        int rc,result=0;
        if (cancel)
                for (i=0U;i<count;++i) {
                        do {
                                rc=dsys_procctl(SYS_PROCCTL_SCOPE_CANCEL,
                                    (unsigned int)pids[i]);
                                if(rc==SYS_SCOPE_CANCEL_BUSY) (void)dsys_sleep(1U);
                        } while(rc==SYS_SCOPE_CANCEL_BUSY);
                        if(rc) {refused|=1U<<i;result=DSH_ERROR;}
                }
        /* Reap accepted cancellations first, even if a different child
         * was refused. Still own every refused PID until its exact WAIT;
         * never substitute group TERM or discard a valid live child. */
        /* At most DSH_PIPE_MAX_STAGES bits: start with the accepted
         * children, then consume the refused mask exactly once. */
        for(pass=((1U<<count)-1U)^refused; ; pass=refused,refused=0U) {
                for (i=0U;pass;++i,pass>>=1U) {
                        if(!(pass&1U)) continue;
                        do {
                                rc=dsys_wait((unsigned int)pids[i],&status,0U);
                                if (rc<0 && dsh_trap_collect()) continue;
                                if (rc!=pids[i]) {result=DSH_ERROR;break;}
                                if (SYS_WAIT_STATUS_KIND(status)==SYS_WAIT_EXITED) {
                                        if (i+1U==count && result==0)
                                                result=(int)SYS_WAIT_STATUS_VALUE(status);
                                        break;
                                }
                        } while (1);
                }
                if (!refused) break;
        }
        return result;
}

#if !DSH_MINIMAL_PROFILE
static int dsh_launch_background_tree(struct dsh_state *,const kword_t *);
#endif

/*
 * Launch scoped pipeline stages with private pipe descriptors, wait or
 * publish the group, and clean up exact children on partial failure.
 */
static int
dsh_exec_pipeline(struct dsh_state *st, const kword_t *root, int background)
{
        const kword_t *stages[DSH_PIPE_MAX_STAGES];
        int count;
        int prev_read;
        int inner_pids[DSH_PIPE_MAX_STAGES];
        int started=0;
        int rc;
        kword_t pair;

        if (background && dsh_pipeline_worker_active) return 126;
        if(!dsh_job_admit(st)) return DSH_ERROR;
        count = 0;
        if (dsh_pipeline_collect(root, stages, &count) != 0 ||
            count == 0)
                return 126;
        /* Private pipe endpoints are always >= 3, so zero denotes
         * no owned endpoint. Keep each new pipe in its native pair. */
        prev_read = 0;
        /* On successful launches the next stage is exactly the number
         * of owned children. A partial failure still records its child. */
        while (started < count) {
                int infd;
                int outfd;
                unsigned int mode = SYS_RUN_SCOPED | (dsh_pipeline_worker_active ?
                    SYS_RUN_PGRP_INHERIT : (started == 0 ?
                    SYS_RUN_PGRP_NEW : SYS_RUN_PGRP_JOIN));

                pair = 0UL;
                if (started < count - 1) {
                        pair = dsh_fd_pipe();
                        if (pair == (kword_t)-1) {
                                pair = 0UL;
                                rc = DSH_ERROR;
                                goto pipeline_launch_fail;
                        }
                }
                infd = prev_read;
                outfd = pair ? (int)(pair & 0777777UL) : 1;
                /* The first child is also the new group leader. Write
                 * the launch result straight into the owned PID vector. */
                inner_pids[started] = -1;
                rc = dsh_exec_simple_node(st, stages[started], infd,
                    outfd, mode, (started && !dsh_pipeline_worker_active) ?
                    (unsigned int)inner_pids[0] : 0U, &inner_pids[started]);
                /* A post-RUN descriptor restoration failure still owns
                 * the child; record it before testing the launch status. */
                if (inner_pids[started] >= 0)
                        ++started;
                else if (rc == 0)
                        rc = DSH_ERROR;
                if (rc != 0)
                        goto pipeline_launch_fail;
                if (prev_read)
                        (void)dsh_fd_close(prev_read);
                if (pair)
                        (void)dsh_fd_close((int)(pair & 0777777UL));
                prev_read = (int)(pair >> 18U);
                if (started == 1 && !dsh_pipeline_worker_active) {
                        /* Noninteractive group workers cannot steal the
                         * original shell's foreground TTY ownership. */
                        if (!background && st->interactive &&
                            st->tty_attached)
                                dsh_tty_give(st, (unsigned int)inner_pids[0],
                                    SYS_TTY_MODE_COOKED);
                }
        }
        if (dsh_pipeline_worker_active)
                return dsh_wait_inner_pipeline(inner_pids,started,0);
        if (background)
                return dsh_publish_background(st, (unsigned int)inner_pids[0],
                    inner_pids,count,PF62_START(stages[0]));
        return dsh_wait_fresh(st,(unsigned int)inner_pids[0],
            (unsigned int)inner_pids[count-1],count,PF62_START(stages[0]),0);

pipeline_launch_fail:
        if (prev_read)
                (void)dsh_fd_close(prev_read);
        if (pair) {
                (void)dsh_fd_close((int)(pair >> 18U));
                (void)dsh_fd_close((int)(pair & 0777777UL));
        }
        (void)dsh_wait_inner_pipeline(inner_pids,started,1);
        if (!background && st->interactive && st->tty_attached)
                dsh_tty_take(st);
        return rc;
}

/* FOR preparation has its own short-lived scratch; the common loop
 * driver does not retain expanded values while a body is running. */
static int
dsh_for_assign(struct dsh_state *st,const kword_t *name,
    const kword_t *p)
{
        struct dsh_s6 key,value;
        (void)dsh_s6_from_counted(&key,name);
        return dsh_expand_record(st,p,&value,0) ||
            dsh_assign_var(st,&key,&value,0);
}
/*
 * Evaluate FOR, WHILE or UNTIL nodes with local loop depth and propagated
 * break, continue, return and exit requests.
 */
static int
dsh_exec_loop(struct dsh_state *st,const kword_t *n,int type)
{
        /* The validated postfix layout puts the body immediately before
         * the loop root in all three forms; the test precedes the body. */
        const kword_t *body=n-1U;
        int status=0;
        ++dsh_loop_depth;
        if(type==DSH_N_FOR) {
                const kword_t *name=PF62_START(n);
                const kword_t *p=name+dsh_record_words(name);
                unsigned int left=PF62_ARGC(*n)-1U;
                while(left--) {
                        if(dsh_for_assign(st,name,p)) {
                                status=DSH_ERROR;break;
                        }
                        p+=dsh_record_words(p);
                        status=dsh_exec_node(st,body);
                        if(dsh_loop_flow(st)<0) break;
                }
        } else {
                const kword_t *test=body-PF62_SPAN(*body);
                for(;;) {
                        int cond=dsh_exec_node(st,test);
                        int flow=dsh_loop_flow(st);
                        if(flow) {
                                status=cond;
                                if(flow<0) break;
                                continue;
                        }
                        if((type==DSH_N_WHILE && cond!=0) ||
                            (type==DSH_N_UNTIL && cond==0)) break;
                        status=dsh_exec_node(st,body);
                        if(dsh_loop_flow(st)<0) break;
                }
        }
        --dsh_loop_depth;
        return status;
}

/* Return selected body through out, null for no match; -1 on
 * expansion failure. Scratch dies before the selected body executes. */
static int
dsh_case_select(struct dsh_state *st,const kword_t *n,const kword_t **out)
{
        struct dsh_s6 value, pattern;
        struct dsh_mask pattern_quote;
        const kword_t *arm;
        int i;

        if (PF62_ARGC(*n) != 1U ||
            dsh_expand_record(st, ir58_arg(n,0), &value, 0) != 0)
                return -1;
        arm = pf62_child(n,0U);
        while (arm) {
                const kword_t *p;
                if (PF62_TYPE(*arm) != DSH_N_CASE_ARM)
                        return -1;
                p = PF62_START(arm);
                for (i = 0; i < (int)PF62_ARGC(*arm); ++i) {
                        if (dsh_expand_record(st, p, &pattern, &pattern_quote) != 0)
                                return -1;
                        if (dsh_wild_match(&value,&pattern,&pattern_quote,0,(int)pattern.len)) {
                                *out=pf62_child(arm,0U);
                                return 0;
                        }
                        p += dsh_record_words(p);
                }
                arm = pf62_child(arm,1U);
        }
        *out=0;
        return 0;
}

/* Tail transitions reuse this evaluator frame. Only evaluations whose
 * result must be inspected (conditions and non-final list elements)
 * recurse through the status-publishing boundary. */
static int
dsh_exec_node(struct dsh_state *st, const kword_t *n)
{
        int status, type;

        for (;;) {
                if (!n) {
                        status = DSH_ERROR;
                        break;
                }
                type = PF62_TYPE(*n);
                switch (type) {
                case DSH_N_EMPTY:
                        status = 0;
                        goto done;
                case DSH_N_SIMPLE:
                        status = dsh_exec_simple_node(st, n, 0, 1,
                            SYS_RUN_PGRP_INHERIT, 0U, 0);
                        goto done;
                case DSH_N_LIST:
                case DSH_N_AND:
                case DSH_N_OR:
                case DSH_N_IF:
                        status = dsh_exec_node(st, pf62_child(n, 0U));
                        if (dsh_flow_pending(st))
                                goto done;
                        if ((type == DSH_N_AND && status != 0) ||
                            (type == DSH_N_OR && status == 0))
                                goto done;
                        if (type == DSH_N_IF && status != 0) {
                                n = pf62_child(n, 2U);
                                if (!n) {
                                        status = 0;
                                        goto done;
                                }
                        } else
                                n = pf62_child(n, 1U);
                        break;
                case DSH_N_NOT:
                        status = dsh_exec_node(st, pf62_child(n, 0U));
                        if (!dsh_flow_pending(st))
                                status = status == 0 ? 1 : 0;
                        goto done;
                case DSH_N_FOR:
                case DSH_N_WHILE:
                case DSH_N_UNTIL:
                        status = dsh_exec_loop(st,n,type);
                        goto done;
                case DSH_N_CASE:
                        if (dsh_case_select(st, n, &n)) {
                                status = DSH_ERROR;
                                goto done;
                        }
                        if (!n) {
                                status = 0;
                                goto done;
                        }
                        break;
                case DSH_N_GROUP:
                        n = pf62_child(n, 0U);
                        break;
                case DSH_N_PIPE:
                        status = dsh_exec_pipeline(st, n, 0);
                        goto done;
                case DSH_N_BG:
#if DSH_MINIMAL_PROFILE
                        if (dsh_pipeline_worker_active || dsh_background_group_active) {
                                status=126; goto done;
                        }
#else
                        if (dsh_pipeline_worker_active) {
                                status=dsh_launch_background_tree(st,pf62_child(n,0U));
                                goto done;
                        }
#endif
                        n=pf62_child(n,0U);
                        type=PF62_TYPE(*n);
                        if (type==DSH_N_PIPE || type==DSH_N_SIMPLE)
                                status=dsh_exec_pipeline(st,n,1);
                        else if (type==DSH_N_GROUP)
                                status=dsh_exec_background_group(st,n);
                        else
                                status=126;
                        goto done;
                case DSH_N_DEF:
                        status = dsh_define_function(st, n);
                        goto done;
                case DSH_N_SUBST:
                        status = 126;
                        goto done;
                default:
                        status = DSH_ERROR;
                        goto done;
                }
        }
done:
        /* Publish every completed command, including recursive children. */
        status = dsh_fd_status(st, status);
        st->status = (unsigned int)status;
        (void)dsh_trap_poll(st);
        return status;
}

/* Private minimal pull parser: retain line admission and exact
 * token/node budgets. Single-line commands never stage source text.
 * Continuation consumes each admitted line before reading the next. */
void
dsh_script_init(struct dsh_script *script)
{
        if(script) {
                dsh_heap_free(script->tokens);
                script->tokens=0;
        }
}

/* Reader only. Lexical admission now belongs to the lookahead. */
int
dsh_pull_line(struct dsh_pull *in)
{
        int rc;
        if(in->mode==1) dsh_put_prompt(in->st,1);
        rc=in->mode==1?dsh_getline_tty(in->st):dsh_read_line_fd(in->fd);
        if(rc) {
                in->read_rc=rc;
                return DSH_E_SYNTAX;
        }
        in->line=&dsh_input_line;
        return 1;
}

/*
 * Parse input into bounded postfix records, detach the active body during
 * evaluation and restore the reusable parser workspace.
 */
int
dsh_script_pull_fd(struct dsh_state *st,struct dsh_script *script,
    const struct dsh_line *line,int fd,int mode,
    int *status,int *read_rc)
{
        struct dsh_pull in;
        struct dsh_script *saved;
        kword_t *body;
        unsigned int base=dsh_nodes_active,root,used;
        int rc;
        *status=mode==2?0:(int)st->status;
        *read_rc=0;
        in.st=st;in.script=script;in.line=line;in.fd=fd;
        in.mode=mode;in.read_rc=0;
        rc=dsh_parse_reader(&in,base>=DSH_PARSE_MAX_NODES?
            0U:DSH_PARSE_MAX_NODES-base,&root,&used);
        *read_rc=in.read_rc;
        if(rc) {
                dsh_script_init(script);
                return rc;
        }
        if(!used) return DSH_OK;
        body=script->tokens;
        script->tokens=0;
        dsh_nodes_active=base+used;
        saved=dsh_script_workspace;
        dsh_script_workspace=script;
        *status=dsh_exec_node(st,body+root);
        dsh_script_workspace=saved;
        dsh_nodes_active=base;
        dsh_script_init(script);
        script->tokens=body;
        return DSH_OK;
}

/*
 * Parse and evaluate one input line through the shared script reader and
 * report syntax failure.
 */
int
dsh_execute_line(struct dsh_state *st,const struct dsh_line *line,
    struct dsh_script *script)
{
        int rc,status,read_rc;
        dsh_script_init(script);
        rc=dsh_script_pull_fd(st,script,line,0,2,&status,&read_rc);
        dsh_script_init(script);
        if(!rc) return status;
        dsh_diag_line("DSH: SYNTAX");
        return DSH_ERROR;
}

#include "dsh_pipe_worker.h"
#include "dsh_pipe_functions.h"

/* Regular ASTs use the compact executor's existing validated postfix wire.
 * Lower before RUN: no source quoting, line reconstruction or heredoc
 * delimiter synthesis. Preserve the existing exported-environment group
 * worker semantics and the full postfix span limit. */
static int
dsh_group_transfer(int fd,kword_t *p,unsigned int words,int writing)
{
        int n;
        while(words) {
                n=writing ? dsys_write_words(fd,p,words|SYS_WRITE_PIPE_NOEVENT) :
                    dsys_read_words(fd,p,words);
                if(n<=0 || (unsigned int)n>words) return -1;
                p+=n;words-=(unsigned int)n;
        }
        return 0;
}

/*
 * Launch a scoped background worker, stream a framed postfix body and
 * publish the job or cancel it on transfer failure.
 */
static int
dsh_exec_background_group(struct dsh_state *st,const kword_t *group)
{
        static const kword_t label[]={5U,0424547515600UL};
        kword_t pair, header;
        const kword_t *root;
        int read_fd,write_fd,pid,rc;

        if(!dsh_job_admit(st)) return DSH_ERROR;
        root=pf62_child(group,0U);
        header=(0137UL<<18U)|PF62_SPAN(*root);
        pair=dsh_fd_pipe();
        if(pair==(kword_t)-1)
                return DSH_ERROR;
        read_fd=(int)((pair>>18U)&0777777UL);
        write_fd=(int)(pair&0777777UL);
        rc=dsh_launch_worker(st,0,read_fd,1,&pid);
        (void)dsh_fd_close(read_fd);
        if(rc!=0) {
                (void)dsh_fd_close(write_fd);
                return rc;
        }
        rc=dsh_group_transfer(write_fd,&header,1U,1);
        if(!rc)
                rc=dsh_group_transfer(write_fd,(kword_t *)PF62_START(root),
                    (unsigned int)(header&0777777UL),1);
        (void)dsh_fd_close(write_fd);
        if(rc!=0) {
                (void)dsh_wait_inner_pipeline(&pid,1U,1);
                return DSH_ERROR;
        }
        return dsh_publish_background(st,(unsigned int)pid,&pid,1U,label);
}


/* Keep the top-level record budget when executing a received list. */
static int
dsh_group_run_records(struct dsh_state *st,const kword_t *root)
{
        int rc;
        while(PF62_TYPE(*root)==DSH_N_LIST) {
                rc=dsh_group_run_records(st,pf62_child(root,0U));
                if(st->exit_requested)
                        return rc;
                root=pf62_child(root,1U);
        }
        dsh_nodes_active=PF62_COUNT(*root);
        rc=dsh_exec_node(st,root);
        dsh_nodes_active=0U;
        return rc;
}

/*
 * Receive and validate a bounded postfix body, requiring exact framing and
 * EOF and draining input on allocation refusal.
 */
static kword_t *
dsh_ir_receive(unsigned int *out)
{
        kword_t header,extra,*body;
        unsigned int words;
        if(dsh_group_transfer(0,&header,1U,0) ||
            (header>>18U)!=0137UL || !(header&0777777UL) ||
            (header&0777777UL)>PF62_MAX_WORDS) return 0;
        words=(unsigned int)(header&0777777UL);
        body=dsh_heap_alloc(words);
        if(!body) {
                /* RUN admitted the receiver; consume its promised body
                 * even on heap refusal so the sender does not hit PIPE. */
                while(words-- && !dsh_group_transfer(0,&extra,1U,0)) ;
                return 0;
        }
        if(!dsh_group_transfer(0,body,words,0) &&
            dsys_read_words(0,&extra,1U)==0 && !pf62_validate(body,words)) {
                *out=words;
                return body;
        }
        dsh_heap_free(body);
        return 0;
}

/*
 * Receive validated postfix records, execute the background group and
 * release its body storage.
 */
int
dsh_ir_worker(struct dsh_state *st)
{
        unsigned int words;
        kword_t *body=dsh_ir_receive(&words);
        int rc=DSH_ERROR;
        if(!body) return rc;
#if DSH_MINIMAL_PROFILE
        dsh_background_group_active=1U;
#endif
        rc=dsh_group_run_records(st,body+words-1U);
        dsh_heap_free(body);
        return rc;
}

#if !DSH_MINIMAL_PROFILE
/* A standard-profile local supervisor borrows the validated subtree. */
static int
dsh_launch_background_tree(struct dsh_state *st,const kword_t *root)
{
        static const kword_t label[]={2U,0424700000000UL};
        int pid,rc;
        rc=dsh_launch_pipeline_worker(st,0U,0,SYS_RUN_SCOPED|SYS_RUN_PGRP_INHERIT,
            0U,&pid,DSH_BI_NONE,PF62_START(root),PF62_SPAN(*root));
        if(rc) return rc;
        return dsh_publish_background(st,(unsigned int)pid,&pid,1U,label);
}
#endif
