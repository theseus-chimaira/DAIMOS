; Shared PDP-6/KA10 resident process policy, native C ABI.
; proc.c is the reference for host fixtures. No added persistent storage.
        .text
        .globl proc_tty_line_reset
        .globl proc_tty_line_try_reset
        .globl proc_tty_mode_set
        .globl proc_exit_finish
        .globl proc_sched_age_phase
        .globl proc_tty_records
        .globl proc_tty_line_bases

; Only retire the published line after exact MM owner release succeeds.
; Both entry points have the same operation; the void caller ignores AC1.
proc_tty_line_reset:
proc_tty_line_try_reset:
        jumpl   1,kret_neg4
        cail    1,025
        jrst    kret_neg4
        push    17,10
        move    10,1
        pushj   17,proc_tty_line_base_get
        jumpe   1,tty_reset_return
        movei   3,02000(10)
        movei   2,3
        pushj   17,mm_free
        jumpn   1,tty_reset_return
        move    1,10
        movei   2,0
        pushj   17,proc_tty_line_base_set
        movei   1,0
tty_reset_return:
        pop     17,10
        popj    17,

; Reject invalid tty/mode before touching state. Keep old mode on refusal.
proc_tty_mode_set:
        jumpl   1,kret_neg1
        cail    1,025
        jrst    kret_neg1
        tdne    2,[-010]
        jrst    kret_neg1
        ldb     3,[POINT 3,proc_tty_records(1),10]
        camn    3,2
        jrst    tty_mode_same
        push    17,10
        push    17,11
        move    10,1
        move    11,2
        pushj   17,proc_tty_line_try_reset
        jumpn   1,tty_mode_fail
        dpb     11,[POINT 3,proc_tty_records(10),10]
        move    1,11
tty_mode_return:
        pop     17,11
        pop     17,10
        popj    17,
tty_mode_fail:
        seto    1,
        jrst    tty_mode_return
tty_mode_same:
        move    1,2
        popj    17,

; Idle-stack EXIT finalizer: preserve PREVM/deferred ownership exactly.
proc_exit_finish:
        push    17,10
        move    2,1
        move    10,proc_current_slot
        setzm   proc_current_slot
        setzm   proc_current_ptr
        move    1,10
        pushj   17,proc_finish_slot_owner
        jumpe   1,exit_finish_live
        move    3,10
        lsh     3,1
        add     3,10
        add     3,proc_table
        move    4,(3)
        andi    4,0600000
        caie    4,0600000
        jrst    exit_finish_fail
        hlrz    4,(3)
        skipl   067(4)
        jrst    exit_finish_fail
        move    5,1(3)
        camn    5,[-1]
        jrst    exit_finish_deferred
exit_finish_check:
        move    5,067(4)
        tlnn    5,0100000
        jrst    exit_finish_fail
exit_finish_deferred:
        movei   1,1
        jrst    exit_finish_return
exit_finish_fail:
        seto    1,
exit_finish_return:
        pop     17,10
        popj    17,
exit_finish_live:
        pop     17,10
        jrst    proc_has_live_user

        .bss
; Accumulate scheduler ticks towards the next 64-tick sleeping-process age update.
proc_sched_age_phase:
        .block 1
; Packed per-terminal control records for the 025 supported logical TTY slots.
proc_tty_records:
        .block 025
; Packed canonical-line allocation bases, two 18-bit addresses per word.
proc_tty_line_bases:
        .block 013
