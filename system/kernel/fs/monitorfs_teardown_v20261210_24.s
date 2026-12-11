; Read-only process diagnostic owned by the pinned MonitorFS package.
; AC2 contains the existing PROCCTL GETTEARDOWN argument; no change to
; owner-stack teardown, retry policy or MM validation in fixed KCORE.
        .text
        .globl  proc_high_slot
        .globl  proc_table
        .globl  proc_finish_last_tick_v881
        .globl  mm_uarea_probe_v887
        .globl  kret_neg1
        .globl  kret_zero
        .globl  kret_one
        .equ    PROC_STATE_LH_MASK,0700000
        .equ    PROC_FATAL_CLOSE_BIT,4
        .equ    PROC_FINALIZE_OFFSET,067
        .equ    PROC_FINALIZE_MARK_LH,0400000
        .equ    PROC_FINALIZE_PREVM_LH,0100000
        .equ    PROC_TRANSITION_RH,0200000
        .equ    PROC_FDCTL_OFFSET,024
        .equ    PROC_FILE_TABLE_OFFSET,026

; Read-only per-slot fatal-teardown diagnostic, no new permanent state.
; AC2 contains a PID (process slot); zero/invalid/FREE return -1.
; Return 0 for normal process or zombie, 1 for owner-stack FILE
; cleanup, (retry_ticks << 2)|2 for deferred post-VM MM cleanup,
; or (retry_ticks << 2)|3 for pre-VM unpublished RUN rollback.
; An opt-in query with bit 01000 also exposes an EXIT PREVM owner
; as stage 3 with bit 18 set. Legacy queries remain unchanged.
; The shared retry interval is already resident in the LH of
; proc_finish_last_tick_v881. Do not expose private stack addresses.
        .globl  mfs_teardown_query_v20261210_24
mfs_teardown_query_v20261210_24:
        move    7,2
        move    6,2
        andi    6,0776000             ; permit detail 0400 and opt-in 01000
        jumpn   6,kret_neg1
        andi    2,0377                ; PID is still an 8-bit slot
        jumpe   2,kret_neg1           ; slot 0 is not a user process
        caml    2,proc_high_slot
        jrst    kret_neg1
        move    3,2
        lsh     3,1
        add     3,2
        add     3,proc_table
        hlrz    5,2(3)                ; scheduler state, FREE = 0
        andi    5,PROC_STATE_LH_MASK
        jumpe   5,kret_neg1
        ; A failed, unpublished RUN VM teardown can have no u-area.
        ; Its SIDL-only retry marker is therefore checked before the
        ; ordinary FILE/MM diagnostic's stable-u-area requirement.
        move    6,2(3)
        trnn    6,02                   ; PROC_SIDL_DISCARD_VM_RH
        jrst    proc_control_td_uarea_v894
        hlrz    5,6
        andi    5,PROC_STATE_LH_MASK
        caie    5,0100000             ; PROC_SIDL
        jrst    proc_control_td_uarea_v894
        move    5,(3)
        trnn    5,PROC_TRANSITION_RH
        jrst    proc_control_td_uarea_v894
        ; Stage 3: unpublished RUN VM cleanup, existing shared delay.
        ; There is no safe address or provider-specific error to export.
        movei   1,3
        jrst    proc_control_td_delay_v20261210_20
proc_control_td_uarea_v894:
        move    5,(3)
        trnn    5,0400000             ; no stable u-area (ZOMB etc.)
        jrst    kret_zero
        hlrz    5,5
        jumpe   5,kret_neg1           ; inconsistent stable owner
        ; Fatal APR/EXEC exits retain PROC_FATAL_CLOSE_BIT after their
        ; private FILE close has succeeded and they hand off to slot 0.
        ; If VM release then refuses, the opt-in query must report the
        ; PREVM EXIT owner, not a stale FILE-close stage. Legacy calls
        ; still see the historical FILE stage until final release.
        trnn    7,01000
        jrst    proc_control_td_file_check_v1755
        move    6,(3)
        trnn    6,PROC_TRANSITION_RH
        jrst    proc_control_td_file_check_v1755
        move    6,1(3)
        camn    6,[-1]
        jrst    proc_control_td_file_check_v1755
        ; The fast path may bypass FILE precedence only for an exact
        ; PREVM owner. A live VM and TRANSITION alone are insufficient:
        ; otherwise a malformed/unmarked fatal FILE owner is hidden.
        move    6,PROC_FINALIZE_OFFSET(5)
        tlnn    6,PROC_FINALIZE_MARK_LH
        jrst    proc_control_td_file_check_v1755
        tlnn    6,PROC_FINALIZE_PREVM_LH
        jrst    proc_control_td_file_check_v1755
        jrst    proc_control_td_prevm_ready_v20261210_20
proc_control_td_file_check_v1755:
        move    6,PROC_FDCTL_OFFSET(5)
        trne    6,PROC_FATAL_CLOSE_BIT
        jrst    proc_control_td_file_v887
        move    6,(3)
        trnn    6,PROC_TRANSITION_RH
        jrst    kret_zero
        move    6,1(3)
        camn    6,[-1]                ; VM_SPACE_NONE only
        jrst    proc_control_td_vm_none_v886
        ; Before VM destruction an EXIT finalizer owns the still-live
        ; VM and u-area, but legacy GETTEARDOWN reports stage NONE.
        ; Expose this owner only to callers requesting the extension.
        trnn    7,01000
        jrst    kret_zero
proc_control_td_prevm_check_v1755:
        move    6,PROC_FINALIZE_OFFSET(5)
        tlnn    6,PROC_FINALIZE_MARK_LH
        jrst    kret_zero
        tlnn    6,PROC_FINALIZE_PREVM_LH
        jrst    kret_zero
proc_control_td_prevm_ready_v20261210_20:
        move    1,[1,,3]               ; EXIT PREVM, not unpublished RUN
        jrst    proc_control_td_delay_v20261210_20
proc_control_td_vm_none_v886:
        move    6,PROC_FINALIZE_OFFSET(5)
        tlnn    6,PROC_FINALIZE_MARK_LH
        jrst    kret_zero
        trne    7,0400
        jrst    proc_control_td_mm_detail_v887
        movei   1,2
proc_control_td_delay_v20261210_20:
        hlrz    6,proc_finish_last_tick_v881
        andi    6,0377777
        lsh     6,2
        ior     1,6
        popj    17,

; Detail is an on-demand snapshot of still-live FILE entries.
; A successful close already cleared its entry; remaining entries
; retain their original provider IDs. No address leaves the kernel.
proc_control_td_file_v887:
        trnn    7,0400
        jrst    kret_one
        movei   3,PROC_FILE_TABLE_OFFSET(5)
        setz    6,                     ; number of remaining descriptors
        movei   4,020                 ; no first fd yet
        setz    0,                     ; first provider class: VFS
        setz    2,                     ; fd index
proc_control_td_file_loop_v887:
        skipn   (3)
        jrst    proc_control_td_file_next_v887
        aoj     6,
        caie    4,020
        jrst    proc_control_td_file_next_v887
        move    4,2
        move    1,(3)
        tlz     1,700070              ; canonical VFS/PIPE/DPY vnode
        camn    1,[020002000010]      ; active DPY raw list
        jrst    proc_control_td_dpy_v887
        hlrz    1,1
        caie    1,070001              ; PIPE provider (mount 0,kind 1)
        jrst    proc_control_td_file_next_v887
        movei   0,1
        jrst    proc_control_td_file_next_v887
proc_control_td_dpy_v887:
        movei   0,2
proc_control_td_file_next_v887:
        addi    3,2
        aoj     2,
        caige   2,020
        jrst    proc_control_td_file_loop_v887
        move    1,0
        lsh     1,015
        move    2,4
        lsh     2,010
        ior     1,2
        lsh     6,2
        ior     1,6
        ori     1,1
        ; v888: actual first rejecting provider return, saved by
        ; FILE-close-all in u-area word 067 while the fatal stack
        ; owns its descriptors. Codes 1..5 represent -1..-5;
        ; 6 denotes other nonzero results; 0 means no recorded fail.
        move    3,PROC_FINALIZE_OFFSET(5)
        tlnn    3,040                  ; valid FILE failure witness?
        popj    17,
        hrre    3,PROC_FINALIZE_OFFSET(5)
        movn    3,3
        caige   3,1
        movei   3,6
        caile   3,5
        movei   3,6
        lsh     3,017
        ior     1,3
        popj    17,

proc_control_td_mm_detail_v887:
        move    1,5                   ; exact stable u-area base
        pushj   17,mm_uarea_probe_v887 ; AC2=PID, returns pins/error
        lsh     1,2
        ori     1,2
        popj    17,
