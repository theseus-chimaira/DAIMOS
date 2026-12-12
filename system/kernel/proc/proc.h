/**
 * @file proc.h
 * @brief Compact DAIMOS process-table, u-area, scheduler, session, and TTY ABI.
 *
 * A process descriptor is exactly three 36-bit words.  Stable executive state
 * is kept in a separately allocated u-area whose layout is shared with the
 * PDP-6 assembly context switcher.  Constants in this header therefore form a
 * kernel-internal ABI: changes to field widths or offsets must be reflected in
 * proc_pdp6.s and the corresponding validation tests.
 */
#ifndef DAIMON_PROC_H
#define DAIMON_PROC_H

#include "kcore.h"

/*
 * Process slots are a logical resource, not a promise that every process is
 * resident.  The boot-time table size is chosen to keep idle descriptor and
 * swap-record overhead small while leaving realistic concurrency headroom:
 * Eight slots at 32K, plus two slots for each additional 8K, capped at
 * 64 slots at 256K. The external slot/PID field remains 8 bits, so 256
 * remains the architectural format maximum.
 */
#define PROC_MAX_SLOTS       256U
#define PROC_MIN_SLOTS         8U
#define PROC_ROOT_RESERVED_SLOTS 2U
#define PROC_WORDS             3U
#define PROC_NO_SLOT         0400U
#define PROC_SCHED_SWAP_REQUEST 0400UL
#define PROC_SCHED_QUANTUM_TICKS    4U
/* SIDL-only RH bit 1: unpublished RUN VM rollback awaits slot-0 retry.
 * RH bit 0 already stages the PURE executable backing mount extension.
 * Neither bit is a runnable-queue link before the child becomes SRUN. */
#define PROC_SIDL_DISCARD_VM_PENDING 02UL

#define PROC_FREE   0U
#define PROC_SIDL   1U
#define PROC_SRUN   2U
#define PROC_SLEEP  3U
#define PROC_ZOMB   4U
#define PROC_STOP   6U

/* meta RH: pgrp:8, parent-slot:8, flags:2.  meta LH retains initial entry PC. */
#define PROC_PGRP_MASK       0377UL
#define PROC_PGRP_SHIFT          0U
#define PROC_PARENT_MASK     0377UL
#define PROC_PARENT_SHIFT       8U
#define PROC_FLAGS_MASK         03UL
#define PROC_FLAGS_SHIFT        16U
#define PROC_F_TRANSITION       01U
#define PROC_F_UAREA            02U
#define PROC_HALF_MASK      0777777UL
#define PROC_HALF_SHIFT         18U
#define PROC_ENTRY_SHIFT        18U

/*
 * sched LH: nice:6, recent-CPU:4, sleep-age:3, wait-class:2, state:3.
 * sched RH is state-dependent: a wait channel while sleeping, the intrusive
 * runnable-queue link while PROC_SRUN, and zombie scope after exit.  Nice is
 * stored biased by 20.  The small recent-CPU and sleep-age fields deliberately
 * saturate.
 */
#define PROC_NICE_MIN       (-20)
#define PROC_NICE_MAX          19
#define PROC_NICE_BIAS         20U
#define PROC_NICE_MASK         077UL
#define PROC_NICE_SHIFT        18U
#define PROC_CPU_MASK          017UL
#define PROC_CPU_SHIFT         24U
#define PROC_SLEEP_MASK        07UL
#define PROC_SLEEP_SHIFT       28U
#define PROC_WAIT_MASK         03UL
#define PROC_WAIT_SHIFT        31U
#define PROC_STATE_MASK        07UL
#define PROC_STATE_SHIFT       33U
#define PROC_SCHED_RH_MASK  PROC_HALF_MASK
#define PROC_CPU_SLEEP_BITS \
        (((kword_t)PROC_CPU_MASK << PROC_CPU_SHIFT) | \
        ((kword_t)PROC_SLEEP_MASK << PROC_SLEEP_SHIFT))
#define PROC_STATE_BITS \
        ((kword_t)PROC_STATE_MASK << PROC_STATE_SHIFT)
#define PROC_STATE_LO_BITS \
        ((kword_t)03UL << PROC_STATE_SHIFT)
#define PROC_SCHED_DEFAULT \
        ((kword_t)PROC_NICE_BIAS << PROC_NICE_SHIFT)

#define PROC_WAIT_NONE      0U
#define PROC_WAIT_EVENT     1U
#define PROC_WAIT_CHILD     2U
#define PROC_WAIT_INTR      3U

/*
 * Each active process allocates a stable executive u-area from
 * kernel-dynamic core.  It contains one overlaid CPU context image followed by
 * that process's private cwd/file table and kernel stack.  User-preemption and
 * sleeping-executive register images are mutually exclusive: a sleeping
 * syscall keeps its eventual user-return frame on the stable private kernel
 * stack, so both scheduler states share AC0..AC17 and the saved PI return word.
 * The u-area never moves
 * with the relocatable
 * user extent and remains resident while the process is swapped, so a sleeping
 * executive continuation cannot retain stale physical stack addresses.
 *
 * meta LH initially carries the executable entry PC.  proc_user_context_init()
 * consumes that value and repurposes the same half-word as the stable u-area
 * physical base; the three-word process descriptor therefore does not grow.
 */
/* 269-word private executive stack; two tail metadata words. */
#define PROC_UAREA_WORDS        0510UL
/*
 * One compact control word precedes cwd/file state.  Descriptors 0..15 are
 * ordinary two-word FILE records. UID9, GID9 and UMASK9 fit in the one
 * credential word. The formerly unused u-area word 067 carries the v881
 * post-VM deferred-finalizer marker and its low-18-bit exit status. While
 * a normal RUN process remains DISK-backed (not finalizing), v1507 also
 * stores a transient failed-restore retry epoch in this same word.
 * This does not add a process state or any permanent resident allocation;
 * descriptor mount bits do not require an extension bitmap.
 * Low bit 0 of the separate control word carries the pipe
 * event, bit 1 marks a live direct user mapping, and bit 2 marks an
 * unrecoverable user fault or post-commit EXEC error whose private
 * kernel continuation is still closing FILE resources.
 * Session and domain IDs share this already-resident word; process-group ID
 * lives in meta RH so it survives after EXIT releases the u-area and group WAIT can
 * reap zombies.
 */
#define PROC_FDCTL_OFFSET        0024UL
#define PROC_FILE_CWD_OFFSET     0025UL
#define PROC_FILE_TABLE_OFFSET   0026UL
#define PROC_CRED_OFFSET         0066UL
#define PROC_CRED_SCOPED         ((kword_t)1UL << 35U)
/* Bits 32..34 of CRED are an owner-only native event catch mask.
 * UID/GID/UMASK and executable identity remain independent. */
#define PROC_CATCH_SHIFT             32U
#define PROC_CATCH_MASK               07UL
#define PROC_UMASK_SHIFT             9U
#define PROC_UMASK_MASK           0777UL
#define PROC_USTACK_BASE         0070UL
#define PROC_SESSION_MASK         0377UL
#define PROC_SESSION_SHIFT            3U
#define PROC_DOMAIN_MASK          0377UL
#define PROC_DOMAIN_SHIFT            11U
#define PROC_EVENT_MASK           0177UL
#define PROC_EVENT_SHIFT             19U
/* Deferred fatal precedence: HUP > INT > TERM > PIPE. These bits remain
 * owned by the u-area until the process itself starts private teardown.
 * The pending bitmap is not a process-table allocation or a signal queue. */
/* Event 7 uses one spare low control-word bit; events 0..6 stay packed. */
#define PROC_PIPE_EVENT_BIT            01UL
/* Mapping or EXEC VM transaction hold. With VM_NONE, only a saved
 * executive continuation is eligible; never a user APR restore. */
#define PROC_USER_MAP_BIT              02UL
#define PROC_FATAL_CLOSE_BIT           04UL
#define PROC_FINALIZE_OFFSET          067UL
/* Shared word 067: FINALIZE bit 35 and exit status, or for ordinary
 * nonresident RUN owners, swap-retry bit 32 plus a 17-bit timer epoch.
 * With FINALIZE set, bit 32 instead records that this specific teardown
 * owner has already registered its first refusal (v1763). These owners
 * are exclusive: a process cannot restore from swap while finalizing.
 * Successful restoration and expiration retire the swap retry tag. */
/* v1906: ONLY during TRANSITION-held RAW PURE FULL rollback, the RH
 * contains the original provisional PROCESS target base instead of
 * a swap retry clock epoch. v1917 FULL saves both original physical
 * identities before target pin/load: the 0200-aligned RAW base divided
 * by 0200 occupies eleven unused LH bits (below lifecycle flags).
 * A zero target denotes no allocated scratch (or proven retirement).
 * An invalid nonzero target remains quarantined.
 * The PURE service preserves this word when arming deferred recovery.
 * The slot-0
 * reaper requires exact target absence before clearing TRANSITION.
 * The scheduler never dispatches a TRANSITION-held owner. No new
 * per-process or permanent resident storage is introduced. */
#define PROC_FINALIZE_MARK            ((kword_t)1UL << 35U)
#define PROC_FINALIZE_PREVM           ((kword_t)1UL << 33U)
#define PROC_FINISH_RETRY_ARMED_V1763  ((kword_t)1UL << 32U)
#define PROC_SWAP_RETRY_TAG_V1507     ((kword_t)1UL << 32U)
#define PROC_PURE_FULL_ESCROW_V1917(source, target) \
        (PROC_SWAP_RETRY_TAG_V1507 | (((source) >> 7U) << 18U) | (target))
#define PROC_PURE_FULL_SOURCE_V1917(word) \
        ((((word) >> 18U) & 03777UL) << 7U)
/* v1919: distinguish in-place transactions from a FULL rollback with
 * no scratch. Bits 29/30 are outside the aligned source and lifecycle
 * fields. They never denote a timer deadline or terminal owner. */
#define PROC_PURE_DROP_TAG_V1919      ((kword_t)1UL << 29U)
#define PROC_PURE_PREFIX_TAG_V1919    ((kword_t)1UL << 30U)
#define PROC_PURE_KIND_MASK_V1919     \
        (PROC_PURE_DROP_TAG_V1919 | PROC_PURE_PREFIX_TAG_V1919)
#define PROC_PURE_INPLACE_ESCROW_V1919(source, kind) \
        (PROC_PURE_FULL_ESCROW_V1917(source, 0UL) | (kind))
/* v1920: a terminal transaction uses bit31 and the same source
 * sector field, with FINALIZE status still in the RH. PREVM retains
 * this identity until the exact RAW range is proven absent. */
#define PROC_PURE_TERM_TAG_V1920      ((kword_t)1UL << 31U)
#define PROC_PURE_TERM_ESCROW_V1920(source) \
        (PROC_PURE_TERM_TAG_V1920 | (((source) >> 7U) << 18U))
#define PROC_SWAP_RETRY_TICKS_V1507   0100U
#define PROC_TIMER_TAG_RH            0400000UL
#define PROC_TIMER_CLOCK_MASK         0377777UL
#define PROC_STOP_MASK              03UL
#define PROC_STOP_SHIFT              26U
#define PROC_STOP_JOB                01U
#define PROC_STOP_MM                 02U
#define PROC_REPORT_MASK             03UL
#define PROC_REPORT_SHIFT               28U
#define PROC_REPORT_NONE              0U
#define PROC_REPORT_STOPPED           1U
#define PROC_REPORT_CONTINUED         2U
/* Top six control-word bits encode NO_TTY, DETACHED, or tty-id+2. */
#define PROC_TTY_MASK                 077UL
#define PROC_TTY_SHIFT                   30U
#define PROC_TTY_NO_TTY                 0U
#define PROC_TTY_DETACHED               1U
#define PROC_TTY_ATTACHED_BASE          2U
#define PROC_TTY_COUNT                  21U
#define PROC_TTY_PENDING_SHIFT           16U
#define PROC_TTY_PENDING_MASK          0777UL
#define PROC_TTY_MODE_SHIFT               25U
#define PROC_TTY_MODE_MASK               07UL
#define PROC_TTY_MODE_CANONICAL          01U
#define PROC_TTY_MODE_ECHO               02U
#define PROC_TTY_MODE_SIGNALS            04U
#define PROC_TTY_MODE_COOKED \
        (PROC_TTY_MODE_CANONICAL | PROC_TTY_MODE_ECHO | \
        PROC_TTY_MODE_SIGNALS)
#define PROC_TTY_CR_PENDING              ((kword_t)1UL << 28U)
#define PROC_TTY_ROUTE_SHIFT              29U
#define PROC_TTY_ROUTE_MASK               037UL
#define PROC_TTY_ROUTE_BITS +        ((kword_t)PROC_TTY_ROUTE_MASK << PROC_TTY_ROUTE_SHIFT)
#define PROC_TTY_INPUT_EOF               -2
#define PROC_TTY_INPUT_REPEAT            -3
#define PROC_ZOMB_SESSION_MASK       0377UL
#define PROC_ZOMB_SESSION_SHIFT          0U
#define PROC_ZOMB_DOMAIN_MASK        0377UL
#define PROC_ZOMB_DOMAIN_SHIFT           8U
#define PROC_ZOMB_SCOPE_MASK \
        (PROC_ZOMB_SESSION_MASK | \
        (PROC_ZOMB_DOMAIN_MASK << PROC_ZOMB_DOMAIN_SHIFT))
#define PROC_SWAP_BACKING_OFFSET \
        0506UL
#define PROC_BRK_OFFSET          0507UL
/* Initial VM floor is APR-aligned: its low ten bits hold half the
 * even-sized startup/stack span. Zero is reserved for stackless XIP. */
#define PROC_BRK_FLOOR_V1(word) (((word) >> 18U) & 0776000UL)
#define PROC_BRK_SPAN_V1(word) ((((word) >> 18U) & 01777UL) * 2UL)
/*
 * The PDP-6 PUSH instruction increments the kernel SP before storing.
 * With the SP based at PROC_USTACK_BASE, the last legal pushed word is
 * PROC_SWAP_BACKING_OFFSET - 1; the backing word itself is not stack.
 */
#define PROC_KSTACK_WORDS \
        (PROC_SWAP_BACKING_OFFSET - PROC_USTACK_BASE - 1UL)

/** Three-word resident process descriptor. */
struct proc {
        kword_t meta;
        kword_t vm_state;       /* LH user words, RH backend-private VM state. */
        kword_t sched;
};

extern struct proc *proc_table;
extern unsigned int proc_slots;
extern unsigned int proc_high_slot;
extern kword_t proc_current_slot;
extern struct proc *proc_current_ptr;
extern kword_t proc_sched_cursor;
extern kword_t proc_sched_deferred_ticks;
extern kword_t proc_runq_head;
extern kword_t proc_rt_owner;
extern kword_t proc_timer_clock;
extern kword_t proc_timer_next;
extern kword_t mach_kernel_stack_base;

/** Allocate and initialize the runtime-sized process and swap tables. */
int proc_boot_init(void);
unsigned int proc_slots_for_core(kword_t core_words);
/** Claim a FREE process slot and initialize its parent/scheduler state. */
int proc_slot_claim(unsigned int parent_slot);
/** Complete EXIT after switching away from the dying process kernel stack. */
int proc_exit_finish(int status);
/** Release one process slot and publish FREE or ZOMB terminal state. */
int proc_finish_slot(unsigned int slot, unsigned int status);
/* Owner-only EXIT after proc_current_slot has been cleared for idle teardown. */
int proc_finish_slot_owner_v932(unsigned int slot, unsigned int status);
/** Release one process's stable kernel u-area.
 * Return MM_OK on success/absence, MM_ERR_BUSY for a pinned extent, or
 * MM_ERR_INVAL for an invalid base/type/owner. Nonzero preserves its
 * original descriptor and stable retry owner. */
int proc_uarea_release(unsigned int slot, struct proc *p);
/** Release a session TTY; -1 retains MM ownership for caller retry. */
int proc_tty_release_session(unsigned int session, unsigned int leaving_slot);
/** Apply a validated event to one process descriptor. */
int proc_event_apply(unsigned int slot, unsigned int event);
void proc_exit_current(int status);
int proc_slot_discard(unsigned int slot);
int proc_child_hierarchy(unsigned int child_slot, unsigned int mode,
    unsigned int requested_pgrp);
int proc_tty_read_enter(void);
int proc_tty_input(unsigned int tty, unsigned int ch);
void proc_tty_line_reset(unsigned int tty);
/* Preserve MM_ERR_BUSY (-5) versus MM_ERR_INVAL (-4) on rejected release. */
int proc_tty_line_try_reset_v897(unsigned int tty);
int proc_tty_mode_set(unsigned int tty, unsigned int mode);
int proc_tty_output_route_get(unsigned int tty);
int proc_tty_output_route_set(unsigned int tty, unsigned int sink);
int proc_tty_output(unsigned int ch);
int proc_tty_pending_take(unsigned int tty);
int proc_tty_pending_store(unsigned int tty, unsigned int ch);
void proc_sched_resched_current(void);
kword_t proc_scope_id(const struct proc *p);
int proc_wait_child(void);
kword_t proc_comm(const struct proc *p);
int proc_image_text_readchar(unsigned int slot, unsigned int view,
    kword_t off, unsigned int *chp);
#define PROC_IMAGE_VIEW_NAME         0U
#define PROC_IMAGE_VIEW_CMDLINE      1U
#define PROC_IMAGE_VIEW_ENVIRONMENT  2U
int proc_wait_event(volatile kword_t *eventp);
int proc_wait_event_intr(volatile kword_t *eventp);
void proc_wakeup_event(volatile kword_t *eventp);
void proc_runq_add(unsigned int slot);
void proc_runq_remove(unsigned int slot);
unsigned int proc_sched_tick_select(void);
unsigned int proc_sched_resched_select(void);
int proc_nice_value(int slot);
int proc_nice_current(int value);
int proc_rt_control(unsigned int command);
int proc_sleep_ticks(unsigned int ticks);
int proc_swap_victim(unsigned int exclude_owner);
/** Allocate a stable u-area and seed the initial user/kernel context. */
int proc_user_context_init(unsigned int slot, kword_t entry, kword_t stack,
    kword_t ac1, kword_t ac2, kword_t ac3);
void proc_sched_pi_tick(void);

#define PROC_PGRP(p) \
        ((unsigned int)(((p)->meta >> PROC_PGRP_SHIFT) & PROC_PGRP_MASK))
#define PROC_PARENT_SLOT(p) \
        ((unsigned int)(((p)->meta >> PROC_PARENT_SHIFT) & PROC_PARENT_MASK))
#define PROC_FLAGS(p) \
        ((unsigned int)(((p)->meta >> PROC_FLAGS_SHIFT) & PROC_FLAGS_MASK))
#define PROC_TRANSITION(p) \
        (((p)->meta & ((kword_t)PROC_F_TRANSITION << PROC_FLAGS_SHIFT)) != 0UL)
#define PROC_HAS_UAREA(p) \
        (((p)->meta & ((kword_t)PROC_F_UAREA << PROC_FLAGS_SHIFT)) != 0UL)
#define PROC_META_LH(p) \
        ((kword_t)(((p)->meta >> PROC_HALF_SHIFT) & PROC_HALF_MASK))
#define PROC_UAREA_BASE(p) PROC_META_LH(p)
#define PROC_ENTRY(p) PROC_META_LH(p)
#define PROC_EXIT_STATUS(p) PROC_META_LH(p)
#define PROC_SET_META_LH(p, v) \
        ((p)->meta = ((p)->meta & PROC_HALF_MASK) | \
        (((kword_t)(v) & PROC_HALF_MASK) << PROC_HALF_SHIFT))
#define PROC_SET_PGRP(p, v) \
        ((p)->meta = ((p)->meta & \
        ~((kword_t)PROC_PGRP_MASK << PROC_PGRP_SHIFT)) | \
        (((kword_t)(v) & PROC_PGRP_MASK) << PROC_PGRP_SHIFT))
#define PROC_SET_PARENT_SLOT(p, v) \
        ((p)->meta = ((p)->meta & \
        ~((kword_t)PROC_PARENT_MASK << PROC_PARENT_SHIFT)) | \
        (((kword_t)(v) & PROC_PARENT_MASK) << PROC_PARENT_SHIFT))
#define PROC_UAREA_WORD(p, off) \
        (((kword_t *)(unsigned long)PROC_UAREA_BASE(p))[(off)])
#define PROC_CTL_WORD(p) PROC_UAREA_WORD((p), PROC_FDCTL_OFFSET)
#define PROC_CRED_WORD(p) PROC_UAREA_WORD((p), PROC_CRED_OFFSET)
#define PROC_UMASK(p) \
        ((unsigned int)((PROC_CRED_WORD(p) >> PROC_UMASK_SHIFT) & \
            PROC_UMASK_MASK))
#define PROC_UID(p) \
        ((unsigned int)((PROC_CRED_WORD(p) >> 18U) & 0777UL))
#define PROC_GID(p) \
        ((unsigned int)(PROC_CRED_WORD(p) & 0777UL))
#define PROC_SWAP_BACKING_WORD(p) \
        PROC_UAREA_WORD((p), PROC_SWAP_BACKING_OFFSET)
#define PROC_BRK_WORD(p) PROC_UAREA_WORD((p), PROC_BRK_OFFSET)
#define PROC_FINALIZE_WORD(p) PROC_UAREA_WORD((p), PROC_FINALIZE_OFFSET)
#define PROC_USER_MAPPING_HELD(p) \
        ((PROC_CTL_WORD(p) & PROC_USER_MAP_BIT) != 0UL)
#define PROC_SESSION(p) \
        ((unsigned int)((PROC_CTL_WORD(p) >> PROC_SESSION_SHIFT) & \
        PROC_SESSION_MASK))
#define PROC_DOMAIN(p) \
        ((unsigned int)((PROC_CTL_WORD(p) >> PROC_DOMAIN_SHIFT) & \
        PROC_DOMAIN_MASK))
#define PROC_EVENTS(p) \
        ((unsigned int)(((PROC_CTL_WORD(p) >> PROC_EVENT_SHIFT) & \
        PROC_EVENT_MASK) | \
        ((PROC_CTL_WORD(p) & PROC_PIPE_EVENT_BIT) != 0UL ? 0200U : 0U)))
#define PROC_STOP_REASONS(p) \
        ((unsigned int)((PROC_CTL_WORD(p) >> PROC_STOP_SHIFT) & \
        PROC_STOP_MASK))
#define PROC_WAIT_REPORT(p) \
        ((unsigned int)((PROC_CTL_WORD(p) >> PROC_REPORT_SHIFT) & \
        PROC_REPORT_MASK))
#define PROC_TTY_STATE(p) \
        ((unsigned int)((PROC_CTL_WORD(p) >> PROC_TTY_SHIFT) & \
        PROC_TTY_MASK))
#define PROC_NICE_ENCODED(p) \
        ((unsigned int)(((p)->sched >> PROC_NICE_SHIFT) & PROC_NICE_MASK))
#define PROC_CPU_PENALTY(p) \
        ((unsigned int)(((p)->sched >> PROC_CPU_SHIFT) & PROC_CPU_MASK))
#define PROC_SLEEP_AGE(p) \
        ((unsigned int)(((p)->sched >> PROC_SLEEP_SHIFT) & PROC_SLEEP_MASK))
#define PROC_WAIT_CLASS(p) \
        ((unsigned int)(((p)->sched >> PROC_WAIT_SHIFT) & PROC_WAIT_MASK))
#define PROC_STATE(p) \
        ((unsigned int)(((p)->sched >> PROC_STATE_SHIFT) & PROC_STATE_MASK))
#define PROC_IS_FREE(p) \
        (((p)->sched & PROC_STATE_BITS) == 0UL)
#define PROC_IS_FREE_OR_ZOMB(p) \
        (((p)->sched & PROC_STATE_LO_BITS) == 0UL)
#define PROC_WAIT_CHANNEL(p) ((kword_t)((p)->sched & PROC_SCHED_RH_MASK))
#define PROC_RUNQ_NEXT(p) ((unsigned int)((p)->sched & PROC_SCHED_RH_MASK))
#define PROC_ZOMB_SESSION(p) \
        ((unsigned int)(((p)->sched >> PROC_ZOMB_SESSION_SHIFT) & \
        PROC_ZOMB_SESSION_MASK))
#define PROC_ZOMB_DOMAIN(p) \
        ((unsigned int)(((p)->sched >> PROC_ZOMB_DOMAIN_SHIFT) & \
        PROC_ZOMB_DOMAIN_MASK))

#define PROC_SET_STATE(p, s) \
        ((p)->sched = ((p)->sched & ~PROC_STATE_BITS) | \
        ((kword_t)((s) & PROC_STATE_MASK) << PROC_STATE_SHIFT))
#define PROC_SET_TRANSITION(p) \
        ((p)->meta |= ((kword_t)PROC_F_TRANSITION << PROC_FLAGS_SHIFT))
#define PROC_CLEAR_TRANSITION(p) \
        ((p)->meta &= ~((kword_t)PROC_F_TRANSITION << PROC_FLAGS_SHIFT))

#endif
