/**
 * @file syscall_dispatch_pdp6.s
 * @brief Resident PDP-6 native monitor-UUO syscall dispatcher.
 *
 * Monitor UUOs 040..077 are the userspace syscall ABI. PDP-6 hardware leaves
 * the trapped instruction at low-core 000040; mach_user_pdp6.s materializes
 * its computed effective address in AC1, while AC2..AC4 carry remaining
 * arguments. AC1 is also the syscall result.
 *
 * User pointers are translated only while the current VM mapping is held.
 * Blocking operations must either retain that hold intentionally or keep only
 * logical pointers and remap after wakeup. UUO 077 uses a compact packed
 * extension table; unassigned extension opcodes fall through to PROCCTL.
 */

        .text
        .globl  kret_zero
        .globl  kret_neg1
        .globl  vm_user_words
        .globl  vm_user_mapping_hold
        .globl  vm_user_mapping_release

        .globl  exec_native_syscall
        .globl  proc_nice_current
        .globl  proc_session_teardown
        .globl  proc_exit_current
        .globl  proc_fatal_close_current
        .globl  proc_run_block
        .globl  proc_wait_status
        .globl  proc_control
        .globl  proc_rt_control
        .globl  proc_sleep_user
        .globl  proc_tty_output_route_get
        .globl  proc_tty_output_route_set
        .globl  proc_current_slot
        .globl  vm_space_brk_current
        .globl  pipe_create
        .globl  file_mkfifo
        .globl  file_table
        .globl  file_find
        .globl  file_node_from_fd
        .globl  exec_replace_current
        .globl  file_close_mask
        .globl  proc_exec_enter
        .globl  wall_time36
        .globl  wall_clock_set
        .globl  vfs_utime
        .globl  vfs_chown
        .globl  file_rmdir
        .globl  file_check_root
        .globl  backstore_enabled
/** @brief Tail-dispatch a monitor UUO 040..077 decoded by mach_syscall. */
exec_native_syscall:
        ; AC5 arrives as opcode-040.  Hardware monitor UUOs reaching
        ; mach_syscall are exactly 040..077.  AC0 cannot be an index register
        ; on the PDP-6: index field zero means no indexing, so AC6 carries the
        ; packed-table word selector below.
        ; Two 18-bit handler addresses share each permanent dispatch word.
        move    6,5
        andi    5,1
        lsh     6,-1
        xct     exec_native_half_select(5)
        jrst    (5)
exec_native_half_select:
        hlrz    5,exec_native_table(6)
        hrrz    5,exec_native_table(6)
exec_native_table:
        .word   %L66,,%L67
        .word   %L72,,kret_neg1
        .word   kret_neg1,,%L75
        .word   %L80,,%L90
        .word   %L97,,%L102
        .word   %L107,,%L112
        .word   %L119,,%L83
        .word   %L86,,%L124
        .word   %L129,,%L134
        .word   %L135,,%L136
        .word   native_sys_chmod,,kret_neg1
        .word   native_sys_dtfs_mount,,native_sys_unmount
        .word   native_sys_flock,,native_sys_dup
        .word   native_sys_symlink,,native_sys_nice
        .word   native_sys_run,,native_sys_wait
        .word   native_sys_getpid,,native_sys_extctl

native_sys_getpid:
        move    1,proc_current_slot
        popj    17,

/**
 * @brief Translate one user pointer while holding the current VM immovable.
 * @return AC1 mapped pointer, or zero after releasing the hold on failure.
 */
        .globl native_sys_map_one
native_sys_map_one:
        pushj   17,vm_user_mapping_hold
        pushj   17,vm_user_words
        jumpn   1,native_sys_map_one_ok
        jrst    vm_user_mapping_release
native_sys_map_one_ok:
        popj    17,

; Common return for syscalls that retained a physical user mapping across a
; potentially blocking kernel call.  The release helper preserves AC1.
native_sys_mapped_return:
        jrst    vm_user_mapping_release

%L66:
        push    17,1
        pushj   17,file_close_all
        jumpe   1,native_sys_exit_close_ok
        ; Failed SYNC leaves its FD live. EXIT must not discard the
        ; process u-area while that descriptor still owns resources.
        pop     17,2                   ; discard saved exit status
        jrst    kret_neg1
native_sys_exit_close_ok:
        ; Session HUP can sleep while closing another member's FILEs.
        ; Perform it on the owner's private stack, BEFORE slot-zero EXIT.
        ; A failure leaves the current VM/stack intact and reports -1.
        ; Finalization rechecks the session after this preflight.
        move    1,proc_current_slot
        move    2,file_table
        move    2,-2(2)               ; PROC_FDCTL_OFFSET - FILE_TABLE_OFFSET
        pushj   17,proc_session_teardown
        jumpn   1,native_sys_exit_hup_fail
        pop     17,1
        ; EXIT never returns through the dying process's u-area stack.
        jrst    proc_exit_current
native_sys_exit_hup_fail:
        pop     17,2                   ; discard saved exit status
        jrst    kret_neg1
%L67:
        ; AC1 path, AC2 flags.
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        ; Normalize flags in AC2 directly; preserve option bits in AC3.
        hrrz    2,2
        move    3,2
        andi    2,3
        caile   2,2
        movei   2,2
        addi    2,1
        andi    3,034
        ior     2,3
        pushj   17,file_open
        jrst    native_sys_mapped_return
%L72:
        hrrz    1,1
        jrst    file_close
%L75:
        movei   6,file_chdir
        jrst    native_sys_map_call
%L80:
        hrrz    2,2
        movei   6,file_getcwd
        jrst    native_sys_map_call
%L83:
        ; AC1 fd, AC2 buffer, AC3 word count.
        move    6,1
        move    7,3
        pushj   17,file_find
        jumpe   1,native_sys_read_words_mapped
        ; file_find and file_node_from_fd touch only AC1. Preserve
        ; the original buffer, fd and count directly in AC2/6/7.
        pushj   17,file_node_from_fd
        camn    1,[020002000000]        ; CTY0 controlling-TTY proxy
        jrst    native_sys_tty_read_words
        hlrz    5,1
        caie    5,070001               ; PIPE_PROVIDER, PIPE_KIND_STREAM
        jrst    native_sys_read_words_mapped
        jrst    native_sys_pipe_read_words
native_sys_read_words_mapped:
        hrrz    7,7                    ; READ ignores the count LH
        movei   5,file_read_words
        jrst    native_sys_word_map
%L86:
        ; AC1 fd, AC2 buffer, AC3 word count.
        move    6,1
        move    7,3
        ; LH=0 ordinary, 1 pipe-only, 2 D6FS record append.
        hlrz    5,7
        caile   5,2
        jrst    kret_neg1
        jumpe   7,native_sys_write_words_zero
        trnn    7,0777777
        jrst    kret_neg1
        pushj   17,file_find
        jumpe   1,native_sys_write_words_mapped
        pushj   17,file_node_from_fd
        hlrz    5,1
        caie    5,070001               ; PIPE_PROVIDER, PIPE_KIND_STREAM
        jrst    native_sys_write_words_mapped
        tlne    7,2
        jrst    kret_neg1              ; record append is not a pipe write
        jrst    native_sys_pipe_write_words
native_sys_write_words_mapped:
        tlne    7,1
        jrst    kret_neg1              ; modifier is pipe-only
        tlne    7,2
        jrst    native_sys_record_map
        movei   5,file_write_words
native_sys_word_map:
        move    1,2
        pushj   17,native_sys_map_one
        jrst    native_sys_word_invoke
; Record append validates the complete bounded span, preserving its LH.
native_sys_record_map:
        hrrz    5,7
        caile   5,037
        jrst    kret_neg1
        move    1,2
        pushj   17,native_sys_map_span
        movei   5,file_write_words
native_sys_word_invoke:
        jumpe   1,kret_neg1
        move    2,1
        hrrz    1,6
        move    3,7
        pushj   17,(5)
        jrst    native_sys_mapped_return
native_sys_write_words_zero:
        ; Zero-word device commands do not dereference a user buffer.  DPY0
        ; uses this to stop/release a persistent display list without forcing
        ; callers to provide a meaningless mapped address.
        hrrz    1,6
        setz    2,
        setz    3,
        jrst    file_write_words

; Word pipes and canonical TTY reads may block.  Do not keep a translated
; physical user buffer pinned across that sleep: doing so makes the process
; ineligible for swap and, for a background TTY read, prevents a clean TSTP
; reschedule.  Stage on the resident per-process kernel stack and remap the
; logical user pointer only while copying to/from that staging buffer.
;
; A canonical TTY line is bounded to 120 SIXBIT characters, hence at most
; 21 words including the S6REC header.
native_sys_tty_read_words:
        movei   5,025                  ; 21 staging words
        jrst    native_sys_read_frame
native_sys_pipe_read_words:
        movei   5,010                  ; eight staging words
native_sys_read_frame:
        move    4,17                   ; original full pushdown pointer
        push    17,2                   ; logical user buffer
        push    17,6                   ; fd
        push    17,7                   ; requested words
        movei   1,-2(17)               ; metadata frame base
        move    0,5
        hrl     0,5
        add     17,0                   ; exactly the selected capacity
        push    17,4                   ; original stack pointer
        push    17,1                   ; caller frame base
        push    17,5                   ; capacity / result count
; Only short mapping/copy sections hold the physical mapping. The
; original stack pointer and logical buffer survive any provider wait.
native_sys_blocking_read_words:
        move    4,-1(17)
        move    1,(4)                   ; validate logical destination first
        pushj   17,native_sys_map_one
        jumpe   1,native_sys_blocking_read_bad
        pushj   17,vm_user_mapping_release

        move    4,-1(17)
        move    1,1(4)                  ; fd
        movei   2,3(4)                  ; kernel staging area
        move    3,2(4)                  ; requested words
        camle   3,(17)
        move    3,(17)
        pushj   17,file_read_words
        jumple  1,native_sys_blocking_read_done
        movem   1,(17)                  ; transferred words

        move    4,-1(17)
        move    1,(4)                   ; remap logical destination
        pushj   17,native_sys_map_one
        jumpe   1,native_sys_blocking_read_bad
        move    2,1                     ; mapped user destination
        move    4,-1(17)                ; caller frame base
        movei   1,3(4)                  ; kernel staging source
        move    3,(17)                  ; transferred words
        pushj   17,fs_copy_words
        move    1,(17)
        pushj   17,vm_user_mapping_release
native_sys_blocking_read_done:
        move    17,-2(17)              ; discard variable staging frame
        popj    17,
native_sys_blocking_read_bad:
        seto    1,
        jrst    native_sys_blocking_read_done

native_sys_pipe_write_words:
        push    17,2                    ; logical user buffer
        push    17,6                    ; fd
        push    17,7                    ; requested words
        add     17,kconst_10_10           ; eight staging words

        move    1,-012(17)
        pushj   17,native_sys_map_one
        jumpe   1,native_sys_pipe_write_bad
        hrrz    5,-010(17)
        caile   5,010
        movei   5,010
        movei   2,-7(17)                ; kernel staging destination
        move    3,5
        pushj   17,fs_copy_words         ; zero count is accepted
        pushj   17,vm_user_mapping_release

        move    1,-011(17)
        movei   2,-7(17)
        move    3,5
        hll     3,-010(17)              ; retain opt-in LH flag, not size
        pushj   17,file_write_words
native_sys_pipe_write_done:
        sub     17,kconst_13_13
        popj    17,
native_sys_pipe_write_bad:
        seto    1,
        jrst    native_sys_pipe_write_done
/** @brief Translate two user pointers under one VM mapping hold. */
native_sys_two_paths:
        pushj   17,vm_user_mapping_hold
        pushj   17,vm_user_words
        move    5,1
        move    1,2
        pushj   17,vm_user_words
        jumpe   5,native_sys_two_paths_bad
        jumpe   1,native_sys_two_paths_bad
        move    2,1
        move    1,5
        popj    17,
native_sys_two_paths_bad:
        pushj   17,vm_user_mapping_release
        jrst    kret_neg1

; AC6 selects a fixed kernel leaf. The VM helpers preserve it. Mapping
; failure returns without a provider call; success releases the hold
; exactly once even when the provider returns an error.
native_sys_map_call:
        pushj   17,native_sys_map_one
        jumpe   1,kret_neg1
        jrst    native_sys_invoke_mapped
native_sys_map_pair_call:
        pushj   17,native_sys_two_paths
        jumpl   1,kret_neg1
        jrst    native_sys_invoke_mapped
native_sys_map_second_call:
        move    5,1
        move    1,2
        pushj   17,native_sys_map_one
        jumpe   1,kret_neg1
        move    2,1
        hrrz    1,5
native_sys_invoke_mapped:
        pushj   17,(6)
        jrst    native_sys_mapped_return

%L90:
        movei   6,file_stat_path
        jrst    native_sys_map_pair_call
%L97:
        movei   6,file_readdir
        jrst    native_sys_map_second_call
%L102:
        hrrz    2,2
        movei   6,file_mkdir
        jrst    native_sys_map_call
%L107:
        movei   6,file_unlink
        jrst    native_sys_map_call
%L112:
        movei   6,file_rename
        jrst    native_sys_map_pair_call
%L119:
        movei   6,file_truncate
        jrst    native_sys_map_call
%L124:
        movei   6,sys_procinfo
        jrst    native_sys_map_second_call
%L129:
        movei   6,sys_meminfo
        jrst    native_sys_map_call
%L134:
        hrrz    1,1
        pushj   17,file_readchar
        came    1,[-3]
        jrst    %L65
        jrst    native_sys_getchar_policy
%L135:
        ; AC1 fd, AC2 character.  Save only the character for CTY fallback.
        hrrz    1,1
        push    17,2
        andi    2,0777
        pushj   17,file_writechar
        came    1,[-3]
        jrst    native_sys_writechar_done
        move    1,(17)
        andi    1,0777
        pushj   17,native_sys_putchar
native_sys_writechar_done:
        sub     17,kconst_1_1
        jrst    %L65

; Translate and resolve one user pathname.  Return its vnode in AC1, or zero.
; The one-word scratch lives on the current process's private kernel stack.
        .globl  native_sys_lookup_user_path
native_sys_lookup_user_path:
        pushj   17,native_sys_map_one
        jumpe   1,kret_zero
        push    17,0
        movei   2,(17)
        pushj   17,file_lookup_path
        skipe   1
        tdza    1,1
        move    1,(17)
        pop     17,0
        jrst    vm_user_mapping_release

native_sys_chmod:
        push    17,2                    ; mode
        pushj   17,native_sys_owned_path
        pop     17,2
        jumpe   1,kret_neg1
        hrrz    2,2
        jrst    vfs_chmod

; Resolve the user path and check ownership without retaining a user
; mapping across the provider stat. Return the exact vnode or zero.
native_sys_owned_path:
        pushj   17,native_sys_lookup_user_path
        jumpe   1,kret_zero
        push    17,1
        pushj   17,file_check_owner
        jumpn   1,native_sys_owned_bad
        pop     17,1
        popj    17,
native_sys_owned_bad:
        pop     17,0
        jrst    kret_zero

native_sys_dtfs_mount:
        .globl  sys_dtfs_mount_jump
; MINIT-patched DTFS mount gateway; default rejects an unavailable service.
sys_dtfs_mount_jump:
        jrst    kret_neg1

native_sys_unmount:
        push    17,1
        pushj   17,file_check_root
        jumpn   1,native_sys_unmount_denied
        pop     17,1
        pushj   17,native_sys_lookup_user_path
        jumpe   1,%L137
        jrst    vfs_unmount
native_sys_unmount_denied:
        pop     17,0
        jrst    kret_neg1

native_sys_flock:
        hrrz    1,1
        hrrz    2,2
        jrst    file_lock

native_sys_dup:
        hrrz    1,1
        jrst    file_dup

native_sys_symlink:
        movei   6,file_symlink
        jrst    native_sys_map_pair_call

native_sys_nice:
        ; UUO effective addresses are 18-bit.  NICE is the one current arg0
        ; with signed semantics, so restore the 36-bit C value explicitly.
        hrrz    1,1
        trnn    1,0400000
        jrst    proc_nice_current
        tlo     1,0777777
        jrst    proc_nice_current

native_sys_run:
        ; AC1 points at an inline, versioned RUN block.  Keep the parent extent
        ; fixed while proc_run_block may sleep during executable loading.
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        move    2,4
        add     2,3
        sub     2,1
        pushj   17,proc_run_block
        jrst    native_sys_mapped_return

native_sys_wait:
        ; AC1 selector, AC2 optional logical status pointer, AC3 flags.
        ; WAIT may sleep while the parent itself is swapped or compacted, so
        ; never retain a translated physical status address across the wait.
        move    5,1
        move    6,3
        push    17,2                    ; logical user status pointer
        push    17,0                    ; stable kernel status scratch
        move    1,-1(17)
        jumpe   1,native_sys_wait_call
        pushj   17,vm_user_words        ; validate before sleeping
        jumpe   1,native_sys_wait_bad
native_sys_wait_call:
        hrrz    1,5
        movei   2,(17)
        hrrz    3,6
        pushj   17,proc_wait_status
        move    5,1                     ; preserve returned child PID
        jumpg   5,native_sys_wait_copy
        jrst    native_sys_wait_done
native_sys_wait_copy:
        move    1,-1(17)
        jumpe   1,native_sys_wait_done
        pushj   17,vm_user_words        ; remap after parent resumes
        jumpe   1,native_sys_wait_bad_result
        move    2,(17)
        movem   2,(1)
native_sys_wait_done:
        move    1,5
        sub     17,kconst_2_2
        popj    17,
native_sys_wait_bad_result:
        seto    5,
        jrst    native_sys_wait_done
native_sys_wait_bad:
        sub     17,kconst_2_2
        jrst    %L137

/** @brief Dispatch UUO-077 extension opcodes while preserving AC1 for PROCCTL. */
native_sys_extctl:
        hrrz    5,1
        subi    5,020
        jumpl   5,native_sys_procctl
        caile   5,036                  ; includes ext 056
        jrst    native_sys_procctl
        move    6,5
        andi    5,1
        lsh     6,-1
        xct     native_sys_ext_half_select(5)
        jrst    (5)
native_sys_ext_half_select:
        hlrz    5,native_sys_ext_table(6)
        hrrz    5,native_sys_ext_table(6)
native_sys_ext_table:
        .word   pipe_create,,native_sys_mkfifo
        .globl  native_sys_clock_table_word
; EXT dispatch pair for EXEC and TIME36; MINIT patches the calendar target in RH.
native_sys_clock_table_word:
        .word   native_sys_exec,,wall_time36
        .word   native_sys_dup2,,native_sys_procctl
        .word   native_sys_procctl,,native_sys_procctl
        .word   native_sys_procctl,,native_sys_procctl
        .word   native_sys_seek,,native_sys_chown
        .word   native_sys_rmdir,,native_sys_utime
        .word   native_sys_sleep,,native_sys_settime
        .word   native_sys_dtc_read_block,,native_sys_procctl
        .word   native_sys_d6fs_mount,,native_sys_rtctl
        .word   native_sys_logctl,,native_sys_dtc_write_block
        .word   native_sys_memfs_mount,,native_sys_storagectl
        .word   native_sys_ttyctl,,native_sys_fsinfo
        .word   native_sys_brk,,native_sys_d6fs_read_block
        .word   native_sys_dtfs_recover,,native_sys_readlink
        .word   native_sys_readlink,,native_sys_procctl

 ; READLINK: AC2=counted path, AC3=destination, AC4=capacity.
; Keep one mapping hold across both span checks and the provider call.
native_sys_readlink:
        cail    4,2
        caile   4,022
        jrst    kret_neg1
        hrrz    5,1
        push    17,5                    ; extension selects lookup mode
        push    17,3
        push    17,4
        move    1,2
        pushj   17,native_sys_map_one
        jumpe   1,native_sys_readlink_bad
        move    6,1
        move    5,(1)
        jumple  5,native_sys_readlink_release_bad
        caile   5,0146
        jrst    native_sys_readlink_release_bad
        addi    5,5
        move    0,5
        idivi   0,6
        move    5,0
        aoj     5,
        add     5,6
        add     3,4
        camle   5,3
        jrst    native_sys_readlink_release_bad
        move    1,-1(17)
        pushj   17,vm_user_words
        jumpe   1,native_sys_readlink_release_bad
        move    5,(17)
        add     5,1
        add     3,4
        camle   5,3
        jrst    native_sys_readlink_release_bad
        move    2,1
        move    1,6
        move    3,(17)
        sub     17,kconst_2_2
        pop     17,5
        caie    5,056
        jrst    native_sys_readlink_call
        pushj   17,file_realpath
        jrst    native_sys_mapped_return
native_sys_readlink_call:
        pushj   17,file_readlink
        jrst    native_sys_mapped_return
native_sys_readlink_release_bad:
        pushj   17,vm_user_mapping_release
native_sys_readlink_bad:
        sub     17,[3,,3]
        jrst    kret_neg1

; Explicit destructive administration of a quarantined noncritical DTFS/D6FS.
; This is deliberately *not* the retired DTFS_FORMAT UUO: there is no
; implicit reformat or "media looks valid" recovery.  The caller supplies
; either a live FD to abandon or a zero-based MM mount slot to discard.
; Under v1575 operator trust, retirement requires no physical new reel:
; the operator quarantines damaged media; the next MOUNT validates it.
; D6FS discard does not publish CLEAN or attempt repair.
; Only uid 0 may initiate the operation. Each target helper independently
; checks the published VFS slot and its sticky WRITE_UNCERTAIN flag.
native_sys_dtfs_recover:
        pushj   17,file_check_root
        jumpn   1,kret_neg1
        hrrz    1,3
        caie    2,1                     ; ABANDON_FD
        jrst    native_sys_dtfs_recover_discard
        jrst    file_dtfs_abandon_fd
native_sys_dtfs_recover_discard:
        caie    2,2                     ; REPLACE_SLOT
        jrst    kret_neg1
        jrst    vfs_dtfs_discard_slot

        .globl  sys_d6fs_rawread_jump
native_sys_d6fs_read_block:
; Optional D6FS raw-block read gateway; default refuses until bound.
sys_d6fs_rawread_jump:
        jrst    kret_neg1

; AC2 is zero to query, otherwise the requested logical break.  The VM helper
; owns APR-granularity resize and returns the current/new break or -1.
native_sys_settime:
        ; file_check_root preserves AC2 (the requested TIME36).
        ; Avoid the redundant stack save/restore on this syscall path.
        pushj   17,file_check_root
        jumpn   1,kret_neg1
        move    1,2
        .globl  native_sys_settime_call
; Patchable calendar setter after the root check; AC1 carries the requested TIME36.
native_sys_settime_call:
        jrst    wall_clock_set

native_sys_brk:
        move    1,2
        pushj   17,vm_space_brk_current
        .equ    PROC_OOM_BRK_ENABLED,1
.if PROC_OOM_BRK_ENABLED
        camn    1,[-1]
        jrst    native_sys_brk_check_cause
        popj    17,
native_sys_brk_check_cause:
        camn    2,[-1]
        jrst    native_sys_brk_oom
        popj    17,
native_sys_brk_oom:
        movei   1,1
        jrst    proc_fatal_close_current
.endif
        popj    17,

; Root may rebind any logical terminal's output sink.  GETOUT is readable by
; all callers; SETOUT is privileged because the route is terminal-global and
; persists across login/session teardown.
native_sys_ttyctl:
        jumpe   2,native_sys_ttyctl_get
        caie    2,1
        jrst    kret_neg1
        pushj   17,file_check_root
        jumpn   1,kret_neg1
        move    1,3                    ; logical tty
        move    2,4                    ; requested sink
        jrst    proc_tty_output_route_set
native_sys_ttyctl_get:
        move    1,3
        jrst    proc_tty_output_route_get

; FSINFO AC2=zero-based mount slot, AC3=user struct sys_fsinfo pointer.
; AC2=-1 is a read-only mount-capacity query: return positive boot-published
; slot count without touching AC3 or mapping user memory (0 is invalid).
; Ordinary slots return 1 occupied, 0 empty, -1 error.  Provider
; accounting runs before translating the user pointer because DTFS/D6FS may
; sleep for media I/O and should not pin the caller's user mapping while doing
; so.  The existing vnode path walker then formats the active mount target.
native_sys_fsinfo:
        ; Dynamic KINIT mount arrays can exceed the historical four slots.
        ; A distinct count query avoids treating the first out-of-range slot
        ; as a provider failure, and preserves ordinary FSINFO error results.
        camn    2,[-1]
        jrst    native_sys_fsinfo_capacity
        ; Seven-word fixed frame:
        ;   user pointer, target vnode, mount id, provider, flags, total, used.
        ; Keeping the five public scalar fields contiguous permits one BLT
        ; copyout and gives every exit the same unwind depth.
        add     17,kconst_7_7
        movem   3,-6(17)                ; logical user result pointer
        hrrz    4,2                     ; zero-based mount slot
        caml    4,vfs_mount_limit
        jrst    native_sys_fsinfo_bad
        move    5,vfs_mount_root_base
        add     5,4
        move    5,(5)
        jumpe   5,native_sys_fsinfo_empty
        move    6,vfs_mount_target_base
        add     6,4
        move    6,(6)
        jumpn   6,native_sys_fsinfo_have_path
        move    6,vfs_namespace_root    ; root mount is '/'
native_sys_fsinfo_have_path:
        movem   6,-5(17)                ; target vnode
        move    6,4
        addi    6,1
        movem   6,-4(17)                ; public mount id
        ldb     7,[POINT 6,5,5]         ; provider
        movem   7,-3(17)
        movei   0,1
        lsh     0,0(4)
        tdnn    0,vfs_mount_policy
        setz    0,
        movem   0,-2(17)                ; VFS_MOUNT_RDONLY

        move    1,5                     ; root vnode
        movei   6,025                   ; FS_MRES_OP_SPACE
        pushj   17,fs_provider_reg_call
        jumpl   1,native_sys_fsinfo_bad
        movem   1,-1(17)                ; total words
        movem   2,(17)                  ; used words

        move    1,-6(17)
        pushj   17,native_sys_map_one
        jumpe   1,native_sys_fsinfo_bad
        move    6,-6(17)
        addi    6,027                   ; 23-word sys_fsinfo record
        camle   6,3                     ; logical end from vm_user_words
        jrst    native_sys_fsinfo_bad_map
        move    4,1                     ; mapped result base (AC0 cannot index)
        movei   5,-4(17)                ; five contiguous scalar fields
        move    6,4
        hrl     6,5
        blt     6,4(4)
        move    1,-5(17)                ; target vnode
        movei   2,5(4)
        movei   3,022                   ; SYS_FSINFO_PATH_WORDS
        pushj   17,file_getpath
        jumpn   1,native_sys_fsinfo_bad_map
        pushj   17,vm_user_mapping_release
        movei   1,1
        jrst    native_sys_fsinfo_done
native_sys_fsinfo_bad_map:
        pushj   17,vm_user_mapping_release
native_sys_fsinfo_bad:
        seto    1,
        jrst    native_sys_fsinfo_done
native_sys_fsinfo_empty:
        setz    1,
native_sys_fsinfo_done:
        sub     17,kconst_7_7
        popj    17,

native_sys_fsinfo_capacity:
        move    1,vfs_mount_limit
        jumpe   1,kret_neg1
        popj    17,

; PID-1/root storage activation policy.  Discovery and module installation
; remain boot work; this call only enables or disables an available service.
native_sys_storagectl:
        pushj   17,file_check_root
        jumpn   1,kret_neg1
        move    6,2                    ; activation mask
        jumpl   6,kret_neg1
        caile   6,3
        jrst    kret_neg1

        ; LOGSTORE is optional.  An uninstalled service is already disabled,
        ; so a request with the LOGSTORE bit clear must succeed rather than
        ; making an unrelated SWAP-only STORAGECTL fail through the default
        ; kret_neg1 patch slot.  Enabling LOGSTORE still requires the MRES.
        move    1,6
        andi    1,2
        movei   5,6                    ; LOGSTORE MRES ENABLE
; Optional LOGSTORE activation call with AC1 enable bit and AC5 operation selector.
sys_logstore_call_0:
        pushj   17,kret_neg1
        ; Publish the SWAP bit independently of optional LOGSTORE success.
        move    2,6
        andi    2,1
        movem   2,backstore_enabled
        trne    6,2
        jumpn   1,kret_neg1
        jrst    kret_zero

native_sys_mkfifo:
        move    1,2
        hrrz    2,3
        movei   6,file_mkfifo
        jrst    native_sys_map_call


; Privileged LOGCTL: retain common authorization and status compatibility
; when either optional provider is absent. Transfer device-specific operations
; to its installed MRES before translating any user buffer.
native_sys_logctl:
        pushj   17,file_check_root
        jumpn   1,kret_neg1
        jumpl   2,kret_neg1
        caile   2,010
        jrst    kret_neg1
        jumpe   2,native_sys_logctl_status
        cain    2,3
        jrst    native_sys_logctl_mtc_status
        caige   2,4
        jrst    sys_logstore_ops
        caile   2,6
        jrst    sys_logstore_ops
        .globl  sys_mtc_ops
; Privileged LOGCTL MTC operation gateway; refuse when tape MRES is absent.
sys_mtc_ops:
        jrst    kret_neg1
        .globl  sys_logstore_ops
; Privileged LOGCTL operation gateway for the installed LOGSTORE service.
sys_logstore_ops:
        jrst    kret_neg1

; The historical STATUS ABI returns zero and stores the service result,
; including -1 when the hardware or LOGSTORE is unavailable.
native_sys_logctl_status:
        move    1,4
        movei   5,3
        pushj   17,native_sys_map_span
        jumpe   1,kret_neg1
        move    6,1
        movei   5,1
        .globl  sys_logstore_call_1
; Query LOGSTORE status via the optional MRES; caller stores the three returned words.
sys_logstore_call_1:
        pushj   17,kret_neg1
        movem   1,(6)
        movem   2,1(6)
        movem   3,2(6)
        setz    1,
        jrst    vm_user_mapping_release

native_sys_logctl_mtc_status:
        move    6,3                    ; unit survives mapping
        move    1,4
        pushj   17,native_sys_map_one
        jumpe   1,kret_neg1
        exch    1,6                    ; AC1=unit, AC6=mapped destination
        movei   4,1
        .globl  sys_mtc_call_1
; Query MTC unit status via the optional tape service; caller stores the returned status.
sys_mtc_call_1:
        pushj   17,kret_neg1
        movem   1,(6)
        setz    1,
        jrst    vm_user_mapping_release

        .globl  sys_logstore_call_0

; Map one positive, fixed-size span. AC1=user base, AC5=word count.
; AC6/7 and AC2 survive; success retains the mapping, failure returns
; zero after releasing it. No non-local stack unwind on bad pointers.
        .globl  native_sys_map_span
native_sys_map_span:
        pushj   17,native_sys_map_one
        jumpe   1,kret_zero
        move    0,1
        add     0,5
        add     3,4
        camg    0,3
        popj    17,
        setz    1,
        jrst    vm_user_mapping_release

; EXEC AC2 points at an inline, versioned launch block.  Five stable
; kernel-stack words receive entry, stack, argc, argv, and envp.  Success has
; committed a new VM and must never return through the old image.
native_sys_exec:
        move    1,2
        pushj   17,native_sys_map_one
        jumpe   1,kret_neg1
        move    2,4
        add     2,3
        sub     2,1                    ; mapped parent words available
        ; Save the close-on-success mask before the old image can disappear.
        ; Do not read beyond the mapped span. exec_replace_current validates
        ; version, counts, mask and complete stream before any commit.
        setz    5,
        caige   2,3
        jrst    native_sys_exec_mask
        hlrz    5,1(1)
native_sys_exec_mask:
        push    17,5
        ; Successful EXEC no longer needs the old saved user AC0..AC4.
        ; Use those five stable u-area words as the replacement startup
        ; result buffer instead of consuming five words on the already-tight
        ; process-private kernel stack.  Failure leaves the buffer untouched.
        move    3,file_table
        subi    3,026                  ; stable u-area base / saved AC0
        pushj   17,exec_replace_current
        pop     17,2                   ; mask survives either replacement path
        jumpe   1,native_sys_exec_commit
        came    1,[-2]                 ; EXEC_REPLACE_FATAL after low-core commit
        jrst    native_sys_exec_bad
        ; The old VM is gone, so keep the private kernel continuation
        ; until every FILE close succeeds. A rejected provider release
        ; must yield rather than strand the machine on the slot-0 stack.
native_sys_exec_fatal:
        movei   1,1
        jrst    proc_fatal_close_current
native_sys_exec_commit:
        ; Provider close can sleep, replacing the shared u-area AC save
        ; image. Copy the completed startup vector to the private stack
        ; only on this path, after the deep loader frame has unwound.
        jumpe   2,native_sys_exec_enter
        move    6,file_table
        subi    6,026
        push    17,(6)
        push    17,1(6)
        push    17,2(6)
        push    17,3(6)
        push    17,4(6)
        move    1,2
        pushj   17,vm_user_mapping_hold
        pushj   17,file_close_mask
        pushj   17,vm_user_mapping_release
        jumpn   1,native_sys_exec_close_fail
        pop     17,5
        pop     17,4
        pop     17,3
        pop     17,2
        pop     17,1
        jrst    proc_exec_enter
native_sys_exec_close_fail:
        sub     17,[5,,5]
        jrst    native_sys_exec_fatal
native_sys_exec_enter:
        move    6,file_table
        subi    6,026
        move    1,(6)                  ; replacement entry
        move    2,1(6)                 ; replacement user stack
        move    3,2(6)                 ; argc
        move    4,3(6)                 ; argv
        move    5,4(6)                 ; envp
        jrst    proc_exec_enter
native_sys_exec_bad:
        jrst    native_sys_mapped_return


 ; Raw DECtape operations are owned by the detected TAPE MRES.
        .globl  sys_dtc_read_block_jump
native_sys_dtc_read_block:
sys_dtc_read_block_jump:
        jrst    kret_neg1
        .globl  sys_dtc_write_block_jump
native_sys_dtc_write_block:
; Raw DECtape write dispatch patch slot; return -1 until the TAPE service is installed.
sys_dtc_write_block_jump:
        jrst    kret_neg1

; Root-only MEMFS mount requested by userspace policy.  AC2 is the user target
; pathname, AC3 is the total number of words to devote to MEMFS, and AC4 holds
; MEMFS mount-policy flags.  Allocation
; and filesystem-specific validation remain inside the MEMFS MRES.
native_sys_memfs_mount:
        movei   5,native_sys_memfs_mount_call
        jrst    native_sys_root_path_args
native_sys_memfs_mount_call:
        movei   6,023                   ; FS_MRES_OP_MEMFS_MOUNT
        movei   7,4                     ; MEMFS_PROVIDER
        jrst    fs_provider_reg_call

        .globl  sys_d6fs_mount_jump
native_sys_d6fs_mount:
; Optional D6FS mount dispatch; return -1 before provider binding.
sys_d6fs_mount_jump:
        jrst    kret_neg1

        .globl  fs_provider_reg_call
        .globl  fs_copy_words
native_sys_dup2:
        hrrz    1,2                    ; old fd
        hrrz    2,3                    ; replacement fd
        jrst    file_dup2

native_sys_seek:
        hrrz    1,2                    ; fd
        move    2,3                    ; signed character offset
        hrrz    3,4                    ; SYS_SEEK_*
        jrst    file_seek

native_sys_chown:
        movei   5,vfs_chown
; Root-only pathname plus two full-width scalar arguments. AC5 is the
; selected kernel leaf; preserve it across mapping and pathname lookup.
native_sys_root_path_args:
        push    17,5
        push    17,2
        push    17,3
        push    17,4
        pushj   17,file_check_root
        jumpn   1,native_sys_root_path_bad
        move    1,-2(17)
        pushj   17,native_sys_lookup_user_path
        jumpe   1,native_sys_root_path_bad
        move    2,-1(17)
        move    3,(17)
        sub     17,kconst_3_3
        pop     17,5
        jrst    (5)
native_sys_root_path_bad:
        sub     17,[4,,4]
        jrst    kret_neg1

native_sys_rmdir:
        move    1,2
        movei   6,file_rmdir
        jrst    native_sys_map_call

native_sys_utime:
        push    17,3                    ; full-width TIME36
        move    1,2
        pushj   17,native_sys_owned_path
        pop     17,2
        jumpe   1,kret_neg1
        jrst    vfs_utime

native_sys_sleep:
        hrrz    1,2
        jrst    proc_sleep_user

native_sys_rtctl:
        hrrz    1,2
        caie    1,1                    ; only ENABLE acquires RT privilege
        jrst    proc_rt_control
        pushj   17,file_check_root
        jumpn   1,kret_neg1
        hrrz    1,2
        jrst    proc_rt_control

native_sys_procctl:
        hrrz    2,2
        jrst    proc_control

        .globl  native_sys_getchar_policy
; Patchable logical-TTY user input policy entry, refusing before MINIT binding.
native_sys_getchar_policy:
        jrst    kret_neg1

        ; MINIT first supplies the CTY bootstrap target and later retargets
        ; this word to the generic logical-TTY input dispatcher.
        .globl  native_sys_getchar_call
native_sys_getchar_call:
        jrst    kret_neg1

        .globl  native_sys_putchar
; Patchable user output policy entry, refusing before MINIT binding.
native_sys_putchar:
        jrst    kret_neg1

        .globl  native_sys_putchar_call
; Patchable low-level TTY output call, refusing before MINIT binding.
native_sys_putchar_call:
        jrst    kret_neg1
%L136:
        pushj   17,file_check_root
        jumpn   1,kret_neg1
        pushj   17,fs_memfs_shutdown
        jumpn   1,kret_neg1
        pushj   17,vfs_shutdown_root
        jumpn   1,kret_neg1
        halt    .
%L137:
        seto    1,
; Leave the native syscall result in AC1 for mach_syscall.
%L65:
        popj    17,
