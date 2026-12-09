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
        .globl  proc_fatal_close_current_v879
        .globl  proc_run_block
        .globl  proc_wait_status
        .globl  proc_control
        .globl  proc_rt_control
        .globl  proc_sleep_user_v130
        .globl  proc_tty_read_enter
        .globl  proc_tty_input
        .globl  proc_tty_line_take
        .globl  proc_tty_output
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
        .globl  file_close_mask_v117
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
        .word   native_sys_chmod,,native_sys_dtfs_format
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
        jumpe   1,native_sys_exit_close_ok_v868
        ; Failed SYNC leaves its FD live. EXIT must not discard the
        ; process u-area while that descriptor still owns resources.
        pop     17,2                   ; discard saved exit status
        jrst    kret_neg1
native_sys_exit_close_ok_v868:
        ; Session HUP can sleep while closing another member's FILEs.
        ; Perform it on the owner's private stack, BEFORE slot-zero EXIT.
        ; A failure leaves the current VM/stack intact and reports -1.
        ; Finalization rechecks the session after this preflight.
        move    1,proc_current_slot
        move    2,file_table
        move    2,-2(2)               ; PROC_FDCTL_OFFSET - FILE_TABLE_OFFSET
        pushj   17,proc_session_teardown
        jumpn   1,native_sys_exit_hup_fail_v991
        pop     17,1
        ; EXIT never returns through the dying process's u-area stack.
        jrst    proc_exit_current
native_sys_exit_hup_fail_v991:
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
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        pushj   17,file_chdir
        jrst    native_sys_mapped_return
%L80:
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        hrrz    2,2
        pushj   17,file_getcwd
        jrst    native_sys_mapped_return
%L83:
        ; AC1 fd, AC2 buffer, AC3 word count.
        move    6,1
        move    7,3
        move    1,6
        pushj   17,file_find
        jumpe   1,native_sys_read_words_mapped
        push    17,6
        push    17,7
        pushj   17,file_node_from_fd
        move    4,1                    ; canonical vnode incl mount bits 3..4
        pop     17,7
        pop     17,6
        camn    4,[020002000000]        ; CTY0 controlling-TTY proxy
        jrst    native_sys_tty_read_words
        hlrz    5,4
        caie    5,070001               ; PIPE_PROVIDER, PIPE_KIND_STREAM
        jrst    native_sys_read_words_mapped
        jrst    native_sys_pipe_read_words
native_sys_read_words_mapped:
        move    1,2
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        move    2,1
        hrrz    1,6
        hrrz    3,7
        pushj   17,file_read_words
        jrst    native_sys_mapped_return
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
        move    1,6
        pushj   17,file_find
        jumpe   1,native_sys_write_words_mapped
        push    17,6
        push    17,7
        pushj   17,file_node_from_fd
        move    4,1
        pop     17,7
        pop     17,6
        hlrz    5,4
        caie    5,070001               ; PIPE_PROVIDER, PIPE_KIND_STREAM
        jrst    native_sys_write_words_mapped
        tlne    7,2
        jrst    kret_neg1              ; record append is not a pipe write
        jrst    native_sys_pipe_write_words
native_sys_write_words_mapped:
        tlne    7,1
        jrst    kret_neg1              ; modifier is pipe-only
        tlne    7,2
        jrst    native_sys_record_map_v172
        move    1,2
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        move    2,1
        hrrz    1,6
        hrrz    3,7
        pushj   17,file_write_words
        jrst    native_sys_mapped_return
; Validate the complete logical source span for a bounded record, not
; merely the first mapped word. Keep the existing mapping hold across I/O.
native_sys_record_map_v172:
        hrrz    5,7
        caile   5,037
        jrst    kret_neg1
        move    1,2
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        move    5,1
        sub     5,4                    ; logical start
        hrrz    0,7
        add     5,0                    ; exclusive end
        camle   5,3
        jrst    native_sys_record_span_bad_v172
        move    2,1
        hrrz    1,6
        move    3,7
        pushj   17,file_write_words
        jrst    native_sys_mapped_return
native_sys_record_span_bad_v172:
        seto    1,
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
        push    17,2                    ; logical user buffer
        push    17,6                    ; fd
        push    17,7                    ; requested words
        add     17,[025,,025]           ; 21 staging words
        movei   1,-027(17)              ; metadata frame base
        movei   2,025                   ; maximum staged words
        pushj   17,native_sys_blocking_read_words
        sub     17,[030,,030]
        popj    17,

native_sys_pipe_read_words:
        push    17,2                    ; logical user buffer
        push    17,6                    ; fd
        push    17,7                    ; requested words
        add     17,kconst_10_10           ; eight staging words
        movei   1,-012(17)              ; metadata frame base
        movei   2,010                   ; maximum staged words
        pushj   17,native_sys_blocking_read_words
        sub     17,kconst_13_13
        popj    17,

; Shared blocking-read core.
; AC1 points at three caller-owned frame words: logical user buffer, fd and
; requested count.  The staging area follows immediately.  AC2 is the staging
; capacity.  Only the short mapping/copy sections pin user memory; the provider
; call itself may sleep or stop the caller safely.
native_sys_blocking_read_words:
        push    17,1                    ; caller frame base
        push    17,2                    ; staging capacity / result count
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
        sub     17,kconst_2_2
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

%L90:
        ; AC1 path, AC2 stat buffer.
        pushj   17,native_sys_two_paths
        jumpl   1,%L137
        pushj   17,file_stat_path
        jrst    native_sys_mapped_return
%L97:
        ; AC1 fd, AC2 directory entry buffer.
        move    5,1
        move    1,2
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        move    2,1
        hrrz    1,5
        pushj   17,file_readdir
        jrst    native_sys_mapped_return
%L102:
        ; AC1 path, AC2 mode.
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        hrrz    2,2
        pushj   17,file_mkdir
        jrst    native_sys_mapped_return
%L107:
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        pushj   17,file_unlink
        jrst    native_sys_mapped_return
%L112:
        ; AC1 old path, AC2 new path.
        pushj   17,native_sys_two_paths
        jumpl   1,%L137
        pushj   17,file_rename
        jrst    native_sys_mapped_return
%L119:
        ; AC1 path, AC2 new size.
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        pushj   17,file_truncate
        jrst    native_sys_mapped_return
%L124:
        ; AC1 slot, AC2 result buffer.
        move    5,1
        move    1,2
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        move    2,1
        hrrz    1,5
        pushj   17,sys_procinfo
        jrst    native_sys_mapped_return
%L129:
        pushj   17,native_sys_map_one
        jumpe   1,%L137
        pushj   17,sys_meminfo
        jrst    native_sys_mapped_return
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
native_sys_lookup_user_path:
        pushj   17,native_sys_map_one
        jumpe   1,kret_zero
        push    17,0
        movei   2,(17)
        pushj   17,file_lookup_path
        jumpn   1,native_sys_lookup_user_path_bad
        move    1,(17)
        pop     17,0
        jrst    vm_user_mapping_release
native_sys_lookup_user_path_bad:
        pop     17,0
        pushj   17,vm_user_mapping_release
        jrst    kret_zero

; Decode a literal /DEV/DTC0 through /DEV/DTC7 device pathname without
; allocating eight MonitorFS vnodes or expanding resident device counters.
; Input AC1 is a user SIXBIT counted pathname.  Return AC1=unit+1, or zero.
; The mapping is held only while inspecting its three immutable words.
native_sys_dtc_unit_path:
        pushj   17,native_sys_map_one
        jumpe   1,kret_zero
        move    4,(1)
        caie    4,011                  ; nine characters
        jrst    native_sys_dtc_unit_bad
        move    4,1(1)
        came    4,[174445661744]      ; SIXBIT /DEV/D
        jrst    native_sys_dtc_unit_bad
        hrrz    4,2(1)
        jumpn   4,native_sys_dtc_unit_bad ; trailing SIXBIT blanks
        hlrz    4,2(1)
        subi    4,0644320              ; SIXBIT TC0 (first three chars)
        caile   4,7
        jrst    native_sys_dtc_unit_bad
        movei   1,1(4)                 ; zero reserved for failure
        jrst    vm_user_mapping_release
native_sys_dtc_unit_bad:
        pushj   17,vm_user_mapping_release
        jrst    kret_zero

native_sys_chmod:
        ; Preserve mode across pointer translation and VFS lookup.
        push    17,2
        pushj   17,native_sys_lookup_user_path
        jumpe   1,native_sys_chmod_bad
        push    17,1                   ; vnode
        pushj   17,file_check_owner
        jumpn   1,native_sys_chmod_owner_bad
        pop     17,1
        pop     17,2
        hrrz    2,2
        jrst    vfs_chmod
native_sys_chmod_owner_bad:
        pop     17,0                   ; vnode
native_sys_chmod_bad:
        pop     17,0                   ; saved mode
        jrst    %L137

native_sys_dtfs_format:
        ; Formatting policy is transient userspace.  Preserve the legacy
        ; syscall number as an explicit unsupported operation.
        jrst    kret_neg1

native_sys_dtfs_mount:
        ; AC1 device path, AC2 mount path, AC3 flags.  file_check_root preserves
        ; AC2..AC4, so only the AC1 path needs saving across the privilege test.
        push    17,1
        pushj   17,file_check_root
        jumpn   1,native_sys_dtfs_mount_denied
        pop     17,1
        push    17,2                    ; preserve mount path
        push    17,3                    ; preserve flags
        pushj   17,native_sys_dtc_unit_path
        jumpe   1,native_sys_dtfs_mount_bad2
        push    17,1                    ; verified device unit + 1
        move    1,-2(17)                ; saved mount path
        pushj   17,native_sys_lookup_user_path
        jumpe   1,native_sys_dtfs_mount_bad3
        move    2,1                     ; mounted-on root vnode
        pop     17,4                    ; device unit + 1
        pop     17,3                    ; restore flags
        pop     17,0                    ; discard saved mount path
        hrrz    3,3
        caile   3,031                   ; RO plus DTFS type override
        jrst    %L137
        move    1,4
        subi    1,1                     ; requested DTC0..DTC7 unit
        push    17,0                    ; returned root scratch
        movei   4,(17)
        .globl  sys_dtfs_mount_jump
sys_dtfs_mount_jump:
        pushj   17,kret_neg1
        pop     17,0                    ; result scratch
        popj    17,
native_sys_dtfs_mount_bad2:
        pop     17,0
        pop     17,0
        jrst    %L137
native_sys_dtfs_mount_bad3:
        pop     17,0
        jrst    native_sys_dtfs_mount_bad2
native_sys_dtfs_mount_denied:
        pop     17,0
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
        ; AC1 target, AC2 link path.
        pushj   17,native_sys_two_paths
        jumpl   1,%L137
        pushj   17,file_symlink
        jrst    native_sys_mapped_return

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
        caile   5,034                  ; now includes ext 054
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
        .word   native_sys_dtfs_recover_v1531,,native_sys_procctl

; Explicit destructive administration of a quarantined noncritical DTFS/D6FS.
; This is deliberately *not* the retired DTFS_FORMAT UUO: there is no
; implicit reformat or "media looks valid" recovery.  The caller supplies
; either a live FD to abandon or a zero-based MM mount slot to discard.
; Under v1575 operator trust, retirement requires no physical new reel:
; the operator quarantines damaged media; the next MOUNT validates it.
; D6FS discard does not publish CLEAN or attempt repair.
; Only uid 0 may initiate the operation. Each target helper independently
; checks the published VFS slot and its sticky WRITE_UNCERTAIN flag.
native_sys_dtfs_recover_v1531:
        pushj   17,file_check_root
        jumpn   1,kret_neg1
        hrrz    1,3
        caie    2,1                     ; ABANDON_FD
        jrst    native_sys_dtfs_recover_discard_v1531
        jrst    file_dtfs_abandon_fd_v1531
native_sys_dtfs_recover_discard_v1531:
        caie    2,2                     ; REPLACE_SLOT
        jrst    kret_neg1
        jrst    vfs_dtfs_discard_slot_v1531

; Read a logical block of the mounted root D6FS through the existing
; BLOCKSET mapper. This is intentionally read-only: metadata repair needs
; a separate exclusive, checked transition and cannot use this syscall.
; AC2=logical block, AC3=user destination (128 words).
native_sys_d6fs_read_block:
        pushj   17,file_check_root      ; raw metadata is privileged
        jumpn   1,kret_neg1
        move    5,vfs_namespace_root
        jumpe   5,kret_neg1
        ldb     4,[POINT 6,5,5]         ; vnode provider
        caie    4,6                     ; D6FS only
        jrst    kret_neg1
        move    1,5
        push    17,2                    ; save logical address
        push    17,3                    ; preserve user buffer across VFS query
        pushj   17,vfs_readonly
        jumpe   1,native_sys_d6fs_read_unmapped ; reject mounted RW data
        move    1,(17)                  ; user buffer
        pushj   17,native_sys_map_one
        jumpe   1,native_sys_d6fs_read_unmapped
        add     3,4                     ; physical one-past user mapping
        movei   5,0200(1)
        camle   5,3
        jrst    native_sys_d6fs_read_bad
        move    3,1                     ; mapped user destination
        move    2,-1(17)                ; logical D6FS block
        move    1,vfs_namespace_root
        movei   6,026                   ; D6FS private raw RO read
        movei   7,6                     ; D6FS provider
        pushj   17,fs_provider_reg_call
        jrst    native_sys_d6fs_read_done
native_sys_d6fs_read_bad:
        seto    1,
native_sys_d6fs_read_done:
        sub     17,kconst_2_2
        jrst    native_sys_mapped_return
native_sys_d6fs_read_unmapped:
        sub     17,kconst_2_2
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
native_sys_settime_call:
        jrst    wall_clock_set

native_sys_brk:
        move    1,2
        pushj   17,vm_space_brk_current
        .equ    PROC_OOM_BRK_ENABLED_V1000,1
.if PROC_OOM_BRK_ENABLED_V1000
        camn    1,[-1]
        jrst    native_sys_brk_check_cause_v1000
        popj    17,
native_sys_brk_check_cause_v1000:
        camn    2,[-1]
        jrst    native_sys_brk_oom_v1000
        popj    17,
native_sys_brk_oom_v1000:
        movei   1,1
        jrst    proc_fatal_close_current_v879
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
        jrst    native_sys_fsinfo_capacity_v1492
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

native_sys_fsinfo_capacity_v1492:
        move    1,vfs_mount_limit
        jumpe   1,kret_neg1
        popj    17,

; PID-1/root storage activation policy.  Discovery and module installation
; remain boot work; this call only enables or disables an available service.
native_sys_storagectl:
        pushj   17,file_check_root
        jumpn   1,native_sys_storagectl_bad
        move    6,2                    ; activation mask
        jumpl   6,native_sys_storagectl_bad
        caile   6,3
        jrst    native_sys_storagectl_bad

        ; LOGSTORE is optional.  An uninstalled service is already disabled,
        ; so a request with the LOGSTORE bit clear must succeed rather than
        ; making an unrelated SWAP-only STORAGECTL fail through the default
        ; kret_neg1 patch slot.  Enabling LOGSTORE still requires the MRES.
        move    1,6
        andi    1,2
        movei   5,6                    ; LOGSTORE MRES ENABLE
sys_logstore_call_0:
        pushj   17,kret_neg1
        setz    7,                     ; optional enable failure
        trnn    6,2
        jrst    native_sys_storagectl_log_ok
        jumpe   1,native_sys_storagectl_log_ok
        movei   7,1
native_sys_storagectl_log_ok:

        move    1,6
        andi    1,1
        movem   1,backstore_enabled
        jumpn   7,native_sys_storagectl_bad
        setz    1,
        jrst    native_sys_storagectl_done
native_sys_storagectl_bad:
        seto    1,
native_sys_storagectl_done:
        popj    17,

native_sys_mkfifo:
        move    1,2                    ; user path
        push    17,3                   ; preserve mode across VM translation
        pushj   17,native_sys_map_one
        pop     17,2
        jumpe   1,kret_neg1
        hrrz    2,2
        pushj   17,file_mkfifo
        jrst    native_sys_mapped_return


; Privileged LOGSTORE drain transport.  AC2=SYS_LOGCTL_*, AC3=argument,
; AC4=user buffer where required.  Sink policy and drain-state recovery remain
; in userland; these patched jumps expose only the already-resident LOGSTORE
; and MTC services.
native_sys_logctl:
        push    17,2
        push    17,3
        push    17,4
        pushj   17,file_check_root
        jumpn   1,native_sys_logctl_bad3
        move    5,-2(17)               ; operation
        caile   5,010
        jrst    native_sys_logctl_bad3
        jumpe   5,native_sys_logctl_status ; STATUS
        cain    5,1                    ; READ BLOCK
        jrst    native_sys_logctl_logio
        cain    5,2                    ; WRITE BLOCK
        jrst    native_sys_logctl_logio
        cain    5,3                    ; MTC STATUS
        jrst    native_sys_logctl_mtc_status
        cain    5,4                    ; MTC WRITE
        jrst    native_sys_logctl_mtc_write
        cain    5,5                    ; MTC FILEMARK
        jrst    native_sys_logctl_mtc_filemark
        cain    5,7                    ; LOGSTORE WAIT
        jrst    native_sys_logctl_wait
        cain    5,010                  ; LOGSTORE APPEND
        jrst    native_sys_logctl_append
        ; MTC REWIND
        move    1,-1(17)               ; unit
        movei   4,0000400
sys_mtc_call_0:
        pushj   17,kret_neg1
        jrst    native_sys_logctl_done3

native_sys_logctl_status:
        move    1,(17)                 ; user status[3]
        movei   5,3
        pushj   17,native_sys_logctl_map
        movei   5,1
sys_logstore_call_1:
        pushj   17,kret_neg1
        movem   1,(6)
        movem   2,1(6)
        movem   3,2(6)
        pushj   17,vm_user_mapping_release
        setz    1,
        jrst    native_sys_logctl_done3

native_sys_logctl_logio:
        move    1,(17)                 ; user 128-word block
        movei   5,0200
        pushj   17,native_sys_logctl_map
        move    1,-1(17)               ; relative block
        move    2,6
        move    5,-2(17)
        addi    5,1                    ; LOGSTORE MRES READ=2/WRITE=3
sys_logstore_call_2:
        pushj   17,kret_neg1
        push    17,1
        pushj   17,vm_user_mapping_release
        pop     17,1
        jrst    native_sys_logctl_done3

native_sys_logctl_mtc_status:
        move    1,(17)                 ; user status word
        pushj   17,native_sys_map_one
        jumpe   1,native_sys_logctl_bad3
        move    6,1
        move    1,-1(17)               ; unit
        movei   4,1
sys_mtc_call_1:
        pushj   17,kret_neg1
        movem   1,(6)
        pushj   17,vm_user_mapping_release
        setz    1,
        jrst    native_sys_logctl_done3

native_sys_logctl_mtc_write:
        move    1,(17)                 ; user record
        movei   5,0200
        pushj   17,native_sys_logctl_map
        move    1,-1(17)               ; unit
        move    2,6
        movei   3,0200
        seto    4,                     ; MTC_OP_WRITE
sys_mtc_call_2:
        pushj   17,kret_neg1
        push    17,1
        pushj   17,vm_user_mapping_release
        pop     17,1
        jrst    native_sys_logctl_done3

native_sys_logctl_mtc_filemark:
        move    1,-1(17)               ; unit
        movei   4,0001400
sys_mtc_call_3:
        pushj   17,kret_neg1
        jrst    native_sys_logctl_done3

native_sys_logctl_wait:
        move    1,-1(17)               ; producer sequence seen by caller
        movei   5,5                    ; LOGSTORE_MRES_OP_WAIT
sys_logstore_call_3:
        pushj   17,kret_neg1
        jrst    native_sys_logctl_done3

native_sys_logctl_append:
        move    1,(17)                 ; user 128-word record scratch
        movei   5,0200
        pushj   17,native_sys_logctl_map
        move    1,6
        movei   5,4                    ; LOGSTORE_MRES_OP_APPEND
sys_logstore_call_4:
        pushj   17,kret_neg1
        push    17,1
        pushj   17,vm_user_mapping_release
        pop     17,1
        jrst    native_sys_logctl_done3

; Map AC1 and require AC5 contiguous user words.  AC6 receives the mapped
; base.  All LOGCTL users share the same three-word syscall frame, so failure
; can tail directly into its common unwind.  AC5 survives VM mapping helpers.
native_sys_logctl_map:
        pushj   17,native_sys_map_one
        jumpe   1,native_sys_logctl_bad3
        move    6,1
        move    0,1
        add     0,5
        move    7,3
        add     7,4
        camle   0,7
        jrst    native_sys_logctl_bad_map3
        popj    17,

native_sys_logctl_bad_map3:
        pushj   17,vm_user_mapping_release
native_sys_logctl_bad3:
        seto    1,
native_sys_logctl_done3:
        sub     17,kconst_3_3
        popj    17,

        ; KINIT patches the RH of each PUSHJ directly to the installed MRES.
        ; Uninstalled services retain their native kret_neg1 target.
        .globl sys_logstore_call_0
        .globl sys_logstore_call_1
        .globl sys_logstore_call_2
        .globl sys_logstore_call_3
        .globl sys_logstore_call_4
        .globl sys_mtc_call_0
        .globl sys_mtc_call_1
        .globl sys_mtc_call_2
        .globl sys_mtc_call_3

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
        ; Save the optional V2 mask before the old image can disappear.
        ; Do not read beyond the mapped span. exec_replace_current validates
        ; version, counts, mask and complete stream before any commit.
        setz    5,
        caige   2,3
        jrst    native_sys_exec_mask_v117
        hlrz    6,(1)
        cain    6,2
        hlrz    5,1(1)
native_sys_exec_mask_v117:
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
native_sys_exec_fatal_v117:
        movei   1,1
        jrst    proc_fatal_close_current_v879
native_sys_exec_commit:
        ; Provider close can sleep, replacing the shared u-area AC save
        ; image. Copy the completed startup vector to the private stack
        ; only on this path, after the deep loader frame has unwound.
        jumpe   2,native_sys_exec_enter_v117
        move    6,file_table
        subi    6,026
        push    17,(6)
        push    17,1(6)
        push    17,2(6)
        push    17,3(6)
        push    17,4(6)
        move    1,2
        pushj   17,vm_user_mapping_hold
        pushj   17,file_close_mask_v117
        pushj   17,vm_user_mapping_release
        jumpn   1,native_sys_exec_close_fail_v120
        pop     17,5
        pop     17,4
        pop     17,3
        pop     17,2
        pop     17,1
        jrst    proc_exec_enter
native_sys_exec_close_fail_v120:
        sub     17,[5,,5]
        jrst    native_sys_exec_fatal_v117
native_sys_exec_enter_v117:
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


; Read one raw 128-word DECtape block for transient userspace media discovery.
; AC2=unit, AC3=physical block, AC4=user buffer.  The scanner/checksum logic
; deliberately remains outside the resident kernel.
native_sys_dtc_read_block:
        push    17,010
        setz    010,                    ; read operation
        jrst    native_sys_dtc_block

; Root-only raw DECtape block write used by transient filesystem formatters.
; AC2=unit, AC3=physical block, AC4=user source buffer.
native_sys_dtc_write_block:
        pushj   17,file_check_root
        jumpn   1,kret_neg1
        push    17,010
        movei   010,1                   ; write operation

native_sys_dtc_block:
        move    6,2
        move    7,3
        move    1,4
        pushj   17,native_sys_map_one
        jumpe   1,native_sys_dtc_block_bad_map
        add     3,4                     ; physical one-past mapping end
        movei   5,0200(1)              ; 128 words required
        camle   5,3
        jrst    native_sys_dtc_block_bad
        move    3,1                     ; mapped buffer
        hrrz    1,6
        hrrz    2,7
        jumpn   010,native_sys_dtc_write_call
        .globl  sys_dtc_read_block_jump
sys_dtc_read_block_jump:
        pushj   17,kret_neg1
        jrst    native_sys_dtc_block_done
native_sys_dtc_write_call:
        .globl  sys_dtc_write_block_jump
sys_dtc_write_block_jump:
        pushj   17,kret_neg1
native_sys_dtc_block_done:
        pop     17,010
        jrst    native_sys_mapped_return
native_sys_dtc_block_bad:
        pushj   17,vm_user_mapping_release
native_sys_dtc_block_bad_map:
        pop     17,010
        jrst    kret_neg1


; Root-only MEMFS mount requested by userspace policy.  AC2 is the user target
; pathname, AC3 is the total number of words to devote to MEMFS, and AC4 holds
; MEMFS mount-policy flags.  Allocation
; and filesystem-specific validation remain inside the MEMFS MRES.
native_sys_memfs_mount:
        push    17,2
        push    17,3
        push    17,4
        pushj   17,file_check_root
        jumpn   1,native_sys_memfs_mount_bad
        move    1,-2(17)
        pushj   17,native_sys_lookup_user_path
        jumpe   1,native_sys_memfs_mount_bad
        move    2,-1(17)
        move    3,(17)
        movei   6,023                   ; FS_MRES_OP_MEMFS_MOUNT
        movei   7,4                     ; MEMFS_PROVIDER
        pushj   17,fs_provider_reg_call
        sub     17,kconst_3_3
        popj    17,
native_sys_memfs_mount_bad:
        sub     17,kconst_3_3
        jrst    kret_neg1


; D6FS userspace handoff remains supported.  TSFS mount is boot-only:
; KINIT invokes the resident TSFS provider directly, not this syscall.
native_sys_d6fs_mount:
        movei   5,016                    ; D6FS_MOUNT_WORDS
        movei   6,6                      ; D6FS_PROVIDER

        .globl  fs_provider_reg_call
        .globl  fs_copy_words
native_sys_mount_handoff:
        push    17,5                     ; handoff words
        push    17,6                     ; provider
        push    17,2                     ; user handoff
        push    17,4                     ; mount flags
        push    17,3                     ; target path survives root check
        pushj   17,file_check_root
        jumpn   1,native_sys_mount_handoff_denied5
        move    1,(17)                   ; resolve target before retaining map
        pushj   17,native_sys_lookup_user_path
        jumpe   1,native_sys_mount_handoff_denied5
        pop     17,0                     ; discard saved target path
        push    17,1                     ; target vnode
        ; Validate the mount point before fs_provider_reg_call takes the
        ; serialized filesystem-provider lock.  Provider MOUNT_UNIT may call
        ; vfs_mount_prevalidated(), but must never recurse through vfs_stat()
        ; while holding that same lock.
        add     17,kconst_7_7               ; struct vfs_stat
        move    1,-7(17)                ; target vnode
        movei   2,-6(17)                ; stat result
        pushj   17,vfs_stat
        jumpn   1,native_sys_mount_handoff_bad_stat
        move    0,-6(17)                ; st.type
        sub     17,kconst_7_7
        caie    0,1                     ; VFS_TYPE_DIR
        jrst    native_sys_mount_handoff_bad5
        move    1,-2(17)                 ; user handoff
        pushj   17,native_sys_map_one
        jumpe   1,native_sys_mount_handoff_bad5
        move    0,1
        add     0,-4(17)                 ; one-past required handoff
        move    5,3
        add     5,4                      ; one-past mapped user extent
        camle   0,5
        jrst    native_sys_mount_handoff_bad_map
        move    2,(17)                   ; mounted-on vnode
        move    3,-1(17)                 ; VFS_MOUNT_* flags
        move    7,-3(17)                 ; provider
        movei   6,022                    ; FS_MRES_OP_MOUNT_UNIT
        ; The provider ABI always supplies AC4 as rootp.  Runtime callers do
        ; not need the mounted root vnode, but TSFS still writes it through
        ; that pointer just like the boot-time MOUNT_UNIT path.  Give the
        ; provider a kernel-stack scratch word rather than a null pointer.
        push    17,0
        movei   4,(17)
        pushj   17,fs_provider_reg_call
        sub     17,kconst_1_1
        pushj   17,vm_user_mapping_release
        sub     17,kconst_5_5
        popj    17,
native_sys_mount_handoff_bad_stat:
        sub     17,kconst_7_7
        jrst    native_sys_mount_handoff_bad5
native_sys_mount_handoff_bad_map:
        pushj   17,vm_user_mapping_release
native_sys_mount_handoff_bad5:
        sub     17,kconst_5_5
        jrst    kret_neg1
native_sys_mount_handoff_bad4:
        sub     17,kconst_4_4
        jrst    kret_neg1
native_sys_mount_handoff_denied5:
        sub     17,kconst_5_5
        jrst    kret_neg1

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
        push    17,2                    ; path
        push    17,3                    ; uid
        push    17,4                    ; gid
        pushj   17,file_check_root
        jumpn   1,native_sys_chown_fail
        move    1,-2(17)               ; path
        pushj   17,native_sys_lookup_user_path
        jumpe   1,native_sys_chown_fail
        move    2,-1(17)               ; uid
        move    3,(17)                 ; gid
        sub     17,kconst_3_3
        jrst    vfs_chown
native_sys_chown_fail:
        sub     17,kconst_3_3
        jrst    kret_neg1

native_sys_rmdir:
        move    1,2
        pushj   17,native_sys_map_one
        jumpe   1,kret_neg1
        pushj   17,file_rmdir
        jrst    native_sys_mapped_return

native_sys_utime:
        push    17,3                    ; TIME36
        move    1,2                    ; path
        pushj   17,native_sys_lookup_user_path
        jumpe   1,native_sys_utime_fail
        push    17,1                    ; vnode
        pushj   17,file_check_owner
        jumpn   1,native_sys_utime_owner_fail
        pop     17,1
        pop     17,2                    ; TIME36
        jrst    vfs_utime
native_sys_utime_owner_fail:
        pop     17,0
native_sys_utime_fail:
        sub     17,kconst_1_1
        jrst    kret_neg1

native_sys_sleep:
        hrrz    1,2
        jrst    proc_sleep_user_v130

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

native_sys_getchar_policy:
        pushj   17,proc_tty_read_enter
        jumpl   1,%L137
        push    17,1                   ; logical controlling TTY
        pushj   17,proc_tty_line_take  ; drain cooked data before hardware
        came    1,[-3]
        jrst    native_sys_getchar_buffered
        move    1,(17)                 ; restore logical TTY
native_sys_getchar_again:
        pushj   17,native_sys_getchar_call
        jumpl   1,native_sys_getchar_error
        move    2,1                    ; character
        pop     17,1                   ; logical TTY
        pushj   17,proc_tty_input
        camn    1,[-3]                 ; consumed/editing/signal: retry
        jrst    native_sys_getchar_policy
        jrst    %L65
native_sys_getchar_buffered:
native_sys_getchar_error:
        sub     17,kconst_1_1
        jrst    %L65

        ; MINIT first supplies the CTY bootstrap target and later retargets
        ; this word to the generic logical-TTY input dispatcher.
        .globl  native_sys_getchar_call
native_sys_getchar_call:
        jrst    kret_neg1

native_sys_putchar:
        ; Bind the byte to the caller's controlling logical TTY before the
        ; MRES dispatcher selects CTY, DCS, or GE.
        pushj   17,proc_tty_output
        jumpl   1,kret_neg1
        .globl  native_sys_putchar_call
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
