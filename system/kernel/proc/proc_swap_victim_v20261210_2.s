; Disk-swap MRES only. Exact former KCORE victim selection policy.
        .text
        .globl proc_swap_victim
        .equ    PROC_CPU_LH_MASK_V20261210_2,017
        .equ    PROC_FATAL_CLOSE_BIT_V20261210_2,4
        .equ    PROC_FDCTL_OFFSET_V20261210_2,024
        .equ    PROC_NICE_BIAS_V20261210_2,024
        .equ    PROC_NICE_LH_MASK_V20261210_2,077
        .equ    PROC_SLEEP_LH_MASK_V20261210_2,07
        .equ    PROC_STATE_LH_MASK_V20261210_2,0700000
        .equ    PROC_STATE_RUN_V20261210_2,0200000
        .equ    PROC_STATE_SLEEP_V20261210_2,0300000
        .equ    PROC_STATE_STOP_V20261210_2,0600000
        .equ    PROC_TRANSITION_RH_V20261210_2,0200000
        .equ    PROC_USER_MAP_BIT_V20261210_2,2
        .equ    PROC_WAIT_LH_FIELD_MASK_V20261210_2,03
        .equ    PROC_WORDS_V20261210_2,3

; Swap-out victim selection is distinct from OOM termination.
; It may select another process to page out, but never to kill.
; OOM v981: only a failed allocation's requester may be terminated,
; and forced termination remains disabled until teardown is safe.
proc_swap_victim:
        add     17,kconst_7_7
        movei   0,-6(17)
        hrli    0,010
        blt     0,(17)                  ; save AC10..AC16
        move    010,1                   ; excluded owner
        movei   011,1
        move    012,proc_table
        addi    012,PROC_WORDS_V20261210_2
        setz    013,                    ; no best slot yet
        setz    014,                    ; best score

proc_swap_victim_loop:
        caml    011,proc_high_slot
        jrst    proc_swap_victim_done
        camn    011,010
        jrst    proc_swap_victim_next
        camn    011,proc_current_slot
        jrst    proc_swap_victim_next

        hlrz    015,2(012)              ; packed scheduling LH
        move    016,015
        andi    016,PROC_STATE_LH_MASK_V20261210_2
        caie    016,PROC_STATE_SLEEP_V20261210_2
        cain    016,PROC_STATE_STOP_V20261210_2
        jrst    proc_swap_victim_state_ok
        caie    016,PROC_STATE_RUN_V20261210_2
        jrst    proc_swap_victim_next

proc_swap_victim_state_ok:
        move    1,(012)                 ; meta
        trne    1,PROC_TRANSITION_RH_V20261210_2
        jrst    proc_swap_victim_next
        trnn    1,0400000               ; PROC_F_UAREA in meta RH
        jrst    proc_swap_victim_next
        hlrz    1,1                     ; stable u-area base
        move    2,PROC_FDCTL_OFFSET_V20261210_2(1)
        trne    2,PROC_USER_MAP_BIT_V20261210_2
        jrst    proc_swap_victim_next
        trne    2,PROC_FATAL_CLOSE_BIT_V20261210_2
        jrst    proc_swap_victim_next
        move    1,proc_swap_records
        add     1,011
        skipn   (1)
        jrst    proc_swap_victim_next
        hrrz    1,1(012)                ; resident VM relocation base
        jumpe   1,proc_swap_victim_next
        pushj   17,mm_is_pinned
        jumpn   1,proc_swap_victim_next

        ; Sleeping/stopped jobs strongly outrank runnable jobs.  Preserve the
        ; exact C policy score so victim choice does not change.
        move    1,015
        andi    1,PROC_STATE_LH_MASK_V20261210_2
        caie    1,PROC_STATE_SLEEP_V20261210_2
        cain    1,PROC_STATE_STOP_V20261210_2
        jrst    proc_swap_victim_sleep_score

        move    016,015                 ; recent CPU penalty
        lsh     016,-6
        andi    016,PROC_CPU_LH_MASK_V20261210_2
        move    1,015                   ; biased nice
        andi    1,PROC_NICE_LH_MASK_V20261210_2
        add     016,1
        addi    016,01000
        caig    1,PROC_NICE_BIAS_V20261210_2
        jrst    proc_swap_victim_consider
        subi    1,PROC_NICE_BIAS_V20261210_2
        lsh     1,3                     ; *010
        add     016,1
        addi    016,02000
        jrst    proc_swap_victim_consider

proc_swap_victim_sleep_score:
        move    016,015
        lsh     016,-012                ; sleep age is LH bits 10..12
        andi    016,PROC_SLEEP_LH_MASK_V20261210_2
        lsh     016,6                   ; *0100
        addi    016,04000
        move    1,015
        lsh     1,-015                  ; wait class is LH bits 13..14
        andi    1,PROC_WAIT_LH_FIELD_MASK_V20261210_2
        jumpe   1,proc_swap_victim_consider
        addi    016,040

proc_swap_victim_consider:
        jumpe   013,proc_swap_victim_take
        camg    016,014
        jrst    proc_swap_victim_next
proc_swap_victim_take:
        move    013,011
        move    014,016

proc_swap_victim_next:
        addi    012,PROC_WORDS_V20261210_2
        aoja    011,proc_swap_victim_loop

proc_swap_victim_done:
        move    1,013
        jumpn   1,proc_swap_victim_return
        seto    1,
proc_swap_victim_return:
        movei   0,-6(17)
        hrl     0,0
        hrri    0,010
        blt     0,016                   ; restore AC10..AC16
        sub     17,kconst_7_7
        popj    17,
