/**
 * @file syscall.h
 * @brief DAIMOS userspace monitor-UUO numbers, extension ABI, and wire structs.
 *
 * Monitor UUOs 040..077 form the compact native syscall bank. UUO 077
 * multiplexes process control and less-common extensions. Structures here are
 * userspace/kernel ABI objects and therefore use fixed packed word layouts.
 */
#ifndef DAIMON_SYSCALL_H
#define DAIMON_SYSCALL_H

#include "file.h"

/* PDP-6 monitor-UUO ABI.  Direct UUO 043 is unused in the SIXBIT-only
 * 0.9/1.0 ABI; SYS_EXT_RTCTL=043 below is a UUO-077 extension suboperation.
 * 074..077 are the compact process/self-hosting extension bank. */
#define SYS_EXIT             040U
#define SYS_OPEN             041U
#define SYS_CLOSE            042U
#define SYS_CHDIR            045U
#define SYS_GETCWD           046U
#define SYS_STAT             047U
#define SYS_DIRREAD          050U
#define SYS_MKDIR            051U
#define SYS_UNLINK           052U
#define SYS_RENAME           053U
#define SYS_TRUNCATE         054U
#define SYS_READ_WORDS       055U
#define SYS_WRITE_WORDS      056U
/* Pipe-only WRITE_WORDS count modifier: return -1 on broken reader. */
#define SYS_WRITE_PIPE_NOEVENT 01000000U
/* D6FS-only O_APPEND transaction, 1..31 words, no partial success.
 * Positive count: committed; -1: not published; -2: final FCB uncertain.
 * This is a whole-block ordered-write contract, not torn-media immunity. */
#define SYS_WRITE_RECORD_APPEND 02000000U
#define SYS_WRITE_RECORD_MAX 037U
#define SYS_WRITE_RECORD_UNKNOWN (-2)
#define SYS_PROCINFO         057U
#define SYS_MEMINFO          060U
#define SYS_READCHAR         061U
#define SYS_WRITECHAR        062U
#define SYS_HALT             063U
#define SYS_CHMOD            064U
#define SYS_DTFS_FORMAT      065U
#define SYS_DTFS_MOUNT       066U
#define SYS_UNMOUNT          067U
#define SYS_FLOCK            070U
#define SYS_DUP              071U
#define SYS_SYMLINK          072U
#define SYS_NICE             073U
#define SYS_RUN             074U
#define SYS_WAIT            075U
#define SYS_GETPID          076U
#define SYS_PROCCTL         077U
#define SYS_UUO_EXT_FIRST   SYS_RUN
#define SYS_UUO_EXT_LAST    SYS_PROCCTL

/* UUO 077 is an operation-multiplexed extension/control call. */
#define SYS_EXT_PIPE               020U
#define SYS_EXT_MKFIFO             021U
#define SYS_EXT_EXEC               022U
#define SYS_EXT_GETTIME            023U
#define SYS_EXT_DUP2               024U
/* DUP2(fd, fd | flag) opts a regular file into shared seek position. */
#define SYS_DUP2_SHARE_CURSOR      0400000U
#define SYS_EXT_SEEK               032U
#define SYS_EXT_CHOWN              033U
#define SYS_EXT_RMDIR              034U
#define SYS_EXT_UTIME              035U
#define SYS_EXT_SLEEP              036U
#define SYS_EXT_SETTIME            037U
#define SYS_EXT_DTC_READ_BLOCK     040U
#define SYS_EXT_D6FS_MOUNT         042U
#define SYS_EXT_RTCTL              043U
#define SYS_EXT_LOGCTL             044U
#define SYS_EXT_DTC_WRITE_BLOCK    045U
#define SYS_EXT_MEMFS_MOUNT        046U
#define SYS_EXT_STORAGECTL         047U
#define SYS_EXT_TTYCTL             050U
#define SYS_EXT_FSINFO             051U
#define SYS_EXT_BRK                052U
#define SYS_EXT_D6FS_READ_BLOCK    053U
/* Root-only, explicitly destructive DTFS/D6FS recovery.  Unlike ordinary
 * CLOSE/UNMOUNT, neither operation writes or repairs damaged media.
 * AC2=command, AC3=FD (DROP) or zero-based mount slot (REPLACE).
 * REPLACE is operator-authorized retirement of a poisoned noncritical
 * native DTFS or D6FS mount, after all owners are released. No media
 * access or repair; a later MOUNT independently validates its medium.
 * Other providers and unpoisoned mounts always reject these commands. */
#define SYS_EXT_DTFS_RECOVER_V1531 054U
#define SYS_DTFS_DROP_FD_V1531       1U
#define SYS_DTFS_REPLACE_SLOT_V1531  2U

#define SYS_FSINFO_PATH_WORDS      18U
/* FSINFO AC2=-1 queries the boot-published mount-slot capacity.
 * Return is a positive slot count or -1 if KINIT has not published one.
 * The user result pointer is ignored; other slots retain the legacy ABI. */
#define SYS_FSINFO_CAPACITY_SLOT   (~0U)

struct sys_fsinfo {
        kword_t mount_id;
        kword_t provider;
        kword_t flags;
        kword_t total_words;
        kword_t used_words;
        kword_t path[SYS_FSINFO_PATH_WORDS];
};

#define SYS_STORAGECTL_SWAP        1U
#define SYS_STORAGECTL_LOGSTORE    2U

#define SYS_TTYCTL_GETOUT          0U
#define SYS_TTYCTL_SETOUT          1U
#define SYS_TTY_SINK_CTY           0U
#define SYS_TTY_SINK_DCS_BASE      1U
#define SYS_TTY_SINK_GE_BASE      17U
#define SYS_TTY_SINK_DPY          21U
#define SYS_TTY_SINK_NATIVE       077U

#define SYS_LOGCTL_STATUS             0U
#define SYS_LOGCTL_READ_BLOCK         1U
#define SYS_LOGCTL_WRITE_BLOCK        2U
#define SYS_LOGCTL_MTC_STATUS         3U
#define SYS_LOGCTL_MTC_WRITE          4U
#define SYS_LOGCTL_MTC_FILEMARK       5U
#define SYS_LOGCTL_MTC_REWIND         6U
#define SYS_LOGCTL_WAIT               7U
#define SYS_LOGCTL_APPEND            010U

#define SYS_RTCTL_DISABLE            0U
#define SYS_RTCTL_ENABLE             1U
#define SYS_RTCTL_YIELD              2U

#define SYS_SEEK_SET                0U
#define SYS_SEEK_CUR                1U
#define SYS_SEEK_END                2U

/* Compact process hierarchy/control operations for UUO 077. */
#define SYS_PROCCTL_GETPGRP       0U
#define SYS_PROCCTL_GETSESSION    1U
#define SYS_PROCCTL_GETDOMAIN     2U
#define SYS_PROCCTL_NEWSESSION    3U
#define SYS_PROCCTL_NEWDOMAIN     4U
#define SYS_PROCCTL_GETEVENTS     5U
#define SYS_PROCCTL_EVENT_PID     6U
#define SYS_PROCCTL_EVENT_PGRP    7U
#define SYS_PROCCTL_GETTTY       010U
#define SYS_PROCCTL_TTY_ATTACH   011U
#define SYS_PROCCTL_TTY_DETACH   012U
#define SYS_PROCCTL_TTY_GETFG    013U
#define SYS_PROCCTL_TTY_SETFG    014U
#define SYS_PROCCTL_GETUID       015U
#define SYS_PROCCTL_GETGID       016U
#define SYS_PROCCTL_SETUID       017U
#define SYS_PROCCTL_GETTEARDOWN  041U
/* EVENTMASK: arg 0..7 replaces INT/TERM/HUP catch bits and returns the
 * previous mask; arg 010 queries without modifying it. RUN and committed
 * EXEC start with default dispositions. GETEVENTS consumes only caught
 * or nonfatal events. Pending uncaught fatal events cannot be drained. */
#define SYS_PROCCTL_EVENTMASK    055U
/* Cancel only an explicitly scoped direct child. -2 means retry. */
#define SYS_PROCCTL_SCOPE_CANCEL 056U
#define SYS_SCOPE_CANCEL_BUSY    (-2)
#define SYS_EVENTMASK_QUERY       010U
#define SYS_EVENTMASK_CATCH       007U
#define SYS_PROCCTL_SETGID       025U
#define SYS_PROCCTL_TTY_GETMODE  026U
#define SYS_PROCCTL_TTY_SETMODE  027U
#define SYS_PROCCTL_ISATTY       030U
#define SYS_PROCCTL_UMASK        031U

/* Read-only teardown diagnostic returned by GETTEARDOWN(pid).
 * Returns -1 for invalid/FREE slots, otherwise stage in low two bits:
 * NONE (includes fully committed zombies), FILE (owned fatal close),
 * MM (post-VM u-area release deferred), or RUN_VM (unpublished RUN
 * child awaiting VM destruction, possibly without a u-area).
 * For MM/RUN_VM the upper bits report the shared reaper delay in ticks;
 * for FILE they are
 * zero, as its private-stack delay is not externally accessible.
 * No MM or FILE addresses or other sensitive owner data are exported.
 */
#define SYS_TEARDOWN_NONE            0U
#define SYS_TEARDOWN_FILE            1U
#define SYS_TEARDOWN_MM              2U
#define SYS_TEARDOWN_RUN_VM          3U
#define SYS_TEARDOWN_STAGE_MASK      03U
#define SYS_TEARDOWN_RETRY_SHIFT     2U
#define SYS_TEARDOWN_STAGE(word) \
        ((unsigned int)(word) & SYS_TEARDOWN_STAGE_MASK)
#define SYS_TEARDOWN_RETRY_TICKS(word) \
        (((unsigned int)(word) & 0777777U) >> SYS_TEARDOWN_RETRY_SHIFT)
/* Opt-in K04 visibility for a finalizing EXIT that still owns its VM.
 * This extends, but does not change, GETTEARDOWN(pid) or its existing
 * detail query: both still return NONE during the pre-VM EXIT stage.
 * GETTEARDOWN(pid|01000) returns stage 3 plus bit 18 for this case;
 * uncommitted RUN rollback remains stage 3 without the bit.
 * A detailed request can combine bits 0400 and 01000.  The high bit
 * is not part of the shared retry interval (see RETRY_TICKS above).
 */
#define SYS_TEARDOWN_PREVM_QUERY_FLAG 01000U
#define SYS_TEARDOWN_PREVM_QUERY_ARG(pid) \
        (((unsigned int)(pid) & 0377U) | SYS_TEARDOWN_PREVM_QUERY_FLAG)
#define SYS_TEARDOWN_EXIT_PREVM_FLAG 01000000U
#define SYS_TEARDOWN_IS_EXIT_PREVM(word) \
        (((unsigned int)(word) & SYS_TEARDOWN_EXIT_PREVM_FLAG) != 0U)
/* Request a live resource snapshot, without changing the v886 query.
 * The low 8 bits select the process slot; bit 8 enables detail.
 * FILE: stage 1 | (open descriptor count << 2) | (first fd << 8) |
 *       (first fd provider class << 13).
 * MM:   stage 2 | (physical pins or MM_DETAIL_* sentinel << 2).
 * The MM details describe exact current extent ownership, not the
 * reason for a historical failed mm_free() call.
 */
#define SYS_TEARDOWN_DETAIL_FLAG      0400U
#define SYS_TEARDOWN_DETAIL_ARG(pid)  \
        (((unsigned int)(pid) & 0377U) | SYS_TEARDOWN_DETAIL_FLAG)
#define SYS_TEARDOWN_DETAIL_VALUE(w)  (((unsigned int)(w) >> 2U) & 037U)
#define SYS_TEARDOWN_DETAIL_FD(w)     (((unsigned int)(w) >> 8U) & 037U)
#define SYS_TEARDOWN_DETAIL_PROVIDER(w) (((unsigned int)(w) >> 13U) & 03U)
/* FILE detail bits 15..17: 0 no failed provider call recorded;
 * 1..5 actual provider returns -1..-5; 6 any other nonzero result.
 * This is the first rejection of the most recent fatal-close pass,
 * not a prediction of the next provider outcome.
 */
#define SYS_TEARDOWN_DETAIL_FILE_ERROR(w) (((unsigned int)(w) >> 15U) & 07U)
#define SYS_TEARDOWN_FILE_OTHER_ERROR 6U
#define SYS_TEARDOWN_PROVIDER_VFS    0U
#define SYS_TEARDOWN_PROVIDER_PIPE   1U
#define SYS_TEARDOWN_PROVIDER_DPY    2U
#define SYS_TEARDOWN_DETAIL_NONE_FD  020U
#define SYS_TEARDOWN_MM_NO_EXTENT    0400U
#define SYS_TEARDOWN_MM_WRONG_TYPE   0401U
#define SYS_TEARDOWN_MM_WRONG_OWNER  0402U
#define SYS_TEARDOWN_MM_PINS(w)      ((unsigned int)(w) >> 2U)

#define SYS_TTY_MODE_CANONICAL   01U
#define SYS_TTY_MODE_ECHO        02U
#define SYS_TTY_MODE_SIGNALS     04U
#define SYS_TTY_MODE_COOKED \
        (SYS_TTY_MODE_CANONICAL | SYS_TTY_MODE_ECHO | SYS_TTY_MODE_SIGNALS)
#define SYS_TTY_MODE_RAW         0U

/* Compact controlling-terminal state returned by GETTTY. */
#define SYS_TTY_NO_TTY            0U
#define SYS_TTY_DETACHED          1U
#define SYS_TTY_ATTACHED_BASE     2U
#define SYS_TTY_ID_MAX           20U
#define SYS_TTY_ATTACHED(id) \
        (SYS_TTY_ATTACHED_BASE + (unsigned int)(id))
#define SYS_TTY_IS_ATTACHED(v) \
        ((unsigned int)(v) >= SYS_TTY_ATTACHED_BASE && \
        (unsigned int)(v) <= SYS_TTY_ATTACHED(SYS_TTY_ID_MAX))
#define SYS_TTY_ID(v) \
        ((unsigned int)(v) - SYS_TTY_ATTACHED_BASE)

#define SYS_EVENT_INT             0U
#define SYS_EVENT_TERM            1U
#define SYS_EVENT_HUP             2U
#define SYS_EVENT_TSTP            3U
#define SYS_EVENT_CONT            4U
#define SYS_EVENT_ALRM            5U
#define SYS_EVENT_CHLD            6U
#define SYS_EVENT_PIPE            7U
#define SYS_EVENT_COUNT           8U
#define SYS_EVENT_TARGET_MASK     0377U
#define SYS_EVENT_CODE_MASK       07U
#define SYS_EVENT_CODE_SHIFT         8U
#define SYS_EVENT_ARG(target, event) \
        ((((unsigned int)(event) & SYS_EVENT_CODE_MASK) << \
        SYS_EVENT_CODE_SHIFT) | \
        ((unsigned int)(target) & SYS_EVENT_TARGET_MASK))
#define SYS_EVENT_ARG_MASK \
        (SYS_EVENT_TARGET_MASK | (SYS_EVENT_CODE_MASK << SYS_EVENT_CODE_SHIFT))
#define SYS_EVENT_BIT(event)      (1U << (event))

/* Monotonic sleep uses the APR 60 Hz scheduler clock.  One scheduler-RH bit
 * tags timed waits, leaving a 17-bit modulo deadline (~36 minutes at 60 Hz). */
#define SYS_SLEEP_TICKS_MAX       0377777U

#define SYS_RUN_VERSION_2         2U
#define SYS_RUN_V2_FIXED_WORDS    6U
#define SYS_RUN_V2_MIN_WORDS      8U
#define SYS_RUN_FD_MAX           16U
/* RUN and EXEC share the same bounded startup-vector builder. */
#define SYS_RUN_ARG_MAX          24U
#define SYS_RUN_ENV_MAX          16U
#define SYS_RUN_PATH_MAX_CHARS  102U
#define SYS_RUN_ARG_MAX_CHARS   102U
#define SYS_RUN_PGRP_INHERIT    0U
#define SYS_RUN_PGRP_NEW        1U
#define SYS_RUN_PGRP_JOIN       2U
/* Explicit structured lifetime; inherited by descendants, survives EXEC. */
#define SYS_RUN_SCOPED          4U
#define SYS_RUN_FD_MAP(child_fd, parent_fd) \
        ((((kword_t)(child_fd) & 017UL) << 18U) | \
        ((kword_t)(parent_fd) & 017UL))
#define SYS_RUN_HEADER(version, words) \
        ((((kword_t)(version) & 0777777UL) << 18U) | \
        ((kword_t)(words) & 0777777UL))

#define SYS_EXEC_VERSION_1        1U
#define SYS_EXEC_V1_FIXED_WORDS   3U
#define SYS_EXEC_V1_MIN_WORDS     5U
/* V2 has the same three-word header and record stream. The LH of
 * argc is a close-on-success mask (bits 0..15 select FD 0..15).
 * The remaining two LH bits must be zero. V1 requires the whole LH zero. */
#define SYS_EXEC_VERSION_2        2U
#define SYS_EXEC_V2_FD_MASK       0177777UL
#define SYS_EXEC_V2_ARGC(argc, close_mask) \
        (((kword_t)(close_mask) << 18U) | (kword_t)(argc))

#define SYS_WAIT_NOHANG         0001U
#define SYS_WAIT_PGRP_FLAG      0400U
#define SYS_WAIT_ID_MASK        0377U
#define SYS_WAIT_KIND_SHIFT       18U
#define SYS_WAIT_KIND_MASK         03U
#define SYS_WAIT_EXITED             1U
#define SYS_WAIT_STOPPED            2U
#define SYS_WAIT_CONTINUED          3U
#define SYS_WAIT_EVENT_FLAG     0400000U
#define SYS_WAIT_EVENT_MASK         0177U
#define SYS_WAIT_STATUS(kind, value) \
        ((((kword_t)(kind) & SYS_WAIT_KIND_MASK) << SYS_WAIT_KIND_SHIFT) | \
        ((kword_t)(value) & 0777777UL))
#define SYS_WAIT_STATUS_KIND(status) \
        ((unsigned int)(((status) >> SYS_WAIT_KIND_SHIFT) & SYS_WAIT_KIND_MASK))
#define SYS_WAIT_STATUS_VALUE(status) \
        ((unsigned int)((status) & 0777777UL))

#define SYS_MOUNT_RW         0U
#define SYS_MOUNT_RDONLY     1U

#define SYS_DTFS_CTL_FORMAT  0U
#define SYS_DTFS_CTL_CHECK   1U
#define SYS_DTFS_TYPE_AUTO   0U
#define SYS_DTFS_TYPE_NATIVE 010U
#define SYS_DTFS_TYPE_TENEX  020U
#define SYS_DTFS_TYPE_ITS    030U
#define SYS_DTFS_TYPE_MASK   030U

#define SYS_O_RDONLY         000000U
#define SYS_O_WRONLY         000001U
#define SYS_O_RDWR           000002U
#define SYS_O_APPEND         000004U
#define SYS_O_CREAT          000010U
#define SYS_O_TRUNC          000020U
#define SYS_LOCK_SHARED      VFS_LOCK_SHARED
#define SYS_LOCK_EXCLUSIVE   VFS_LOCK_EXCLUSIVE
#define SYS_LOCK_UNLOCK      VFS_LOCK_UNLOCK
#define SYS_ERR_UNSUPPORTED  VFS_ERR_UNSUPPORTED

#define SYS_PROC_SLOTS       256U

/*
 * RUN V2 is self-contained: path, argc counted SIXBIT argument records,
 * envc counted SIXBIT NAME=VALUE records, then fd mappings follow this
 * fixed header inline.  No user pointers are embedded in the launch block.
 */
struct sys_run_v2 {
        kword_t version_words;
        kword_t flags;
        kword_t pgrp;
        kword_t fdmap_count;
        kword_t argc;
        kword_t envc;
        kword_t path[1];
};

/* Common layout: argc is a pure RH count in V1, mask,,count in V2. */
struct sys_exec_v1 {
        kword_t version_words;
        kword_t argc;
        kword_t envc;
        kword_t path[1];
};

struct sys_procinfo {
        kword_t pid;
        kword_t ppid;
        kword_t state;
        kword_t words;
        kword_t comm;
};

struct sys_meminfo {
        kword_t total_words;
        kword_t resident_words;
        kword_t process_words;
        kword_t memfs_used_words;
        kword_t memfs_capacity_words;
        kword_t process_slots_used;
        kword_t process_slots_total;
        kword_t file_slots_used;
        kword_t file_slots_total;
};

int proc_run_block(const struct sys_run_v2 *args, unsigned int available_words);
int proc_wait_status(unsigned int selector, kword_t *statusp, unsigned int flags);
int proc_control(unsigned int op, unsigned int arg);
int sys_procinfo(unsigned int slot, struct sys_procinfo *info);
int sys_meminfo(struct sys_meminfo *info);

/* Called by mach_user_pdp6.s; consumes the fixed native syscall AC snapshot. */
int exec_native_syscall(void);

#endif
