/**
 * @file proc_pdp6.s
 * @brief PDP-6 process control, event/TTY hot paths, and context switching.
 *
 * proc_table is allocated after memory discovery. Each active process owns a
 * stable executive u-area allocated from kernel-dynamic core. Saved CPU/syscall
 * state ends at 044, followed by cwd/file state and the private kernel pushdown
 * list. User VM extents may move or swap independently; the u-area stays
 * resident so sleeping kernel continuations retain valid stack addresses.
 *
 * This is specifically the PDP-6 baseline implementation: PI level 6, low-core
 * PI vectors, software PI requests, user/executive return state, and context
 * frame layout are machine-specific. Later PDP-10 implementations may replace
 * these paths while preserving the proc.h process/u-area ABI.
 *
 * v1605 cross-target boundary: this file currently contains both portable
 * scheduling/TTY/exit policy and low-core PI6 context, APR switch, software
 * PI request and physical VM-base assumptions. The whole PDP-6 object is
 * selected from arch/pdp6_source_map_v1605.mk. A later source-only split
 * should separate machine context/save/restore and PI kick code from policy,
 * with instruction-for-instruction and native testkit acceptance first.
 * Never add a hot-path call solely to introduce a new machine abstraction.
 */

        .equ    PROC_WORDS,3
        .equ    PROC_STATE_LH_MASK,0700000
        .equ    PROC_STATE_RUN,0200000
        .equ    PROC_STATE_SLEEP,0300000
        .equ    PROC_STATE_STOP,0600000
        .equ    PROC_NICE_LH_MASK,077
        .equ    PROC_CPU_LH_MASK,017
        .equ    PROC_SLEEP_LH_MASK,07
        .equ    PROC_WAIT_LH_FIELD_MASK,03
        .equ    PROC_NICE_BIAS,024
        .equ    PROC_USER_MAP_BIT,2
        .equ    PROC_FATAL_CLOSE_BIT,4
        .equ    PROC_FINALIZE_OFFSET,067
        .equ    PROC_FINALIZE_MARK_LH,0400000
        .equ    PROC_FINALIZE_PREVM_LH,0100000
        ; Finalizing owners use the ordinary swap-retry tag bit as an
        ; armed marker. FINALIZE and swap restore are mutually exclusive.
        .equ    PROC_FINISH_ARMED_LH_V1763,040000
        .equ    PROC_SWAP_RETRY_LH,040000
        .equ    PROC_SWAP_RETRY_TICKS,0100
        .equ    PROC_WAIT_LH_MASK,060000
        .equ    PROC_WAIT_EVENT_LH,020000
        .equ    PROC_WAIT_CHILD_LH,040000
        .equ    PROC_WAIT_INTR_LH,060000
        .equ    PROC_CPU_SLEEP_LH_MASK,017700
        .equ    PROC_SCHED_QUANTUM_TICKS,4
        .equ    PROC_TRANSITION_RH,0200000
        .equ    PROC_SCHED_READY_ONCE,01000
        .equ    PROC_TIMER_ACTIVE_LH,0400000
        .equ    PROC_TIMER_DUE_LH,0200000
        .equ    PROC_TIMER_TAG_RH,0400000
        .equ    PROC_TIMER_CLOCK_MASK,0377777
        .equ    PROC_FDCTL_OFFSET,024
        .equ    PROC_FILE_TABLE_OFFSET,026
        .equ    PROC_CRED_OFFSET,066
        .equ    PROC_USTACK_BASE,070
        .equ    PROC_KSTACK_WORDS,0415
        .equ    KERNEL_IDLE_STACK_WORDS,0400

        .equ    PI6_SAVED_LOGICAL_V1,0100
        .equ    CTX_PC,020
        .equ    CTX_KSP,021
        .equ    CTX_M_USER_SP,022
        .equ    CTX_M_SYSCALL_SAVE,023

        .text
        .globl  proc_table
        .globl  proc_slots
        .globl  proc_high_slot
        .globl  proc_current_slot
        .globl  proc_current_ptr
        .globl  proc_sched_cursor
        .globl  proc_sched_deferred_ticks
        .globl  proc_runq_head
        .globl  mach_kernel_stack_base
        .globl  proc_wait_event
        .globl  proc_wait_event_intr
        .globl  proc_sleep_ticks
        .globl  proc_wait_child
        .globl  proc_wait_status
        .globl  proc_wakeup_event
        .globl  proc_sched_pi_tick
        .globl  proc_sched_tick_select
        .globl  proc_sched_resched_select
        .globl  proc_sched_pi_resched
        .globl  proc_sched_kick
        .globl  proc_rt_owner
        .globl  proc_timer_clock
        .globl  proc_timer_next
        .globl  proc_sched_resched_current
        .globl  proc_swap_service_one
        .globl  proc_swap_records
        .globl  proc_swap_pressure_ticks
        .globl  mm_is_pinned
        .globl  proc_swap_victim
        .globl  fs_provider_ready
        .globl  fs_provider_wait_event_v917
        .globl  proc_record_kernel_sp
        .globl  proc_exit_current
        .globl  proc_fatal_close_current_v879
        .globl  proc_finish_slot
        .globl  proc_finish_service_v881
        .globl  proc_slot_discard
        .globl  proc_scope_id
        .globl  kret_zero
        .globl  kret_one
        .globl  kret_neg1
        .globl  pdp10_pi_level6
        .globl  pdp10_pi_sp_save
        .globl  mach_pi_disable
        .globl  mach_pi_restore
        .globl  proc_exit_finish
        .globl  mach_kernel_sp
        .globl  mach_stack_state_v1
        .globl  mach_user_sp
        .globl  mach_syscall_save
        .globl  file_table
        .globl  file_find
        .globl  file_node_from_fd
        .globl  file_close_all_at_v865
        .globl  vm_activate_current
        .globl  proc_slot_ptr
        .globl  proc_runq_add
        .globl  proc_runq_remove
        .globl  proc_trim_high
        .globl  proc_uarea_release
        .globl  proc_exec_stack_busy_v1937
        .globl  proc_swap_storage_invariant_v30
        .globl  proc_tty_release_session
        .globl  proc_tty_line_reset
        .globl  proc_tty_line_try_reset_v897
        .globl  proc_tty_session_has
        .globl  proc_session_teardown
        .globl  proc_notify_parent
        .globl  vm_space_destroy
        .globl  mm_free

/**
 * @brief Select a runnable process after an explicit reschedule.
 *
 * The C spelling needs a thirteen-word local frame because KCC spills the
 * queue-selection state.  PDP-6 has enough callee-saved ACs to keep the whole
 * selection tuple live in registers.  AC10..AC16 are saved/restored with one
 * BLT, reducing both resident text and scheduler memory traffic.
 */
proc_sched_resched_select:
        move    1,proc_sched_deferred_ticks
        setzm   proc_sched_deferred_ticks
        jrst    proc_select_runnable_pdp6

/** Select after a clock quantum, charging at least one elapsed tick. */
proc_sched_tick_select:
        move    4,proc_sched_deferred_ticks
        setzm   proc_sched_deferred_ticks
        ; v884: A permanently runnable user must not starve the
        ; post-VM u-area reaper.  Give slot 0 one short maintenance
        ; turn every 020 clock ticks while cleanup is pending.  Never
        ; steal a runnable realtime owner's turn or a pending disk swap.
        move    2,proc_finish_last_tick_v881
        tlnn    2,0400000             ; deferred MM owner(s) exist
        jrst    proc_sched_tick_normal_v884
        skipn   5,proc_rt_owner
        jrst    proc_sched_tick_reaper_check_v884
        ; A sleeping/stopped RT lease must not starve maintenance when
        ; some other normal user is continuously runnable.
        move    3,5
        lsh     3,1
        add     3,5
        add     3,proc_table
        hlrz    5,2(3)
        andi    5,PROC_STATE_LH_MASK
        caie    5,PROC_STATE_RUN
        jrst    proc_sched_tick_reaper_check_v884
        move    5,(3)
        trne    5,PROC_TRANSITION_RH
        jrst    proc_sched_tick_reaper_check_v884
        jrst    proc_sched_tick_normal_v884
proc_sched_tick_reaper_check_v884:
        move    3,proc_sched_cursor
        trne    3,0400                ; pending slot-0 swap service
        jrst    proc_sched_tick_normal_v884
        hrrz    3,proc_timer_clock
        andi    3,PROC_TIMER_CLOCK_MASK
        andi    2,PROC_TIMER_CLOCK_MASK
        sub     3,2
        andi    3,PROC_TIMER_CLOCK_MASK ; handle timer epoch wrap
        hlrz    5,proc_finish_last_tick_v881
        andi    5,0377777            ; retry delay in unused LH bits
        jumpe   5,proc_sched_tick_normal_v884 ; reject invalid zero delay
        camge   3,5                  ; retry interval has not elapsed
        jrst    proc_sched_tick_normal_v884
        setz    1,                   ; one resumable idle maintenance turn
        popj    17,
proc_sched_tick_normal_v884:
        move    1,4                   ; retain real deferred CPU charge
        jumpn   1,proc_select_runnable_pdp6
        movei   1,1

; AC10 elapsed ticks
; AC11 best slot, AC12 best priority, AC13 best cyclic rank
; AC14 previous scheduler cursor, AC15 current slot, AC16 current descriptor
proc_select_runnable_pdp6:
        add     17,kconst_7_7
        movei   0,-6(17)
        hrli    0,10
        blt     0,(17)
        move    10,1
        skipn   proc_table
        jrst    proc_select_none
        move    1,proc_high_slot
        caig    1,1
        jrst    proc_select_none
        setz    11,
        setz    12,
        setz    13,
        hrrz    14,proc_sched_cursor
        andi    14,0377

        ; Sleep age advances only on the original 64-tick boundary.
        jumpe   10,proc_select_rt
        move    1,proc_sched_age_phase
        add     1,10
        movem   1,proc_sched_age_phase
        caige   1,0100
        jrst    proc_select_rt
        subi    1,0100
        movem   1,proc_sched_age_phase
        movei   15,1
        move    16,proc_table
        addi    16,PROC_WORDS
proc_select_age_loop:
        caml    15,proc_high_slot
        jrst    proc_select_rt
        move    1,2(16)
        lsh     1,-041
        caie    1,PROC_STATE_SLEEP
        jrst    proc_select_age_next
        move    1,2(16)
        lsh     1,-034
        andi    1,PROC_SLEEP_LH_MASK
        cain    1,PROC_SLEEP_LH_MASK
        jrst    proc_select_age_next
proc_select_age_inc:
        movsi   2,02000
        addb    2,2(16)
proc_select_age_next:
        addi    15,1
        addi    16,PROC_WORDS
        jrst    proc_select_age_loop

        ; Real-time ownership wins immediately when its process is resident
        ; and runnable.  A swapped RT owner requests swap and returns slot 0.
proc_select_rt:
        skipn   15,proc_rt_owner
        jrst    proc_select_runq_start
        move    16,15
        lsh     16,1
        add     16,15
        add     16,proc_table
        move    1,2(16)
        lsh     1,-041
        caie    1,PROC_STATE_RUN
        jrst    proc_select_runq_start
        move    1,(16)
        trne    1,PROC_TRANSITION_RH
        jrst    proc_select_runq_start
        movem   15,proc_sched_cursor
        move    1,1(16)
        camn    1,[-1]                 ; VM_SPACE_NONE is not a resident map
        jrst    proc_select_rt_vm_none_v879
        trne    1,0777777
        jrst    proc_select_return_slot
        jrst    proc_select_rt_fatal_check_v879
proc_select_rt_vm_none_v879:
        pushj   17,proc_vm_none_kernel_v119
        jumpe   2,proc_select_runq_start
        jrst    proc_select_return_slot
proc_select_rt_fatal_check_v879:
        ; A post-commit EXEC failure may have no user VM at all. Its
        ; explicitly tagged private executive continuation still runs.
        move    2,(16)
        trnn    2,0400000
        jrst    proc_select_rt_normal_swap_v879
        hlrz    2,2
        move    2,PROC_FDCTL_OFFSET(2)
        trne    2,PROC_FATAL_CLOSE_BIT
        jrst    proc_select_return_slot
proc_select_rt_normal_swap_v879:
        skipn   proc_swap_pressure_ticks
        jrst    proc_select_rt_retry_v1507
        jrst    proc_select_runq_start
proc_select_rt_retry_v1507:
        ; A refused swap-in retains its DISK owner and private stack.
        ; Delay only this owner; another swapped job must remain eligible.
        move    2,(16)
        trnn    2,0400000
        jrst    proc_select_rt_swap
        hlrz    2,2
        jumpe   2,proc_select_rt_swap
        move    4,2
        move    2,PROC_FINALIZE_OFFSET(2)
        tlnn    2,PROC_SWAP_RETRY_LH
        jrst    proc_select_rt_swap
        hrrz    3,proc_timer_clock
        sub     3,2
        andi    3,PROC_TIMER_CLOCK_MASK
        caige   3,PROC_SWAP_RETRY_TICKS
        jrst    proc_select_runq_start
        ; Retire the expired tag: later swap cycles must not inherit it.
        movsi   3,PROC_SWAP_RETRY_LH
        andcam  3,PROC_FINALIZE_OFFSET(4)
proc_select_rt_swap:
        movei   1,0400
        iorm    1,proc_sched_cursor
        jrst    proc_select_none

proc_select_runq_start:
        ; v851: a successful slot-0 swap-in must run once before another
        ; equally ranked swapped candidate can force a new disk exchange.
        ; The existing cursor carries this one-shot hint; verify that the
        ; restored child is still runnable and resident before honoring it.
        move    1,proc_sched_cursor
        trnn    1,PROC_SCHED_READY_ONCE
        jrst    proc_select_runq_normal_v851
        andi    1,0377
        jumpe   1,proc_select_runq_normal_v851
        caml    1,proc_high_slot
        jrst    proc_select_runq_normal_v851
        move    16,1
        lsh     16,1
        add     16,1
        add     16,proc_table
        hlrz    2,2(16)
        andi    2,PROC_STATE_LH_MASK
        caie    2,PROC_STATE_RUN
        jrst    proc_select_runq_normal_v851
        move    2,(16)
        trne    2,PROC_TRANSITION_RH
        jrst    proc_select_runq_normal_v851
        move    2,1(16)
        camn    2,[-1]
        jrst    proc_select_ready_none_v879
        trnn    2,0777777
        jrst    proc_select_runq_normal_v851
        movem   1,proc_sched_cursor
        jrst    proc_select_restore
proc_select_ready_none_v879:
        pushj   17,proc_vm_none_kernel_v119
        jumpe   2,proc_select_runq_normal_v851
        movem   1,proc_sched_cursor
        jrst    proc_select_restore
proc_select_runq_normal_v851:
        hrrz    15,proc_runq_head
proc_select_runq:
        jumpe   15,proc_select_done
        move    16,15
        lsh     16,1
        add     16,15
        add     16,proc_table

        ; Update recent CPU exactly once for each runnable-queue member.
        jumpe   10,proc_select_candidate
        move    1,2(16)
        lsh     1,-030
        andi    1,PROC_CPU_LH_MASK
        came    15,proc_current_slot
        jrst    proc_select_cpu_decay
        move    2,(16)
        trne    2,PROC_TRANSITION_RH
        jrst    proc_select_cpu_decay
        jumpn   1,proc_select_cpu_add
        movei   1,1
proc_select_cpu_add:
        add     1,10
        caile   1,PROC_CPU_LH_MASK
        movei   1,PROC_CPU_LH_MASK
        jrst    proc_select_cpu_store
proc_select_cpu_decay:
        camg    1,10
        jrst    proc_select_cpu_zero
        sub     1,10
        jrst    proc_select_cpu_store
proc_select_cpu_zero:
        setz    1,
proc_select_cpu_store:
        move    2,2(16)
        tlz     2,01700
        move    3,1
        lsh     3,030
        ior     2,3
        movem   2,2(16)

proc_select_candidate:
        move    1,(16)
        trne    1,PROC_TRANSITION_RH
        jrst    proc_select_next
        move    1,1(16)
        camn    1,[-1]
        jrst    proc_select_candidate_vm_none_v879
        trne    1,0777777
        jrst    proc_select_score
        jrst    proc_select_candidate_flag_v879
proc_select_candidate_vm_none_v879:
        pushj   17,proc_vm_none_kernel_v119
        jumpe   2,proc_select_next
        jrst    proc_select_score
proc_select_candidate_flag_v879:
        move    2,(16)
        trnn    2,0400000
        jrst    proc_select_candidate_check_swap_v879
        hlrz    2,2
        move    2,PROC_FDCTL_OFFSET(2)
        trne    2,PROC_FATAL_CLOSE_BIT
        jrst    proc_select_score
proc_select_candidate_check_swap_v879:
        move    1,proc_swap_records
        add     1,15
        move    1,(1)
        jumpe   1,proc_select_next
        skipn   proc_swap_pressure_ticks
        jrst    proc_select_candidate_retry_v1507
        jrst    proc_select_next
proc_select_candidate_retry_v1507:
        ; Each nonresident owner has its own retry epoch in its already
        ; allocated u-area. Never suppress unrelated swapped processes.
        move    2,(16)
        trnn    2,0400000
        jrst    proc_select_score
        hlrz    2,2
        jumpe   2,proc_select_score
        move    4,2
        move    2,PROC_FINALIZE_OFFSET(2)
        tlnn    2,PROC_SWAP_RETRY_LH
        jrst    proc_select_score
        hrrz    3,proc_timer_clock
        sub     3,2
        andi    3,PROC_TIMER_CLOCK_MASK
        caige   3,PROC_SWAP_RETRY_TICKS
        jrst    proc_select_next
        movsi   3,PROC_SWAP_RETRY_LH
        andcam  3,PROC_FINALIZE_OFFSET(4)
        jrst    proc_select_score

proc_select_score:
        ; priority = biased nice + recent CPU
        hlrz    1,2(16)
        andi    1,PROC_NICE_LH_MASK
        move    2,2(16)
        lsh     2,-030
        andi    2,PROC_CPU_LH_MASK
        add     1,2


        ; Cyclic rank is modulo 256; rank zero sorts after all others.
        move    2,15
        sub     2,14
        andi    2,0377
        jumpn   2,proc_select_rank_locality_v1256
        movei   2,0400
proc_select_rank_locality_v1256:
        ; Equal-priority dispatch should not exchange a disk image while
        ; an eligible resident process can run. A disk candidate ranks
        ; behind all resident candidates within the same priority only;
        ; a strictly better-priority swapped process still wins. This
        ; adds no per-process state, and eventual CPU aging still gives
        ; the nonresident job a turn. Fatal-close executive continuations
        ; with VM=0 are not ordinary disk candidates.
        move    3,1(16)
        trne    3,0777777
        jrst    proc_select_compare
        move    3,(16)
        ; v1257: only a real stable u-area can own the fatal-close
        ; control word. A malformed disk candidate must not read the
        ; unrelated low-memory word at PROC_FDCTL_OFFSET.
        trnn    3,0400000
        jrst    proc_select_rank_disk_v1257
        hlrz    3,3
        jumpe   3,proc_select_rank_disk_v1257
        move    3,PROC_FDCTL_OFFSET(3)
        trne    3,PROC_FATAL_CLOSE_BIT
        jrst    proc_select_compare
proc_select_rank_disk_v1257:
        addi    2,0400
proc_select_compare:
        jumpe   11,proc_select_better
        camge   1,12
        jrst    proc_select_better
        came    1,12
        jrst    proc_select_next
        caml    2,13
        jrst    proc_select_next
proc_select_better:
        move    11,15
        move    12,1
        move    13,2
proc_select_next:
        hrrz    15,2(16)
        jrst    proc_select_runq

        .globl  proc_select_done          ; v850 native dispatch trace
        .globl  proc_select_return_best
        .globl  proc_select_none
proc_select_done:
        jumpe   11,proc_select_none
        movem   11,proc_sched_cursor
        move    16,11
        lsh     16,1
        add     16,11
        add     16,proc_table
        move    1,1(16)
        camn    1,[-1]
        jrst    proc_select_done_vm_none_v879
        trne    1,0777777
        jrst    proc_select_return_best
        jrst    proc_select_done_flag_v879
proc_select_done_vm_none_v879:
        pushj   17,proc_vm_none_kernel_v119
        jumpe   2,proc_select_none
        jrst    proc_select_return_best
proc_select_done_flag_v879:
        move    2,(16)
        trnn    2,0400000
        jrst    proc_select_done_swap_v879
        hlrz    2,2
        move    2,PROC_FDCTL_OFFSET(2)
        trne    2,PROC_FATAL_CLOSE_BIT
        jrst    proc_select_return_best
proc_select_done_swap_v879:
        movei   1,0400
        iorm    1,proc_sched_cursor
        jrst    proc_select_none

/* Only a stable, explicitly held private executive continuation may
 * run with VM_NONE. AC16=descriptor; return AC2 nonzero on admission.
 * Preserve AC1 (ready-once slot) and the scheduler's AC10..AC16 tuple. */
proc_vm_none_kernel_v119:
        move    2,(16)
        trnn    2,0400000
        jrst    proc_vm_none_bad_v119
        hlrz    2,2
        jumpe   2,proc_vm_none_bad_v119
        move    3,PROC_FDCTL_OFFSET(2)
        trnn    3,PROC_FATAL_CLOSE_BIT+PROC_USER_MAP_BIT
        jrst    proc_vm_none_bad_v119
        skipn   3,CTX_PC(2)
        jrst    proc_vm_none_bad_v119
        tlne    3,010000               ; never resume user code without VM
        jrst    proc_vm_none_bad_v119
        popj    17,
proc_vm_none_bad_v119:
        setz    2,
        popj    17,

proc_select_return_best:
        move    1,11
        jrst    proc_select_restore
proc_select_return_slot:
        move    1,15
        jrst    proc_select_restore
proc_select_none:
        setz    1,
proc_select_restore:
        movei   0,10
        hrli    0,-6(17)
        blt     0,16
        sub     17,kconst_7_7
        popj    17,

/**
 * @brief Reparent children of an exiting process.
 *
 * INIT (slot 1) becomes the new parent when live.  Otherwise orphan zombies
 * are reaped immediately and other children become parentless.  The scan is
 * deliberately linear over the compact three-word process table.
 */
proc_adopt_children_pdp6:
        push    17,10
        push    17,11
        push    17,12
        push    17,13
        move    10,1                   ; old parent
        setz    11,                    ; new parent
        ; Slot 1 cannot adopt its own children.  Keep the INIT lookup
        ; on the non-INIT path without a second unconditional branch.
        cain    10,1
        jrst    proc_adopt_scan_start
proc_adopt_check_init:
        movei   1,1                    ; candidate adoptive INIT
        pushj   17,proc_parent_waitable_v1768
        jumpe   1,proc_adopt_scan_start
        movei   11,1
proc_adopt_scan_start:
        movei   12,1
        move    13,proc_table
        addi    13,PROC_WORDS
proc_adopt_scan:
        caml    12,proc_high_slot
        jrst    proc_adopt_done
        camn    12,10
        jrst    proc_adopt_next
        move    1,2(13)
        lsh     1,-041                 ; state
        jumpe   1,proc_adopt_next
        move    2,(13)
        lsh     2,-010
        andi    2,0377                 ; parent
        came    2,10
        jrst    proc_adopt_next
        jumpn   11,proc_adopt_reparent
        caie    1,4                    ; orphan zombie: reap now
        jrst    proc_adopt_reparent
        setzm   (13)
        setom   1(13)
        setzm   2(13)
        jrst    proc_adopt_next
proc_adopt_reparent:
        move    2,(13)
        and     2,[-0177401]
        move    3,11
        andi    3,0377
        lsh     3,010
        ior     2,3
        movem   2,(13)
        jumpe   11,proc_adopt_next
        caie    1,4
        jrst    proc_adopt_next
        move    1,11
        pushj   17,proc_notify_parent
proc_adopt_next:
        addi    13,PROC_WORDS
        aoja    12,proc_adopt_scan
proc_adopt_done:
        pop     17,13
        pop     17,12
        pop     17,11
        pop     17,10
        jrst    proc_trim_high

; int proc_parent_waitable_v1768(unsigned int slot)
; The same parent eligibility rule is used for adoption and for
; publishing a new zombie after its parent has entered deferred EXIT.
; Return AC1=1 only for an owner that can eventually execute WAIT.
; Uses scratch AC2/AC3, no stack and no additional resident state.
proc_parent_waitable_v1768:
        jumpe   1,kret_zero
        caml    1,proc_high_slot
        jrst    kret_zero
        move    2,1
        lsh     2,1
        add     2,1
        add     2,proc_table
        move    3,2(2)
        lsh     3,-041                 ; numeric scheduler state
        caie    3,2                    ; RUN
        jrst    proc_parent_check_sleep_v1768
        jrst    proc_parent_state_ok_v1768
proc_parent_check_sleep_v1768:
        caie    3,3                    ; SLEEP
        jrst    proc_parent_check_stop_v1768
        jrst    proc_parent_state_ok_v1768
proc_parent_check_stop_v1768:
        caie    3,6                    ; STOP
        jrst    kret_zero
proc_parent_state_ok_v1768:
        move    3,(2)                  ; parent metadata
        trne    3,PROC_TRANSITION_RH
        jrst    kret_zero
        trnn    3,0400000              ; resident u-area flag
        jrst    kret_zero
        hlrz    3,3
        jumpe   3,kret_zero
        move    3,PROC_FDCTL_OFFSET(3)
        trne    3,PROC_FATAL_CLOSE_BIT
        jrst    kret_zero
        jrst    kret_one

/**
 * @brief Release heavy process resources and publish FREE or ZOMB state.
 *
 * AC1 is the slot and AC2 the exit status.  Persistent teardown state stays in
 * AC10..AC16 across helper calls instead of KCC's seven-word local frame.
 */
proc_finish_slot:
        setz    5,                      ; foreign finish: enforce context guard
        jrst    proc_finish_common_v932
        .globl  proc_finish_slot_owner_v932
proc_finish_slot_owner_v932:
        movei   5,1                    ; owner EXIT after slot zeroing
proc_finish_common_v932:
        add     17,kconst_7_7
        movei   0,-6(17)
        hrli    0,10
        blt     0,(17)
        move    10,1                   ; slot
        move    11,2                   ; status
        move    12,1
        lsh     12,1
        add     12,10
        add     12,proc_table           ; descriptor
        ; Check before HUP, TTY or VM teardown, including FINALIZE retry.
        move    1,(12)
        trnn    1,0400000
        jrst    proc_finish_stack_ok_v1937
        hlrz    1,1
        pushj   17,proc_exec_stack_busy_v1937
        jumpn   1,proc_finish_fail
proc_finish_stack_ok_v1937:
        ; Last-chance teardown invariant: the target must own a stable
        ; u-area and have no live FILE entries. Some fatal exits bypass
        ; syscall-level closes (e.g. unrecoverable EXEC and APR faults).
        ; Do not discard those descriptors with the u-area. This check
        ; uses only existing process memory, before any destructive step.
        move    1,(12)
        trnn    1,PROC_TRANSITION_RH
        jrst    proc_finish_new_v881
        ; Only explicitly marked EXIT finalization may resume under
        ; TRANSITION. PREVM is separate from the committed post-VM mark;
        ; ordinary swapping and private-kernel wait stacks remain excluded.
        trnn    1,0400000
        jrst    proc_finish_fail
        hlrz    3,1
        jumpe   3,proc_finish_fail
        move    4,PROC_FINALIZE_OFFSET(3)
        tlnn    4,PROC_FINALIZE_MARK_LH
        jrst    proc_finish_fail
        ; DISCARD is an unpublished RUN rollback, not an EXIT owner.
        ; A foreign fatal finalizer must never convert it to ZOMB or
        ; adopt its children. The reaper dispatches DISCARD separately.
        tlne    4,0200000             ; PROC_FINALIZE_DISCARD_LH
        jrst    proc_finish_fail
        jrst    proc_finish_check_vm_v881
proc_finish_check_vm_v881:
        move    4,1(12)
        camn    4,[-1]
        jrst    proc_finish_resume_v881
        ; A failed VM free is retryable only for the exact PREVM owner.
        move    4,PROC_FINALIZE_OFFSET(3)
        tlne    4,PROC_FINALIZE_PREVM_LH
        jrst    proc_finish_resume_v881
        jrst    proc_finish_fail
proc_finish_resume_v881:
        hrrz    11,PROC_FINALIZE_OFFSET(3) ; saved exit status
        jrst    proc_finish_ids
proc_finish_new_v881:
        ; Every private wait class (EVENT, CHILD or INTR) preserves a live
        ; executive stack. A foreign finalizer must not reclaim it.
        ; Self-exit is different: it runs on and unwinds its own stack.
        jumpn   5,proc_finish_new_self_v920
        camn    10,proc_current_slot
        jrst    proc_finish_new_self_v920
        move    1,2(12)
        tlne    1,PROC_WAIT_LH_MASK
        jrst    proc_finish_fail
        ; Wakeup clears WAIT_CHILD before the saved executive stack
        ; resumes. A foreign finalizer must also reject that handoff.
        hlrz    1,(12)
        move    1,CTX_PC(1)
        tlnn    1,010000               ; saved return must be user mode
        jrst    proc_finish_fail
proc_finish_new_self_v920:
        move    1,(12)
        trnn    1,0400000               ; PROC_F_UAREA
        jrst    proc_finish_fail
        hlrz    3,1
        jumpe   3,proc_finish_fail
        move    4,PROC_FINALIZE_OFFSET(3)
        tlne    4,PROC_FINALIZE_MARK_LH
        jrst    proc_finish_fail      ; marker requires TRANSITION+VM_NONE
        addi    3,PROC_FILE_TABLE_OFFSET
        movei   4,020                   ; FILE_NFILE
proc_finish_fd_check_v869:
        skipn   (3)
        jrst    proc_finish_fd_next_v869
        jrst    proc_finish_fail
proc_finish_fd_next_v869:
        addi    3,2
        sojg    4,proc_finish_fd_check_v869
        ; Exclude this target from the scheduler during possibly sleeping
        ; session HUPs, but preserve its RT lease until VM release commits.
        movei   1,PROC_TRANSITION_RH
        iorb    1,(12)
proc_finish_ids:
        move    1,(12)
        lsh     1,-010
        andi    1,0377
        move    13,1                   ; parent
        hrrz    14,(12)
        andi    14,0377                ; pgrp
        hlrz    1,(12)
        move    15,PROC_FDCTL_OFFSET(1)
        move    16,15
        lsh     16,-3
        andi    16,0177777             ; zombie scope
        move    4,PROC_FINALIZE_OFFSET(1)
        tlnn    4,PROC_FINALIZE_MARK_LH
        jrst    proc_finish_hup_new_v997
        ; Existing post-VM retry cannot execute HUP or VM again.
        tlne    4,PROC_FINALIZE_PREVM_LH
        jrst    proc_finish_vm_retry_v997
        jrst    proc_finish_uarea_retry_v881
proc_finish_hup_new_v997:
        move    1,10
        move    2,15
        pushj   17,proc_session_teardown
        jumpn   1,proc_finish_hup_fail_v876

proc_finish_vm_retry_v997:
        ; Retire an otherwise orphaned TTY input buffer *before* VM
        ; destruction. A non-leader can be the final session member;
        ; its pinned line must keep this slot as the retry owner.
        ; PREVM retry rechecks the session, so no new stage is needed.
        move    1,16
        andi    1,0377
        move    2,10
        pushj   17,proc_tty_release_session
        jumpn   1,proc_finish_prevm_fail_v1081
        ; This subset is non-sleeping: MEMFS direct XIP dispatch,
        ; validated MM extent deletion, and swap backing bitmap detach.
        move    1,12
        move    2,10
        pushj   17,vm_space_destroy
        jumpe   1,proc_finish_vm_done
proc_finish_prevm_fail_v1081:
        ; TTY ownership and VM extent share the same pre-VM retry
        ; stage: neither has been permanently discarded on failure.
        ; Never expose a possibly partially released VM to userspace.
        hlrz    3,(12)
        movsi   4,PROC_FINALIZE_MARK_LH+PROC_FINALIZE_PREVM_LH
        hrr     4,11
        ; Preserve the PURE terminal escrow payload across PREVM
        ; rearming. Malformed payloads stay visible to the rejecting
        ; terminal leaf; do not normalize them into fresh discovery.
        hllz    5,PROC_FINALIZE_OFFSET(3)
        tlz     5,0740000              ; discard lifecycle bits, not identity
        ior     4,5
        pushj   17,proc_finish_mark_pending_v892
        jrst    proc_finish_fail
proc_finish_vm_done:
        ; Clear the PREVM stage before the existing post-VM MM finalizer.
        hlrz    3,(12)
        setzm   PROC_FINALIZE_OFFSET(3)
        ; An unsuccessful HUP, TTY release or VM destroy retains RT.
        camn    10,proc_rt_owner
        setzm   proc_rt_owner
proc_finish_uarea_retry_v881:
        hlrz    3,(12)
        move    4,PROC_CRED_OFFSET(3)
        jumpl   4,proc_finish_scope_v152
proc_finish_scope_ready_v152:
        move    1,10
        move    2,12
        pushj   17,proc_uarea_release
        jumpn   1,proc_finish_defer_uarea_v881
        move    1,10
        pushj   17,proc_runq_remove
        move    1,10
        pushj   17,proc_adopt_children_pdp6

        jumpn   13,proc_finish_check_parent_v1768
proc_finish_orphan_free_v1768:
        setzm   (12)
        setom   1(12)
        setzm   2(12)
        pushj   17,proc_trim_high
        setz    1,
        jrst    proc_finish_restore
proc_finish_scope_v152:
        move    1,10
        pushj   17,proc_scope_drain_v152
        jumpn   1,proc_finish_defer_uarea_v881
        jrst    proc_finish_scope_ready_v152
proc_finish_check_parent_v1768:
        ; Parent identity remains only a slot number while a pending
        ; EXIT retains its u-area. Never publish a zombie under a
        ; nonreturning parent that can no longer execute WAIT.
        move    1,13
        pushj   17,proc_parent_waitable_v1768
        jumpn   1,proc_finish_zombie
        ; A scoped parent may be in terminal or swap transition, but its
        ; stable slot cannot be released before its direct children.
        ; Keep the zombie linked for its finalizer (or later WAIT).
        move    1,13
        caml    1,proc_high_slot
        jrst    proc_finish_default_adopt_v152
        pushj   17,proc_slot_ptr
        move    2,(1)
        trnn    2,0400000
        jrst    proc_finish_default_adopt_v152
        hlrz    2,2
        jumpe   2,proc_finish_default_adopt_v152
        skipge  PROC_CRED_OFFSET(2)
        jrst    proc_finish_zombie
proc_finish_default_adopt_v152:
        ; Match orphan adoption: a healthy INIT inherits the zombie.
        ; If INIT too is exiting, reclaim this already-free child's
        ; slot rather than retaining an unreachable WAIT record.
        movei   1,1
        pushj   17,proc_parent_waitable_v1768
        jumpe   1,proc_finish_orphan_free_v1768
        movei   13,1
proc_finish_zombie:
        move    1,14
        move    2,13
        lsh     2,010
        ior     1,2
        hrl     1,11
        movem   1,(12)
        move    1,16
        tlo     1,024                  ; PROC_SCHED_DEFAULT
        tlz     1,0700000
        tlo     1,0400000              ; PROC_ZOMB
        movem   1,2(12)
        move    1,13
        pushj   17,proc_notify_parent
        setz    1,
        jrst    proc_finish_restore
proc_finish_hup_fail_v876:
        movni   1,PROC_TRANSITION_RH+1
        andb    1,(12)                 ; re-enable scheduling after HUP error
        jrst    proc_finish_fail
proc_finish_defer_uarea_v881:
        ; VM has been destroyed. Do not discard identity or spin with
        ; scheduler PI6 masked on slot 0. Preserve status in the dead
        ; u-area's previously unused word 067, retaining transition
        ; and not changing any session/domain control bits.
        hlrz    3,(12)
        movsi   4,PROC_FINALIZE_MARK_LH
        hrr     4,11
        pushj   17,proc_finish_mark_pending_v892
        ; VM teardown has committed and the private fatal-FILE close
        ; continuation is already gone. The remaining owner is the
        ; pinned u-area, not a FILE provider. Drop the stale fatal-close
        ; stage bit; TRANSITION+VM_NONE+FINALIZE still quarantines the
        ; slot until the real MM provider accepts its release.
        movei   5,PROC_FATAL_CLOSE_BIT
        andcam  5,PROC_FDCTL_OFFSET(3)
        jrst    proc_finish_fail

/** Register a post-VM cleanup owner without additional resident state.
 * AC3 is the owned u-area and AC4 the complete terminal marker.  Both
 * finalized EXIT and unpublished RUN rollback use the same retry clock.
 * A second failure preserves backoff rather than resetting it. The
 * FINALIZE marker may precede the first failure (owner-stack EXIT), so
 * use a distinct armed bit within that same u-area word.
 */
proc_finish_mark_pending_v892:
        move    5,PROC_FINALIZE_OFFSET(3)
        tlnn    5,PROC_FINALIZE_MARK_LH
        jrst    proc_finish_new_pending_v1098
        ; Owner EXIT prepublishes FINALIZE+PREVM before its first VM
        ; refusal. A second slot may already have the shared pending
        ; bit set, so FINALIZE+global-pending does NOT prove this owner
        ; has failed before. Arm each owner on its own first failure.
        tlnn    5,PROC_FINISH_ARMED_LH_V1763
        jrst    proc_finish_new_pending_v1098
        move    5,proc_finish_last_tick_v881
        tlne    5,0400000
        jrst    proc_finish_rearm_v885
proc_finish_new_pending_v1098:
        ; A new pending owner resets global backoff so a permanent
        ; failure in another slot cannot delay its first cleanup.
        move    5,proc_timer_clock
        andi    5,0377777             ; 17-bit APR clock epoch
        hrli    5,020               ; first retry after 16 ticks
        movem   5,proc_finish_last_tick_v881
proc_finish_rearm_v885:
        tlo     4,PROC_FINISH_ARMED_LH_V1763
        movem   4,PROC_FINALIZE_OFFSET(3)
        movsi   5,0400000
        iorm    5,proc_finish_last_tick_v881 ; pending; no extra RAM word
        popj    17,

; v1902 PURE slot-0 reconciliation shares the existing post-VM
; backoff clock and the non-FINALIZE swap-retry bit in u-area 067.
; AC1 = checked stable u-area address, NOT a process-table slot.
; The MRES caller alone verifies TRANSITION, PACKED and exact MM
; ownership before arming. No resident timer or process field.
        .globl  proc_pure_recover_arm_v1902
proc_pure_recover_arm_v1902:
        move    3,1
        movsi   4,PROC_SWAP_RETRY_LH
        pushj   17,proc_finish_mark_pending_v892
        setz    1,
        popj    17,
proc_finish_fail:
        seto    1,
proc_finish_restore:
        movei   0,10
        hrli    0,-6(17)
        blt     0,16
        sub     17,kconst_7_7
        popj    17,

/**
 * @brief Retry marked non-sleeping teardown from the idle stack.
 *
 * No allocation or scheduler-private process stack is needed. Eligible
 * owners are tagged post-VM/PREVM finalizers or unpublished SIDL slots
 * whose TTY/VM release was rejected. Checked canonical TTY/MM release,
 * VM/XIP unpin and backing detach must remain allocation-free and
 * non-sleeping. Ordinary swapping and session/HUP teardown are excluded:
 * never add a device wait or a private-stack sleeper to this PI6-masked
 * service. It runs only when qualified APR clock ticks are available.
 */
proc_finish_service_v881:
        push    17,10
        push    17,11
        setz    11,                    ; any completion this tick?
        movei   10,1
proc_finish_service_scan_v881:
        caml    10,proc_high_slot
        jrst    proc_finish_service_done_v881
        move    2,10
        lsh     2,1
        add     2,10
        add     2,proc_table
        move    3,(2)
        trnn    3,PROC_TRANSITION_RH
        jrst    proc_finish_service_next_v881
        ; An unpublished RUN may fail VM destruction before it acquires
        ; a stable u-area. Only SIDL may interpret scheduler RH bit 1
        ; as its discard retry marker. For a live slot the same bits
        ; contain the run-queue successor (e.g. slot 2); examining the
        ; marker first would skip a genuine FINALIZE+PREVM retry.
        move    4,2(2)
        hlrz    5,4
        andi    5,PROC_STATE_LH_MASK
        caie    5,0100000             ; PROC_SIDL
        jrst    proc_finish_service_post_vm_v894
        trnn    4,02                   ; SIDL-only DISCARD_VM marker
        jrst    proc_finish_service_post_vm_v894
        move    1,10
        pushj   17,proc_slot_discard
        jrst    proc_finish_service_result_v892
proc_finish_service_post_vm_v894:
        trnn    3,0400000
        jrst    proc_finish_service_next_v881
        move    4,1(2)
        camn    4,[-1]
        jrst    proc_finish_service_check_v881
        ; Non-NONE VM can retry only with an explicit PREVM marker.
        hlrz    5,3
        ; Both paths check before dereferencing FINALIZE. The old
        ; zero-base PREVM branch already avoided the read, but SKIP
        ; could clear the shared pending bit despite an invalid owner.
        jumpe   5,proc_finish_service_failed_v1102
        move    4,PROC_FINALIZE_OFFSET(5)
        tlnn    4,PROC_FINALIZE_PREVM_LH
        jrst    proc_finish_pure_recover_v1902
        jrst    proc_finish_service_check_v881
proc_finish_pure_recover_v1902:
        ; The bit32 tag is a PURE recovery marker ONLY when the
        ; original FINALIZE bit is absent and TRANSITION is held.
        ; Never reinterpret a genuine PREVM finalizer as recovery.
        tlnn    4,PROC_SWAP_RETRY_LH
        jrst    proc_finish_service_next_v881
        tlne    4,PROC_FINALIZE_MARK_LH
        jrst    proc_finish_service_next_v881
        ; The already-installed service trampoline is reused with
        ; an explicit recovery command; the scheduler cursor is NOT
        ; overwritten. Default DISK/disabled trampoline is harmless.
        move    1,10
        iori    1,0400000
        pushj   17,proc_swap_service_one
        jrst    proc_finish_service_result_v892
proc_finish_service_check_v881:
        hlrz    3,3
        ; The u-area flag alone does not prove a valid base. A corrupt
        ; zero base must neither read FINALIZE at low memory nor clear
        ; the shared pending bit as if this owner had been released.
        jumpe   3,proc_finish_service_failed_v1102
        move    4,PROC_FINALIZE_OFFSET(3)
        tlnn    4,PROC_FINALIZE_MARK_LH
        jrst    proc_finish_service_next_v881
        ; Unpublished RUN children must be discarded, not published as
        ; zombies or sent through process EXIT/session teardown.
        tlne    4,0200000               ; PROC_FINALIZE_DISCARD_LH
        jrst    proc_finish_service_discard_v892
        move    1,10
        setz    2,                     ; status comes from saved u-area
        pushj   17,proc_finish_slot
        jrst    proc_finish_service_result_v892
proc_finish_service_discard_v892:
        move    1,10
        pushj   17,proc_slot_discard
proc_finish_service_result_v892:
        jumpn   1,proc_finish_service_failed_v1102
        movei   4,1
        ior     11,4                  ; bit 0: a release committed
        setom   proc_sched_kick       ; notify an awakened WAIT parent
        jrst    proc_finish_service_next_v881
proc_finish_service_failed_v1102:
        movei   4,2
        ior     11,4                  ; bit 1: at least one retry owner
proc_finish_service_next_v881:
        aoja    10,proc_finish_service_scan_v881
proc_finish_service_done_v881:
        ; Keep the shared pending bit set THROUGH the retry scan.
        ; mark_pending must see the current backoff, rather than mistake
        ; the temporarily cleared bit for an unarmed EXIT prepublication.
        ; Clear the entire retry delay only if no owner rejected this
        ; scan; an eventual new owner will arm its own fresh epoch.
        trne    11,2
        jrst    proc_finish_service_pending_v1102
        hrrzs   proc_finish_last_tick_v881
proc_finish_service_pending_v1102:
        andi    11,1                  ; retain historical completion ABI
        move    1,11
        jumpe   1,proc_finish_service_return_v881
        pushj   17,proc_has_live_user
        jumpn   1,proc_finish_service_not_last_v881
        movei   11,1                  ; last user now fully released
        jrst    proc_finish_service_return_v881
proc_finish_service_not_last_v881:
        setz    11,
proc_finish_service_return_v881:
        move    1,11
        pop     17,11
        pop     17,10
        popj    17,

/**
 * @brief Discard an uncommitted RUN slot without publishing a zombie.
 *
 * This is distinct from process exit: there is no session-leader HUP or
 * child adoption. AC10 holds the descriptor, AC11 the slot across MM and
 * terminal cleanup. The PDP-6 variant also keeps pre/post-VM failures
 * retryable; no ordinary process may be published during rollback.
 */
proc_slot_discard:
        push    17,10
        push    17,11
        move    11,1
        move    10,1
        lsh     10,1
        add     10,11
        add     10,proc_table
        move    1,(10)
        trnn    1,0400000
        jrst    proc_discard_stack_ok_v1937
        hlrz    1,1
        pushj   17,proc_exec_stack_busy_v1937
        jumpn   1,proc_discard_fail
proc_discard_stack_ok_v1937:
        ; A failed pre-VM rollback may have no u-area at all. Its
        ; SIDL scheduler RH marker is not a run-queue link and survives
        ; until VM destruction actually succeeds.
        move    3,2(10)
        trnn    3,02                   ; PROC_SIDL_DISCARD_VM_RH
        jrst    proc_discard_check_post_vm_v894
        hlrz    4,3
        andi    4,PROC_STATE_LH_MASK
        caie    4,0100000             ; only unpublished RUN children
        jrst    proc_discard_fail
        move    3,(10)
        trnn    3,PROC_TRANSITION_RH
        jrst    proc_discard_fail
        jrst    proc_discard_vm_retry_v894
proc_discard_check_post_vm_v894:
        ; A failed u-area MM free after successful VM destruction is a
        ; committed rollback. Only the tagged, VM_NONE state may resume.
        move    3,(10)
        trnn    3,PROC_TRANSITION_RH
        jrst    proc_discard_new_v892
        trnn    3,0400000               ; stable u-area still owned
        jrst    proc_discard_fail
        hlrz    4,3
        jumpe   4,proc_discard_fail
        move    3,1(10)
        camn    3,[-1]
        jrst    proc_discard_check_marker_v892
        jrst    proc_discard_fail
proc_discard_check_marker_v892:
        move    3,PROC_FINALIZE_OFFSET(4)
        and     3,[0600000,,0]         ; FINALIZE and DISCARD marks
        came    3,[0600000,,0]
        jrst    proc_discard_fail
        jrst    proc_discard_retry_uarea_v892
proc_discard_new_v892:
        move    1,2(10)
        tlne    1,PROC_STATE_LH_MASK
        jrst    proc_discard_live
        jrst    proc_discard_ok
proc_discard_live:
        movei   1,PROC_TRANSITION_RH
        iorb    1,(10)
proc_discard_vm_retry_v894:
        ; v1085: an unpublished RUN child may be the last member of
        ; its inherited session. Retire a canonical TTY line before
        ; destroying its VM/u-area, exactly as normal finalization does.
        ; An MM refusal must retain this slot as the SIDL retry owner.
        move    1,10
        pushj   17,proc_scope_id
        andi    1,0377
        move    2,11
        pushj   17,proc_tty_release_session
        jumpn   1,proc_discard_prevm_fail_v1085
        move    1,10
        move    2,11
        pushj   17,vm_space_destroy
        jumpe   1,proc_discard_vm_done
proc_discard_prevm_fail_v1085:
        ; The VM is not committed as destroyed. Keep its process slot,
        ; any TTY/u-area and backing ownership intact. Reuse the existing
        ; one-word deferred retry clock even when no u-area exists.
        movei   4,02
        tdne    4,2(10)
        jrst    proc_discard_vm_rearm_v894
        iorm    4,2(10)
        ; A newly refused SIDL rollback must start its first delay
        ; at the current clock, not at a previous owner's old epoch.
        ; Otherwise a stale epoch can make the first retry immediate.
        move    5,proc_timer_clock
        andi    5,PROC_TIMER_CLOCK_MASK
        hrli    5,020
        movem   5,proc_finish_last_tick_v881
proc_discard_vm_rearm_v894:
        movsi   5,0400000
        iorm    5,proc_finish_last_tick_v881
        jrst    proc_discard_fail
proc_discard_vm_done:
        movei   4,02
        andcam  4,2(10)              ; VM owned no longer; drop retry tag
        camn    11,proc_rt_owner
        setzm   proc_rt_owner
proc_discard_retry_uarea_v892:
        move    1,11
        move    2,10
        pushj   17,proc_uarea_release
        jumpn   1,proc_discard_defer_uarea_v892
        move    1,11
        pushj   17,proc_runq_remove
        setzm   (10)
        setzm   1(10)
        setzm   2(10)
        pushj   17,proc_trim_high
        jrst    proc_discard_ok
proc_discard_defer_uarea_v892:
        ; The u-area still belongs to an unpublished child. Retain it and
        ; schedule slot-0 retries, but never create a zombie/WAIT report.
        hlrz    3,(10)
        movsi   4,0600000               ; FINALIZE | DISCARD
        pushj   17,proc_finish_mark_pending_v892
        jrst    proc_discard_fail
proc_discard_ok:
        setz    1,
        jrst    proc_discard_return
proc_discard_fail:
        seto    1,
proc_discard_return:
        pop     17,11
        pop     17,10
        popj    17,

/**
 * @brief Release one process's stable executive u-area.
 * @param AC1 Process slot.
 * @param AC2 Process descriptor.
 * @return Zero on success/no u-area, -4 on invalid base/type/owner,
 *         or -5 on a pinned extent. A failure retains the u-area owner.
 */
proc_uarea_release:
        hrrz    3,(2)
        trnn    3,0400000              ; PROC_F_UAREA
        jrst    kret_zero
        hlrz    4,(2)
        jumpe   4,proc_uarea_release_invalid_v1097
        push    17,10
        move    10,2
        push    17,1                   ; preserve slot through stack check
        move    1,4
        pushj   17,proc_exec_stack_busy_v1937
        move    5,1
        pop     17,1
        jumpe   5,proc_uarea_stack_ok_v1937
        move    1,5
        jrst    proc_uarea_release_fail
proc_uarea_stack_ok_v1937:
        addi    1,01000                ; PROC_UAREA_MM_OWNER_BASE
        move    3,1                    ; owner
        move    1,4                    ; base
        movei   2,3                    ; MM_TYPE_KERNEL_DYNAMIC
        pushj   17,mm_free
        jumpn   1,proc_uarea_release_fail
        hrrz    1,(10)                 ; clear u-area flag and LH base together
        andi    1,0377777              ; clear PROC_F_UAREA in RH
        movem   1,(10)
        pop     17,10
        jrst    kret_zero
proc_uarea_release_fail:
        pop     17,10
        ; Preserve the real MM_ERR_INVAL (-4) or MM_ERR_BUSY (-5).
        ; Both keep descriptor base/flag and exact retry owner untouched.
        popj    17,
proc_uarea_release_invalid_v1097:
        movni   1,4
        popj    17,

/**
 * @brief Release TTY ownership when the final process in a session exits.
 * @param AC1 Session id.
 * @param AC2 Slot which is leaving the session.
 *
 * The existing compact process-table scanner determines whether another
 * member remains.  Only when the session becomes empty do we scan the 21 TTY
 * records, discard any cooked line buffer, and preserve only output routing.
 */
proc_tty_release_session:
        push    17,10
        push    17,11
        move    10,1
        jumpe   10,proc_tty_release_done
        move    3,2
        move    1,10
        setz    2,
        pushj   17,proc_tty_session_has
        jumpn   1,proc_tty_release_done
        setz    11,
proc_tty_release_loop:
        cail    11,025
        jrst    proc_tty_release_done
        move    1,proc_tty_records(11)
        andi    1,0377
        came    1,10
        jrst    proc_tty_release_next
        move    1,11
        pushj   17,proc_tty_line_try_reset_v897
        ; A pinned/misowned line must keep both its TTY session and
        ; the process finalizer that can retry releasing that session.
        jumpn   1,proc_tty_release_fail_v1081
        movsi   1,0174000
        andb    1,proc_tty_records(11)
proc_tty_release_next:
        aoja    11,proc_tty_release_loop
proc_tty_release_done:
        setz    1,
proc_tty_release_return_v1081:
        pop     17,11
        pop     17,10
        popj    17,
proc_tty_release_fail_v1081:
        seto    1,
        jrst    proc_tty_release_return_v1081

; Remove only trailing FREE descriptors; interior holes remain reusable.
proc_trim_high:
        move    1,proc_high_slot
proc_trim_high_loop:
        caig    1,1
        popj    17,
        subi    1,1
        move    2,1
        lsh     2,1
        add     2,1
        add     2,proc_table
        move    3,2(2)
        tlne    3,PROC_STATE_LH_MASK
        popj    17,
        movem   1,proc_high_slot
        jrst    proc_trim_high_loop

/**
 * @brief Convert a process slot to its three-word descriptor address.
 * @param AC1 Process slot.
 * @return AC1 Descriptor address; AC2 clobbered.
 */
proc_slot_ptr:
        move    2,1
        lsh     1,1
        add     1,2                    ; 3 * slot
        add     1,proc_table
        popj    17,

/**
 * @brief Publish intrusive runqueue changes atomically against nested PI.
 *
 * The queue version changes with every successful insertion/removal.
 * An interrupted traversal must restart before using a stale link.
 * Only the constant-length validation/publication window disables PI;
 * no traversal or call is allowed in that window. All device levels,
 * including PI3, are available during traversal. Restore the caller's
 * global gate without rewriting the individual PI enables.
 * AC1..AC4 preserved; AC0/5/6/7 scratch.
 */
proc_runq_add:
        move    7,proc_runq_version_v345
        move    5,1
        imuli   5,3
        add     5,proc_table
        hlrz    0,2(5)
        andi    0,PROC_STATE_LH_MASK
        caie    0,PROC_STATE_RUN
        popj    17,
        hrrz    6,proc_runq_head
proc_runq_add_check:
        came    7,proc_runq_version_v345
        jrst    proc_runq_add
        jumpe   6,proc_runq_add_new
        camn    6,1
        jrst    proc_runq_add_present_v345
        ; A stale sched RH may have become a wait address. Never
        ; follow it as a slot after an interrupt changes the queue.
        caml    6,proc_slots
        jrst    proc_runq_add
        imuli   6,3
        add     6,proc_table
        hrrz    6,2(6)
        jrst    proc_runq_add_check
proc_runq_add_present_v345:
        came    7,proc_runq_version_v345
        jrst    proc_runq_add
        popj    17,
proc_runq_add_new:
        coni    0004,0
        cono    0004,000400
        came    7,proc_runq_version_v345
        jrst    proc_runq_add_retry_v345
        hlrz    6,2(5)
        andi    6,PROC_STATE_LH_MASK
        caie    6,PROC_STATE_RUN
        jrst    proc_runq_unlock_v345
        move    7,0                    ; save the PI gate snapshot
        move    0,proc_runq_head
        hrrm    0,2(5)
        movem   1,proc_runq_head
        aos     proc_runq_version_v345
        move    0,7
        jrst    proc_runq_unlock_v345
proc_runq_add_retry_v345:
        trne    0,000200
        cono    0004,000200
        jrst    proc_runq_add

proc_runq_remove:
        push    17,4                   ; ordinary unlink preserves AC1..AC4
        setz    4,
        pushj   17,proc_runq_sleep_v348
        pop     17,4
        popj    17,

; AC1 slot, AC4 SLEEP/class,,event (or zero for ordinary unlink).
; CHILD has zero RH. Timer request uses private LH bit 400000, RH ticks,
; and LH bit 040000 for a user timer. Neither private bit is published.
; AC5=1 for committed sleep, zero for no change. AC1..AC4 preserved
; except timer mode, which also uses AC2/AC3 and replaces AC4's request.
; All traversals stay interruptible; no event or pending-bit test outside
; this transaction can authorize publishing SLEEP.
proc_runq_sleep_v348:
        move    7,proc_runq_version_v345
        movei   6,proc_runq_head       ; address of link to inspect
proc_runq_remove_scan:
        came    7,proc_runq_version_v345
        jrst    proc_runq_sleep_v348
        hrrz    5,(6)
        jumpe   5,proc_runq_remove_absent_v345
        caml    5,proc_slots
        jrst    proc_runq_sleep_v348
        camn    5,1
        jrst    proc_runq_remove_found
        imuli   5,3
        add     5,proc_table
        movei   6,2(5)
        jrst    proc_runq_remove_scan
proc_runq_remove_absent_v345:
        came    7,proc_runq_version_v345
        jrst    proc_runq_sleep_v348
        setz    5,
        popj    17,
proc_runq_remove_found:
        imuli   5,3
        add     5,proc_table
        coni    0004,0
        cono    0004,000400
        came    7,proc_runq_version_v345
        jrst    proc_runq_remove_retry_v345
        jumpn   4,proc_runq_sleep_check_v348
        hrrz    7,2(5)
        hrrm    7,(6)                  ; head or predecessor, same operation
proc_runq_commit_v347:
        aos     proc_runq_version_v345
proc_runq_unlock_v345:
        trne    0,000200
        cono    0004,000200
proc_runq_remove_done:
        popj    17,
proc_runq_remove_retry_v345:
        trne    0,000200
        cono    0004,000200
        jrst    proc_runq_sleep_v348

; A current EVENT/INTR waiter must still own its RUN record. Read
; readiness and pending signals under the same gate as dequeue/state.
proc_runq_sleep_check_v348:
        tlne    4,0400000              ; private timer request mode
        jrst    proc_runq_timer_v349
        tlnn    4,PROC_WAIT_EVENT_LH    ; CHILD has no event address
        jrst    proc_runq_sleep_signal_v348
        hrrz    7,4
        skipn   (7)
        jrst    proc_runq_sleep_pending_v348
proc_runq_sleep_cancel_v348:
        setz    5,
        jrst    proc_runq_unlock_v345
proc_runq_sleep_pending_v348:
        tlne    4,040000                ; INTR, not internal EVENT
        jrst    proc_runq_sleep_signal_v348
        jrst    proc_runq_sleep_publish_v348
proc_runq_sleep_signal_v348:
        move    7,file_table
        move    7,-2(7)
        tlne    7,0116                  ; ALRM or pending INT/TERM/HUP
        jrst    proc_runq_sleep_cancel_v348
        trne    7,1                     ; fatal PIPE
        jrst    proc_runq_sleep_cancel_v348
proc_runq_sleep_publish_v348:
        hrrz    7,2(5)
        hrrm    7,(6)
        move    7,2(5)
        tlz     7,PROC_STATE_LH_MASK+PROC_WAIT_LH_MASK
        ior     7,4
        hrr     7,4
        movem   7,2(5)
        movei   5,1
        jrst    proc_runq_commit_v347

; Constant-length timer transaction. The clock/frontier are PI6-owned;
; do not allow a tick between computing the deadline and arming it.
proc_runq_timer_v349:
        tlnn    4,040000                ; internal retry sleep ignores signals
        jrst    proc_runq_timer_prepare_v349
        move    7,file_table
        move    7,-2(7)
        tlne    7,016                   ; same mask as proc_sleep_check_v130
        jrst    proc_runq_sleep_cancel_v348
        trne    7,1
        jrst    proc_runq_sleep_cancel_v348
proc_runq_timer_prepare_v349:
        hrrz    2,proc_timer_clock
        andi    2,PROC_TIMER_CLOCK_MASK
        hrrz    3,4                    ; requested delay (original ABI)
        move    7,3
        add     7,2
        andi    7,PROC_TIMER_CLOCK_MASK
        hrr     4,7
        tlz     4,0440000              ; clear both private request bits
        tro     4,PROC_TIMER_TAG_RH
        skipn   7,proc_timer_next
        jrst    proc_runq_timer_frontier_v349
        tlne    7,PROC_TIMER_DUE_LH
        jrst    proc_runq_sleep_publish_v348
        hrrz    7,7
        sub     7,2
        andi    7,PROC_TIMER_CLOCK_MASK
        caml    3,7
        jrst    proc_runq_sleep_publish_v348
proc_runq_timer_frontier_v349:
        hrrz    7,4
        andi    7,PROC_TIMER_CLOCK_MASK
        hrli    7,PROC_TIMER_ACTIVE_LH
        movem   7,proc_timer_next
        jrst    proc_runq_sleep_publish_v348

        .bss
        .globl  proc_runq_version_v345
proc_runq_version_v345:
        .block 1
        .text

/**
 * @brief Return the stable physical u-area base for one slot.
 * @param AC1 Process slot.
 * @return AC1 U-area base; AC2 clobbered.
 */
proc_uarea_slot:
        pushj   17,proc_slot_ptr
        hlrz    1,(1)
        popj    17,

/**
 * @brief Reap or report one matching child for WAIT.
 * @param AC1 Selector: low eight bits are slot/pgrp, bit 0400 selects pgrp.
 * @param AC2 Optional status-word pointer.
 * @param AC3 SYS_WAIT_NOHANG or zero.
 * @return AC1 Child slot, zero for NOHANG, or -1 for error/no children.
 *
 * This is the compact PDP-6 spelling of proc_wait_status().  KCC's version
 * materializes the loop state in a large stack frame even though six stable
 * values fit naturally in callee-saved accumulators.  No policy changes live
 * here: selector validation, STOP/CONT reports, zombie status, and retry after
 * proc_wait_child() preserve the WAIT contract without a second C body.
 */
proc_wait_status:
        add     17,kconst_7_7
        movei   0,-6(17)
        hrli    0,010
        blt     0,0(17)                ; save AC10..AC16
        move    010,1                  ; selector
        move    011,2                  ; statusp
        move    012,3                  ; flags

        tdne    012,[-2]               ; only SYS_WAIT_NOHANG is valid
        jrst    proc_wait_status_error
        tdne    010,[-01000]           ; selector uses only bits 0..8
        jrst    proc_wait_status_error
        move    014,010
        andi    014,0377               ; requested slot/pgrp id
        trnn    010,0400
        jrst    proc_wait_status_valid
        jumpe   014,proc_wait_status_error
proc_wait_status_valid:
        move    013,proc_current_slot  ; parent slot

proc_wait_status_retry:
        setz    7,                     ; have_child
        movei   015,1                  ; slot 0 is the executive
        move    016,proc_table
        addi    016,PROC_WORDS
proc_wait_status_scan:
        caml    015,proc_high_slot
        jrst    proc_wait_status_scan_done

        move    4,2(016)
        move    5,4
        lsh     5,-041                 ; numeric PROC_STATE
        jumpe   5,proc_wait_status_next
        move    6,(016)
        move    1,6
        lsh     1,-010
        andi    1,0377                 ; parent slot
        came    1,013
        jrst    proc_wait_status_next
        trnn    010,0400               ; slot selector or pgrp selector?
        jrst    proc_wait_status_slot
        hrrz    1,6
        andi    1,0377
        came    1,014
        jrst    proc_wait_status_next
        jrst    proc_wait_status_match
proc_wait_status_slot:
        jumpe   014,proc_wait_status_match
        came    014,015
        jrst    proc_wait_status_next

proc_wait_status_match:
        movei   7,1
        caie    5,4                    ; PROC_ZOMB
        jrst    proc_wait_status_report

        ; Zombie: status is EXITED,,exit-status, then free the descriptor.
        jumpe   011,proc_wait_status_reap
        movsi   1,1                    ; SYS_WAIT_EXITED
        hlrz    2,(016)
        ior     1,2
        movem   1,(011)
proc_wait_status_reap:
        setzm   (016)
        setzm   1(016)
        setzm   2(016)
        pushj   17,proc_trim_high
        move    1,015
        jrst    proc_wait_status_return

proc_wait_status_report:
        ; A deferred EXIT or unpublished RUN rollback is not a live
        ; STOP/CONT child. Its u-area remains pinned for MM retry, but
        ; WAIT must not report stale job-control state from that owner.
        trne    6,PROC_TRANSITION_RH
        jrst    proc_wait_status_next
        ; A non-zombie can carry STOP/CONT reports only while its u-area lives.
        trnn    6,0400000              ; PROC_F_UAREA << PROC_FLAGS_SHIFT
        jrst    proc_wait_status_next
        hlrz    2,6                    ; u-area base
        jumpe   2,proc_wait_status_next ; invalid owner: no low-core read
        move    3,PROC_FDCTL_OFFSET(2)
        move    1,3
        lsh     1,-034
        andi    1,3                    ; PROC_WAIT_REPORT
        caie    1,1                    ; STOPPED
        cain    1,2                    ; CONTINUED
        jrst    proc_wait_status_have_report
        jrst    proc_wait_status_next
proc_wait_status_have_report:
        tlz     3,06000                ; clear PROC_REPORT_BITS
        movem   3,PROC_FDCTL_OFFSET(2)
        jumpe   011,proc_wait_status_report_done
        move    3,1
        addi    3,1                    ; report+1 -> wait status kind
        lsh     3,022
        move    4,1
        addi    4,2                    ; report+2 -> status value
        ior     3,4
        movem   3,(011)
proc_wait_status_report_done:
        move    1,015
        jrst    proc_wait_status_return

proc_wait_status_next:
        addi    015,1
        addi    016,PROC_WORDS
        jrst    proc_wait_status_scan

proc_wait_status_scan_done:
        jumpe   7,proc_wait_status_error
        trne    012,1                  ; SYS_WAIT_NOHANG
        jrst    proc_wait_status_nohang
        pushj   17,proc_wait_child
        jumpn   1,proc_wait_status_error
        jrst    proc_wait_status_retry

proc_wait_status_nohang:
        setz    1,
        jrst    proc_wait_status_return
proc_wait_status_error:
        seto    1,
proc_wait_status_return:
        movei   0,010
        hrli    0,-6(17)
        blt     0,016                   ; restore AC10..AC16
        sub     17,kconst_7_7
        popj    17,

/**
 * @brief Terminate the current process after escaping its private kernel stack.
 *
 * EXIT enters by JRST from syscall dispatch. PI is disabled only for the
 * transition to the permanent slot-0 stack. During resource cleanup, mask
 * scheduler PI6 while allowing disk transfer PI3/PI5 to complete: holding
 * global PI disabled over VM destruction starves the Type 136 DCT and causes
 * Type 270 DRL when another process is reading a disk sector.
 * FILE close and HUP are already completed on the private owner stack
 * by all three entry routes. Under disabled global PI, publish the
 * existing PREVM/FINALIZE mark before switching stacks: the idle
 * finalizer then skips HUP and performs only non-sleeping MM teardown.
 * The machine idles for another runnable process or halts after the final user.
 */
proc_exit_current:
        ; All owner EXIT routes must have unwound their loader frames.
        ; A published stack record here is a kernel invariant failure:
        ; never abandon the continuation or its backing dependency.
        push    17,1
        move    1,proc_current_ptr
        hlrz    1,(1)
        pushj   17,proc_exec_stack_busy_v1937
        jumpn   1,proc_swap_storage_invariant_v30
.if PROC_STACK_WATERMARK
        ; Capture the final private continuation before abandoning it.
        move    1,proc_current_ptr
        hlrz    1,(1)
        pushj   17,proc_stack_watermark_scan
.endif
        pop     17,1
        move    3,1                    ; preserve low 18-bit exit status
        pushj   17,mach_pi_disable
        move    2,1                    ; saved global PI on/off state
        ; v1086: every entrance to this nonreturning stack handoff has
        ; completed FILE close and session HUP on its private stack.
        ; Publish PREVM+FINALIZE under disabled PI before clearing the
        ; owner context. The idle finalizer must NEVER re-enter HUP:
        ; another member's FILE close may sleep waiting for PI6.
        move    4,proc_current_ptr
        hlrz    5,(4)
        movsi   6,PROC_FINALIZE_MARK_LH+PROC_FINALIZE_PREVM_LH
        hrr     6,3
        movem   6,PROC_FINALIZE_OFFSET(5)
        movei   6,PROC_TRANSITION_RH
        iorm    6,(4)
        move    1,3
        move    17,mach_kernel_stack_base
        setzm   file_table
        push    17,2
        cono    0004,01002             ; inhibit clock/scheduler PI6
        move    2,(17)                 ; saved CONI PI before stack switch
        trne    2,000200              ; enable global gate if formerly on
        cono    0004,000200
        pushj   17,proc_exit_finish
        jumpl   1,proc_exit_release_failed
.if PROC_STACK_WATERMARK
        jumpe   1,proc_exit_watermark_halt
.else
        jumpe   1,proc_exit_halt       ; no live processes remain
.endif
        pop     17,1                   ; restore only originally enabled PI6
        trne    1,000002
        cono    0004,02002
        jrst    proc_idle_loop
.if PROC_STACK_WATERMARK
proc_exit_watermark_halt:
        pushj   17,kernel_idle_stack_watermark_scan
.endif
proc_exit_halt:
        ; No runnable process remains: do not permit an interrupt to divert
        ; the final-process halt into proc_idle_loop.
        cono    0004,000400
        halt
        jrst    .-1
proc_exit_release_failed:
        ; A failed release is not the normal last-process shutdown.
        ; Preserve that distinction in the HALT operand for SIMH diagnostics.
        halt    1
        jrst    .-1

/**
 * @brief Finish an irreversible user fault using its owned kernel stack.
 *
 * Entry is a JRST with AC1=exit status from APR or post-commit EXEC.
 * A provider close may sleep and can fail without relinquishing ownership;
 * therefore retain the private executive continuation and all live FILE
 * entries until the provider eventually accepts closure. Each unsuccessful
 * pass sleeps with exponential backoff up to 01000 clock ticks (512 at
 * 60 Hz). That keeps permanent provider rejection from consuming CPU
 * every tick, without abandoning the private owner or its FILE handles.
 * No extra per-process table, heap, or backing extent is allocated.
 *
 * Bit 2 of the existing u-area control word excludes another fatal event
 * from destroying the suspended private stack. It remains set until the
 * successful finalizer frees that u-area. Permanent provider failure does
 * NOT give bounded resource reclamation: this path is not an OOM killer.
 */
proc_fatal_close_current_v879:
        ; User APR and EXEC fatal traps require a live current u-area.
        ; Do not write a control bit through an absent FILE base.
        skipn   proc_current_slot
        jrst    proc_fatal_close_no_owner_v879
        skipn   file_table
        jrst    proc_fatal_close_no_owner_v879
        push    17,1                   ; eventual exit status
        push    17,[1]                 ; initial retry interval: one tick
        move    2,file_table
        movei   3,PROC_FATAL_CLOSE_BIT
        iorm    3,-2(2)               ; existing packed u-area control word
proc_fatal_close_retry_v879:
        pushj   17,file_close_all
        jumpn   1,proc_fatal_close_wait_v995
        ; HUP may close another process's FILEs and sleep. Retain this
        ; private owner continuation until session cleanup succeeds.
        move    1,proc_current_slot
        move    2,file_table
        move    2,-2(2)               ; packed FD/session control word
        pushj   17,proc_session_teardown
        jumpe   1,proc_fatal_close_done_v879
proc_fatal_close_wait_v995:
        move    1,(17)                ; owner-stack retry interval
        pushj   17,proc_sleep_ticks   ; save the private executive context
        jumpn   1,proc_fatal_close_sleep_fail_v885
        move    1,(17)
        caige   1,01000               ; cap at 512 ticks (8.5 seconds)
        lsh     1,1
        movem   1,(17)
        jrst    proc_fatal_close_retry_v879
proc_fatal_close_sleep_fail_v885:
        ; An absent current slot cannot own a sleep continuation.
        halt    2
        jrst    .-1
proc_fatal_close_done_v879:
        pop     17,2                   ; discard retry interval
        pop     17,1
        jrst    proc_exit_current
proc_fatal_close_no_owner_v879:
        halt    3
        jrst    .-1

/**
 * @brief Publish the current process-private kernel stack after first user entry.
 *
 * Initial argument ACs are preserved while CTX_KSP, mach_kernel_sp, and the
 * process-local file-table base are switched away from the bootstrap stack.
 */
proc_record_kernel_sp:
        push    17,1
        push    17,2
        move    1,proc_current_slot
        pushj   17,proc_uarea_slot
        movei   2,PROC_USTACK_BASE(1)
        movem   2,CTX_KSP(1)
        movem   2,mach_kernel_sp
        movei   2,PROC_FILE_TABLE_OFFSET(1)
        movem   2,file_table
        pop     17,2
        pop     17,1
        popj    17,



/**
 * @brief Control the singleton real-time scheduler ownership slot.
 * @param AC1 SYS_RTCTL_DISABLE, ENABLE, or YIELD.
 * @return AC1 zero on success or -1 on invalid/non-owner requests.
 *
 * ENABLE is idempotent for the owner; DISABLE and YIELD release ownership and
 * immediately re-enter normal scheduling. AC2..AC4 are caller-scratch.
 */
        .globl  proc_rt_control
proc_rt_control:
        move    2,proc_current_slot
        jumpe   2,kret_neg1
        cain    1,1                    ; SYS_RTCTL_ENABLE
        jrst    proc_rt_enable
        caie    1,0                    ; SYS_RTCTL_DISABLE
        cain    1,2                    ; SYS_RTCTL_YIELD
        jrst    proc_rt_release
        jrst    kret_neg1
proc_rt_enable:
        skipn   3,proc_rt_owner
        jrst    proc_rt_claim
        came    3,2
        jrst    kret_neg1
        jrst    kret_zero
proc_rt_claim:
        movem   2,proc_rt_owner
        jrst    kret_zero
proc_rt_release:
        camn    2,proc_rt_owner
        jrst    proc_rt_release_owner
        jrst    kret_neg1
proc_rt_release_owner:
        setzm   proc_rt_owner
        pushj   17,proc_sched_resched_current
        jrst    kret_zero

/**
 * @brief Set the current process nice value with the native privilege rule.
 * @param AC1 Requested signed nice value.
 * @return AC1 effective value, or -1 when a non-root process raises priority.
 *
 * KCC's small C version needs a save frame and several spills.  This leaf
 * keeps the exact -20..19 clamp and UID-0 rule in caller-scratch AC2..AC4.
 */
        .globl  proc_nice_current
proc_nice_current:
        camge   1,[-024]
        move    1,[-024]
        camle   1,[023]
        movei   1,023
        move    2,proc_current_ptr
        hlrz    3,2(2)
        andi    3,077
        subi    3,024
        caml    1,3                    ; only a numerically lower nice needs root
        jrst    proc_nice_store
        hlrz    4,(2)
        hlrz    4,PROC_CRED_OFFSET(4)
        andi    4,0777                ; UID9, ignore upper credential extension
        jumpn   4,kret_neg1
proc_nice_store:
        move    3,1
        addi    3,024
        lsh     3,022
        move    4,2(2)
        tlz     4,077
        ior     4,3
        movem   4,2(2)
        popj    17,

; int proc_tty_session_has(unsigned int session, unsigned int pgrp,
;     unsigned int skip_slot)
; Scan the compact process table without a C save frame.  AC1..AC3 carry
; arguments; AC1 is 0/1, or -1 for an inconsistent u-area owner.
; AC2..AC7 are caller-scratch. TTY release retains ownership on -1;
; foreground-group selection must reject it.
        .globl  proc_tty_session_has
proc_tty_session_has:
        move    5,1                    ; session
        move    6,2                    ; pgrp, zero means wildcard
        move    7,3                    ; slot to exclude
        movei   2,1                    ; first user slot
        move    3,proc_table
        addi    3,PROC_WORDS
proc_tty_session_scan:
        caml    2,proc_high_slot
        jrst    kret_zero
        camn    2,7
        jrst    proc_tty_session_next
        move    4,2(3)                 ; packed scheduler word
        and     4,[0300000000000]      ; FREE/ZOMB have low state bits clear
        jumpe   4,proc_tty_session_next
        jumpe   6,proc_tty_session_scope
        hrrz    4,(3)
        andi    4,0377                  ; process group
        came    4,6
        jrst    proc_tty_session_next
proc_tty_session_scope:
        hrrz    4,(3)
        trnn    4,0400000               ; resident u-area flag
        jrst    proc_tty_session_next
        hlrz    4,(3)                   ; stable u-area base
        ; A zero base with UAREA set is inconsistent. Preserve any
        ; TTY until it is resolved, but do not authorize SETFG on it.
        jumpe   4,kret_neg1
        move    4,PROC_FDCTL_OFFSET(4)                ; packed control word
        lsh     4,-3
        andi    4,0377                  ; session id
        came    4,5
        jrst    proc_tty_session_next
        ; A committed post-VM finalizer retains its u-area and session
        ; id until MM accepts the free, but no longer owns TTY cleanup.
        ; Counting it as a live member can strand the session's TTY:
        ; the last actual member skips release, then this finalizer
        ; frees its u-area without revisiting the TTY. PREVM still
        ; counts: its TTY release may itself have been refused.
        move    4,(3)
        trnn    4,PROC_TRANSITION_RH
        jrst    kret_one
        move    4,1(3)
        camn    4,[-1]                 ; VM_SPACE_NONE
        jrst    proc_tty_session_postvm_v1761
        jrst    kret_one
proc_tty_session_postvm_v1761:
        hlrz    4,(3)
        move    4,PROC_FINALIZE_OFFSET(4)
        tlnn    4,PROC_FINALIZE_MARK_LH
        jrst    kret_one
        ; A PREVM owner must revisit TTY cleanup before completing,
        ; even when the VM base is already NONE after partial detach.
        tlne    4,PROC_FINALIZE_PREVM_LH
        jrst    kret_one
        ; VM_NONE+FINALIZE without PREVM is a post-VM MM-only owner,
        ; not a remaining TTY/session participant. The MM retry still
        ; owns its u-area, descriptor and identity until success.
        jrst    proc_tty_session_next
proc_tty_session_next:
        addi    3,PROC_WORDS
        aoja    2,proc_tty_session_scan
/**
 * @brief Tear down a session leader's controlling TTY and HUP its members.
 *
 * AC1 is leader slot and AC2 its packed control word. TTY ownership is encoded
 * directly in process/TTY records, so no permanent session table is required.
 */
        .globl  proc_session_teardown
        .globl  proc_event_apply
        .globl  proc_tty_records
proc_session_teardown:
        push    17,010                  ; preserve callee-saved scan state
        push    17,011
        push    17,012
        push    17,013                  ; TTY index across member HUPs
        move    010,1                  ; leader slot, then session id
        move    3,2                    ; leader control word
        ldb     5,[POINT 8,3,32]       ; session
        came    010,5                  ; only the session leader tears down
        jrst    proc_session_teardown_ok
        move    4,3
        lsh     4,-036                 ; packed TTY state
        subi    4,2                    ; attached state -> TTY id
        jumpl   4,proc_session_teardown_ok
        cail    4,025
        jrst    proc_session_teardown_fail
        move    013,4                  ; retain TTY until every HUP succeeds

        movei   011,1
        move    012,proc_table
        addi    012,PROC_WORDS
proc_session_teardown_loop:
        caml    011,proc_high_slot
        jrst    proc_session_teardown_commit_v875
        camn    011,010
        jrst    proc_session_teardown_next
        hrrz    3,(012)
        trnn    3,0400000              ; no stable u-area: FREE/ZOMB
        jrst    proc_session_teardown_next
        hlrz    4,(012)
        ; A flagged but zero-base member is not a deliverable HUP
        ; target. Retain the leader's TTY and retry ownership instead
        ; of reading a low-core control word and falsely committing.
        jumpe   4,proc_session_teardown_fail
        ldb     5,[POINT 8,PROC_FDCTL_OFFSET(4),32]
        came    5,010
        jrst    proc_session_teardown_next
        ; A previous HUP may have committed its fatal exit but deferred
        ; VM or u-area release. If another member failed in that pass,
        ; retry must not signal this already-dead member again:
        ; event_apply refuses TRANSITION, blocking session HUP forever.
        ; Keep the existing VM_NONE+FINALIZE exception; add only exact
        ; EXIT PREVM owners. Other transitions still require delivery.
        move    6,(012)
        trnn    6,PROC_TRANSITION_RH
        jrst    proc_session_teardown_deliver_v905
        move    6,1(012)
        camn    6,[-1]                 ; VM_SPACE_NONE
        jrst    proc_session_teardown_pending_v905
        move    6,PROC_FINALIZE_OFFSET(4)
        tlnn    6,PROC_FINALIZE_PREVM_LH
        jrst    proc_session_teardown_deliver_v905
        ; DISCARD is an unpublished RUN rollback, not fatal HUP.
        tlne    6,0200000
        jrst    proc_session_teardown_deliver_v905
        jrst    proc_session_teardown_marked_v1760
proc_session_teardown_pending_v905:
        move    6,PROC_FINALIZE_OFFSET(4)
proc_session_teardown_marked_v1760:
        tlnn    6,PROC_FINALIZE_MARK_LH
        jrst    proc_session_teardown_deliver_v905
        ; A VM_NONE DISCARD owner is an unpublished RUN rollback,
        ; never a committed fatal HUP. It must not satisfy the
        ; session leader's HUP completion requirement.
        tlne    6,0200000             ; PROC_FINALIZE_DISCARD_LH
        jrst    proc_session_teardown_deliver_v905
        jrst    proc_session_teardown_next
proc_session_teardown_deliver_v905:
        move    1,011
        movei   2,2                    ; default-fatal HUP
        pushj   17,proc_event_apply
        jumpn   1,proc_session_teardown_fail
        ; A zero result may mean HUP was only queued on a private
        ; executive continuation. That is not terminal delivery:
        ; retain the leader's TTY until this member actually exits.
        ; Immediate foreign finalization publishes ZOMB/FREE or a
        ; committed FINALIZE owner; never spin on a pending event.
        move    6,(012)
        trnn    6,0400000             ; no u-area: terminal publication
        jrst    proc_session_teardown_next
        trnn    6,PROC_TRANSITION_RH
        jrst    proc_session_teardown_fail
        hlrz    4,6
        jumpe   4,proc_session_teardown_fail
        move    6,PROC_FINALIZE_OFFSET(4)
        tlnn    6,PROC_FINALIZE_MARK_LH
        jrst    proc_session_teardown_fail
        tlne    6,0200000             ; DISCARD is not delivered HUP
        jrst    proc_session_teardown_fail
        move    5,1(012)
        camn    5,[-1]                ; post-VM FINALIZE is committed
        jrst    proc_session_teardown_next
        tlnn    6,PROC_FINALIZE_PREVM_LH
        jrst    proc_session_teardown_fail
proc_session_teardown_next:
        addi    012,PROC_WORDS
        aoja    011,proc_session_teardown_loop
proc_session_teardown_commit_v875:
        ; No member can have an unclosed FD after successful HUP.
        ; Retire any canonical input before unpublishing the session.
        ; The MM extent may be pinned or have invalid ownership.  A
        ; failed release must preserve the original TTY session, just
        ; like a refused HUP, so a later owner-side retry is safe.
        move    1,013
        pushj   17,proc_tty_line_try_reset_v897
        jumpn   1,proc_session_teardown_fail
        move    6,proc_tty_records(013)
        and     6,[174000000000]       ; preserve output route
        movem   6,proc_tty_records(013)
        jrst    proc_session_teardown_ok
proc_session_teardown_fail:
        seto    1,
        jrst    proc_session_teardown_return
proc_session_teardown_ok:
        setz    1,
proc_session_teardown_return:
        pop     17,013
        pop     17,012
        pop     17,011
        pop     17,010
        popj    17,

/**
 * @brief Validate and deliver an event to one PID or process group.
 *
 * AC1=target, AC2=event, AC3=group flag. Group delivery scans the compact table
 * and delegates actual state transitions to proc_event_apply().
 */
        .globl  proc_event_send
        .globl  proc_event_apply
; int proc_event_apply(unsigned int slot, unsigned int event)
; Hot validated event-delivery path.  AC10=slot, AC11=event, AC12=descriptor
; survive calls into the existing resource/runq/parent-notify helpers.
proc_event_apply:
        setz    3,                    ; mandatory kernel delivery
        jrst    proc_event_apply_common_v130
proc_event_apply_user_v130:
        movei   3,1                   ; ordinary PID/PGRP/TTY event
proc_event_apply_common_v130:
        push    17,010
        push    17,011
        push    17,012
        move    010,1
        move    011,2
        move    012,1
        lsh     012,1
        add     012,1
        add     012,proc_table
        ; Reject a process whose private stack is being torn down, or one
        ; already irreversibly closing FILEs on its own sleeping stack.
        move    1,(012)
        trnn    1,0400000             ; no stable u-area
        jrst    proc_event_fatal_close_busy_v879
        trne    1,PROC_TRANSITION_RH
        jrst    proc_event_fatal_close_busy_v879
        hlrz    1,1
        jumpe   1,proc_event_fatal_close_busy_v879
        move    2,PROC_FDCTL_OFFSET(1)
        trne    2,PROC_FATAL_CLOSE_BIT
        jrst    proc_event_fatal_close_busy_v879

        ; Ordinary caught events queue without closing resources. Mandatory
        ; kernel delivery follows the original fatal path; only a committed
        ; deferred fatal request revokes the corresponding catch bit.
        caile   011,2
        jrst    proc_event_check_pipe
        jumpe   3,proc_event_fatal
        movei   2,1
        lsh     2,0(011)
        lsh     2,040                 ; CRED bits 32..34
        tdnn    2,PROC_CRED_OFFSET(1)
        jrst    proc_event_fatal
        jrst    evt_def_bits_v970
proc_event_check_pipe:
        caie    011,7
        jrst    proc_event_nonfatal
proc_event_fatal:
        came    010,proc_current_slot
        jrst    proc_event_fatal_other
        ; A previously deferred fatal request owns the final event
        ; selection. Self-delivery must coalesce rather than replace it
        ; with an immediate, potentially lower-priority exit status.
        hlrz    1,(012)
        ldb     2,[POINT 3,PROC_CRED_OFFSET(1),3]
        lsh     2,023
        setca   2,
        and     2,PROC_FDCTL_OFFSET(1)
        tlne    2,016                 ; uncaught pending fatal events
        jrst    proc_event_fatal_other_defer_term_v926
        trne    2,1
        jrst    proc_event_fatal_other_defer_term_v926
        pushj   17,file_close_all
        ; Like fatal-other, a failed SYNC must not be followed by
        ; release of the still-live current process's descriptor table.
        jumpn   1,proc_fatal_self_fail_v868
        move    1,011
        iori    1,0400000               ; SYS_WAIT_EVENT_FLAG
        pop     17,012
        pop     17,011
        pop     17,010
        ; v1086: self-fatal event must use the process-owned retry path
        ; to complete HUP before the permanent stack/PI6 handoff.
        jrst    proc_fatal_close_current_v879
proc_fatal_self_fail_v868:
        pop     17,012
        pop     17,011
        pop     17,010
        jrst    kret_neg1

proc_event_fatal_other:
        ; Once a fatal event is pending, its owning process chooses the
        ; final status. Do not race a later foreign close against it.
        hlrz    1,(012)
        ldb     2,[POINT 3,PROC_CRED_OFFSET(1),3]
        lsh     2,023
        setca   2,
        and     2,PROC_FDCTL_OFFSET(1)
        tlne    2,016                 ; uncaught pending fatal events
        jrst    proc_event_fatal_other_defer_term_v926
        trne    2,1                   ; pending PIPE
        jrst    proc_event_fatal_other_defer_term_v926
        ; A sleeping EVENT, CHILD, or INTR waiter still owns its private
        ; executive continuation. Remote close/VM teardown would free
        ; that stack while the saved syscall may still resume.
        move    1,2(012)
        tlne    1,PROC_WAIT_LH_MASK
        jrst    proc_event_fatal_other_defer_term_v926
        hlrz    1,(012)
        move    2,CTX_PC(1)
        tlnn    2,010000               ; no saved executive continuation
        jrst    proc_event_fatal_other_defer_term_v926
        ; Even a user-mode saved PC must not authorize remote teardown
        ; if a stack-owned executable dependency is still published.
        pushj   17,proc_exec_stack_busy_v1937
        jumpn   1,proc_event_fatal_other_defer_term_v926
        hlrz    1,(012)
        addi    1,PROC_FILE_TABLE_OFFSET ; target private file table
        pushj   17,file_close_all_at_v865
        ; A failed SYNC leaves the descriptor live. Do not release the
        ; victim's u-area and silently orphan that resource. The caller
        ; may report failure; OOM cannot use this path until all close
        ; error/lock cases have a bounded allocation-free resolution.
        jumpn   1,proc_event_fatal_other_close_fail_v867
        move    1,010
        move    2,011
        iori    2,0400000
        pushj   17,proc_finish_slot
        jumpe   1,proc_event_fatal_other_done_v883
        ; An irreversible post-VM or PREVM refusal means fatal delivery
        ; has committed. Both owners are queued for slot-0 completion;
        ; the session leader must not retry an already delivered HUP.
        move    3,(012)
        trnn    3,PROC_TRANSITION_RH
        jrst    proc_event_fatal_other_done_v883
        trnn    3,0400000
        jrst    proc_event_fatal_other_done_v883
        move    4,1(012)
        camn    4,[-1]
        jrst    proc_event_fatal_other_pending_v883
        hlrz    3,3
        jumpe   3,proc_event_fatal_other_done_v883
        move    4,PROC_FINALIZE_OFFSET(3)
        tlnn    4,PROC_FINALIZE_PREVM_LH
        jrst    proc_event_fatal_other_done_v883
        jrst    proc_event_fatal_other_marked_v1760
proc_event_fatal_other_pending_v883:
        hlrz    3,3
        jumpe   3,proc_event_fatal_other_done_v883
        move    4,PROC_FINALIZE_OFFSET(3)
proc_event_fatal_other_marked_v1760:
        tlnn    4,PROC_FINALIZE_MARK_LH
        jrst    proc_event_fatal_other_done_v883
        tlne    4,0200000            ; DISCARD is not delivered EXIT
        jrst    proc_event_fatal_other_done_v883
        setz    1,                   ; irreversible delivery accepted
proc_event_fatal_other_done_v883:
        pop     17,012
        pop     17,011
        pop     17,010
        popj    17,
proc_event_fatal_other_close_fail_v867:
        pop     17,012
        pop     17,011
        pop     17,010
        jrst    kret_neg1

; Fatal and caught events share the pending bitmap and owner wait wakeup.
; The owner selects uncaught HUP > INT > TERM > PIPE at user return.
; Never touch another process's private executive stack or resources.
proc_scope_queue_v152:
        push    17,010
        push    17,011
        push    17,012
        move    010,1
        movei   011,1                  ; mandatory TERM
        move    012,2
proc_event_fatal_other_defer_term_v926:
        hlrz    1,(012)
        caie    011,7
        jrst    evt_def_fatal_bits_v130
        movei   2,1                   ; PIPE has a dedicated RH bit
        jrst    evt_def_record_v970
evt_def_fatal_bits_v130:
        movei   2,1
        lsh     2,0(011)
        lsh     2,040
        andcam  2,PROC_CRED_OFFSET(1) ; accepted mandatory/default fatal
        lsh     2,-015
        jrst    evt_def_record_v970
evt_def_bits_v970:
        movei   2,1
        lsh     2,0(011)
        lsh     2,023                 ; event bits begin at bit 19
evt_def_record_v970:
        iorm    2,PROC_FDCTL_OFFSET(1)
        ; A caught event leaves a stopped job stopped. An uncaught fatal
        ; event must not depend on a future user CONT (session teardown
        ; would otherwise retry forever). Remove only the job stop reason;
        ; leave memory-stop ownership and noninterruptible I/O intact.
        move    5,2(012)
        hlrz    6,5
        andi    6,PROC_STATE_LH_MASK
        caie    6,PROC_STATE_STOP
        jrst    evt_def_class_v131
        caie    011,7
        jrst    evt_def_stop_mask_v131
        jrst    evt_def_stop_fatal_v131
evt_def_stop_mask_v131:
        lsh     2,015
        tdne    2,PROC_CRED_OFFSET(1)
        jrst    evt_def_done_v1090
evt_def_stop_fatal_v131:
        move    3,PROC_FDCTL_OFFSET(1)
        tlz     3,0400                ; remove JOB stop only
        movem   3,PROC_FDCTL_OFFSET(1)
        tlne    3,01000               ; preserve MM stop ownership
        jrst    evt_def_done_v1090
        tlz     5,PROC_STATE_LH_MASK
        tlo     5,PROC_STATE_SLEEP
        movem   5,2(012)
        tlnn    5,PROC_WAIT_LH_MASK   ; saved runnable continuation
        jrst    evt_def_wake_v1261
evt_def_class_v131:
        ; Interruptible PIPE/FIFO and CHILD waiters must unwind their
        ; *own* saved executive stacks after fatal delivery. WAIT_CHILD
        ; checks fatal events on resume, but a child which never exits
        ; cannot otherwise wake its parent. Internal EVENT waiters stay
        ; noninterruptible except for the serialized FS gateway.
        move    5,2(012)
        hlrz    6,5
        andi    6,PROC_WAIT_LH_MASK
        caie    6,PROC_WAIT_INTR_LH
        jrst    evt_def_child_class_v1773
        jrst    evt_def_wake_v1261
evt_def_child_class_v1773:
        caie    6,PROC_WAIT_CHILD_LH
        jrst    evt_def_fs_class_v1261
        jrst    evt_def_wake_v1261
evt_def_fs_class_v1261:
        caie    6,PROC_WAIT_EVENT_LH
        jrst    evt_def_done_v1090
evt_def_fs_check_v1090:
        trne    5,PROC_TIMER_TAG_RH    ; timed user sleep; teardown excluded
        jrst    evt_def_wake_v1261
        hrrz    6,5                   ; exact gateway wait-event address
        caie    6,fs_provider_wait_event_v917
        jrst    evt_def_done_v1090
evt_def_wake_v1261:
        hlrz    6,5
        andi    6,PROC_STATE_LH_MASK
        caie    6,PROC_STATE_SLEEP
        jrst    evt_def_done_v1090    ; STOP retains its wait continuation
        ; The same SLEEP->RUN/WAIT clear mask as the ALRM wait wake, with
        ; no modification to target FD, MM or the held provider lease.
        movsi   5,0600077
        andb    5,2(012)
        move    1,010
        pushj   17,proc_runq_add
evt_def_done_v1090:
        setz    1,                    ; recorded, not delivered yet
        jrst    proc_event_fatal_other_done_v883

proc_event_fatal_close_busy_v879:
        pop     17,012
        pop     17,011
        pop     17,010
        jrst    kret_neg1

proc_event_nonfatal:
        ; Events 3..6 map directly to the packed pending-event bitmap.
        hlrz    6,(012)
        move    4,PROC_FDCTL_OFFSET(6)
        movei   5,1
        lsh     5,0(011)
        lsh     5,023                   ; PROC_EVENT_SHIFT = 19 decimal
        ior     4,5
        movem   4,PROC_FDCTL_OFFSET(6)

        caie    011,3                   ; TSTP
        jrst    proc_event_cont
        tlne    4,0400                  ; already job-control stopped
        jrst    proc_event_ok
        tlo     4,0400                  ; PROC_STOP_JOB_BIT
        tlz     4,06000                 ; replace wait report
        tlo     4,02000                 ; PROC_REPORT_STOPPED
        movem   4,PROC_FDCTL_OFFSET(6)
        move    1,010
        pushj   17,proc_runq_remove
        move    5,2(012)
        tlz     5,PROC_STATE_LH_MASK
        tlo     5,0600000               ; PROC_STOP
        movem   5,2(012)
        pushj   17,proc_event_notify_parent
        came    010,proc_current_slot
        jrst    proc_event_ok
        pushj   17,proc_sched_resched_current
        jrst    proc_event_ok

proc_event_cont:
        caie    011,4                   ; CONT
        jrst    proc_event_alrm
        tlnn    4,0400
        jrst    proc_event_ok
        tlz     4,0400
        tlz     4,06000
        tlo     4,04000                 ; PROC_REPORT_CONTINUED
        movem   4,PROC_FDCTL_OFFSET(6)
        tlne    4,01400                 ; another stop reason remains
        jrst    proc_event_cont_report
        hlrz    5,2(012)
        andi    5,PROC_STATE_LH_MASK
        caie    5,0600000               ; PROC_STOP
        jrst    proc_event_cont_report
        move    5,2(012)
        move    3,5
        lsh     3,-037
        andi    3,3                     ; saved wait class
        jumpn   3,proc_event_cont_sleep
        and     5,[-017700000001]        ; clear recent-CPU/sleep-age fields
        tlz     5,PROC_STATE_LH_MASK
        tlo     5,PROC_STATE_RUN
        movem   5,2(012)
        move    1,010
        pushj   17,proc_runq_add
        jrst    proc_event_cont_report
proc_event_cont_sleep:
        ; Resume a stopped interruptible waiter with a pending event.
        tlne    4,0116
        jrst    proc_event_cont_pending_v130
        trnn    4,1
        jrst    proc_event_cont_rearm_v130
proc_event_cont_pending_v130:
        caie    3,1                   ; CHILD/INTR always interruptible
        jrst    proc_event_cont_wake_v130
        trne    5,PROC_TIMER_TAG_RH
        jrst    proc_event_cont_wake_v130
        hrrz    6,5
        caie    6,fs_provider_wait_event_v917
        jrst    proc_event_cont_rearm_v130
proc_event_cont_wake_v130:
        movsi   5,0600077
        and     5,2(012)
        tlz     5,0400000             ; STOP -> RUN
        movem   5,2(012)
        move    1,010
        pushj   17,proc_runq_add
        jrst    proc_event_cont_report
proc_event_cont_rearm_v130:
        tlz     5,PROC_STATE_LH_MASK
        tlo     5,PROC_STATE_SLEEP
        movem   5,2(012)
proc_event_cont_report:
        pushj   17,proc_event_notify_parent
        jrst    proc_event_ok

proc_event_alrm:
        caie    011,5                   ; CHLD only sets its pending bit
        jrst    proc_event_ok
        move    5,2(012)
        move    3,5
        lsh     3,-037
        andi    3,3
        cain    3,2                    ; PROC_WAIT_CHILD
        jrst    proc_event_alrm_wake
        caie    3,3                    ; PROC_WAIT_INTR
        jrst    proc_event_ok
proc_event_alrm_wake:
        hlrz    3,5
        andi    3,PROC_STATE_LH_MASK
        movsi   5,0600077              ; clear wait/RH/CPU age; SLEEP -> RUN
        andb    5,2(012)
        caie    3,PROC_STATE_SLEEP
        jrst    proc_event_ok
        move    1,010
        pushj   17,proc_runq_add
        jrst    proc_event_ok

; STOP/CONT publish one parent report after the child state/control word is set.
proc_event_notify_parent:
        hrrz    1,(012)
        lsh     1,-010
        andi    1,0377
        jrst    proc_notify_parent

proc_event_ok:
        setz    1,
        pop     17,012
        pop     17,011
        pop     17,010
        popj    17,

proc_event_send:
        add     17,kconst_5_5
        movei   0,-4(17)
        hrli    0,010
        blt     0,(17)                 ; preserve AC10..AC14
        move    010,1                  ; target
        move    011,2                  ; event
        move    012,proc_current_slot  ; caller slot
        jumpe   010,proc_event_send_fail
        cail    011,6                   ; CHLD and above are not user-sendable
        jrst    proc_event_send_fail

        move    1,012
        pushj   17,proc_slot_ptr
        hlrz    4,(1)
        move    013,PROC_FDCTL_OFFSET(4)             ; caller session/domain control word
        jumpn   3,proc_event_send_group

; PID delivery: target must be live, u-area resident, in caller's domain, and
; owned by the caller unless the caller is UID 0.
        caml    010,proc_slots
        jrst    proc_event_send_fail
        move    1,010
        pushj   17,proc_slot_ptr
        move    3,1
        move    4,2(3)
        and     4,[0300000000000]
        jumpe   4,proc_event_send_fail
        hrrz    4,(3)
        trnn    4,0400000               ; resident u-area flag
        jrst    proc_event_send_fail
        hlrz    4,(3)
        pushj   17,proc_event_uid_check
        jumpn   1,proc_event_send_fail
        move    5,PROC_FDCTL_OFFSET(4)
        xor     5,013
        tdne    5,[01774000]            ; domain differs
        jrst    proc_event_send_fail
        move    1,010
        move    2,011
        jrst    proc_event_send_apply_tail

; Group delivery requires session/domain scope and the same UID/root rule as
; PID delivery.  AC14 LH bit 0 records any match and bit 1 records a deferred
; self-delivery; RH is slot.
proc_event_send_group:
        movei   014,1
proc_event_send_group_loop:
        hrrz    6,014
        caml    6,proc_high_slot
        jrst    proc_event_send_group_done
        move    3,6
        lsh     3,1
        add     3,6
        add     3,proc_table
        move    4,2(3)
        and     4,[0300000000000]
        jumpe   4,proc_event_send_group_next
        hrrz    4,(3)
        trnn    4,0400000
        jrst    proc_event_send_group_next
        move    4,(3)
        andi    4,0377
        came    4,010
        jrst    proc_event_send_group_next
        hlrz    4,(3)
        pushj   17,proc_event_uid_check
        jumpn   1,proc_event_send_group_next
        move    5,PROC_FDCTL_OFFSET(4)
        xor     5,013
        tdne    5,[01777770]
        jrst    proc_event_send_group_next
        tlo     014,1                   ; at least one matching member
        came    6,012
        jrst    proc_event_send_group_apply
        cail    011,4                   ; defer self for INT..TSTP
        jrst    proc_event_send_group_apply
        tlo     014,2
        jrst    proc_event_send_group_next
proc_event_send_group_apply:
        move    1,6
        move    2,011
        pushj   17,proc_event_apply_user_v130
        jumpn   1,proc_event_send_fail
proc_event_send_group_next:
        aoja    014,proc_event_send_group_loop

proc_event_send_group_done:
        tlnn    014,1
        jrst    proc_event_send_fail
        tlnn    014,2
        jrst    proc_event_send_ok
        move    1,012
        move    2,011
proc_event_send_apply_tail:
        movei   0,010
        hrli    0,-4(17)
        blt     0,014
        sub     17,kconst_5_5
        jrst    proc_event_apply_user_v130

proc_event_send_fail:
        seto    1,
        jrst    proc_event_send_return
proc_event_send_ok:
        movei   1,0
proc_event_send_return:
        movei   0,010
        hrli    0,-4(17)
        blt     0,014
        sub     17,kconst_5_5
        popj    17,

; AC4 is the target u-area base.  Permit event delivery when the caller is
; root or when caller and target effective UIDs match.  Preserve AC4 because
; the caller immediately uses it for target session/domain state.
proc_event_uid_check:
        move    1,proc_current_ptr
        hlrz    3,(1)
        hlrz    2,PROC_CRED_OFFSET(3)              ; caller UID
        andi    2,0777
        jumpe   2,kret_zero            ; UID 0 may administer all users
        hlrz    5,PROC_CRED_OFFSET(4)              ; target UID
        andi    5,0777
        camn    2,5
        jrst    kret_zero
        jrst    kret_neg1

; int proc_has_live_user(void)
; Return true as soon as a non-FREE/non-ZOMB user descriptor is found.  The
; packed state encoding makes this a single scheduler-word mask test per slot.
        .globl  proc_has_live_user
proc_has_live_user:
        movei   2,1                    ; first user slot
        move    3,proc_table
        addi    3,PROC_WORDS
proc_has_live_user_scan:
        caml    2,proc_high_slot
        jrst    kret_zero
        move    4,2(3)                 ; packed scheduler word
        and     4,[0300000000000]      ; FREE/ZOMB have low state bits clear
        jumpn   4,kret_one
        addi    3,PROC_WORDS
        aoja    2,proc_has_live_user_scan
; void proc_notify_parent(unsigned int parent)
; Queue CHLD and wake a parent blocked in WAIT.  The descriptor is decoded
; once; unlike the former C helper chain, the wake path does not revalidate
; proc_table and the slot after notification has already validated them.
        .globl  proc_notify_parent
proc_notify_parent:
        jumpe   1,proc_notify_parent_done
        skipn   3,proc_table
        popj    17,
        caml    1,proc_slots
        popj    17,
        move    2,1
        lsh     2,1
        add     2,1
        add     2,3
        move    4,2(2)
        and     4,[0300000000000]      ; FREE/ZOMB have low state bits clear
        jumpe   4,proc_notify_parent_done
        ; A nonterminal state alone does not establish a valid u-area.
        ; Never post CHLD into low core for an inconsistent parent.
        move    4,(2)
        ; Terminal cleanup and fatal FILE-close owners cannot resume
        ; a child WAIT. Keep their private continuation untouched;
        ; their later child adoption handles already-dead children.
        trne    4,PROC_TRANSITION_RH
        jrst    proc_notify_parent_done
        trnn    4,0400000             ; parent has resident u-area
        jrst    proc_notify_parent_done
        hlrz    4,4
        jumpe   4,proc_notify_parent_done
        move    3,PROC_FDCTL_OFFSET(4)
        trne    3,PROC_FATAL_CLOSE_BIT
        jrst    proc_notify_parent_done
        movsi   3,0200                 ; pending CHLD in control-word LH
        iorm    3,PROC_FDCTL_OFFSET(4)
        move    4,2(2)
        xor     4,[0340000000000]      ; SLEEP + WAIT_CHILD
        and     4,[0760000000000]
        jumpe   4,proc_notify_parent_wake
        move    4,2(2)
        xor     4,[0640000000000]      ; STOP + WAIT_CHILD
        and     4,[0760000000000]
        jumpn   4,proc_notify_parent_done
        .globl  proc_notify_parent_wake  ; v848 diagnostic entry
proc_notify_parent_wake:
        move    4,2(2)
        hllz    4,4                    ; clear wait channel
        tlz     4,PROC_WAIT_LH_MASK
        tlz     4,0100000              ; SLEEP->RUN, STOP remains STOP
        tlz     4,PROC_CPU_SLEEP_LH_MASK
        movem   4,2(2)
        pushj   17,proc_runq_add
proc_notify_parent_done:
        popj    17,

; kword_t proc_scope_id(const struct proc *p)
; Return packed session/domain.  Zombie scope already occupies sched RH;
; live scope is the same 16-bit pair shifted down from the u-area control word.
        .globl  proc_scope_id
proc_scope_id:
        hlrz    2,2(1)
        andi    2,0700000
        caie    2,0400000              ; ZOMB
        jrst    proc_scope_live
        hrrz    1,2(1)
        andi    1,0177777
        popj    17,
proc_scope_live:
        hrrz    2,(1)
        trnn    2,0400000              ; u-area present
        jrst    kret_zero
        hlrz    2,(1)
        move    1,PROC_FDCTL_OFFSET(2)
        lsh     1,-3
        andi    1,0177777
        popj    17,

; int proc_child_hierarchy(unsigned int child_slot, unsigned int mode,
;     unsigned int requested_pgrp)
; Leaf implementation: AC1 child slot, AC2 mode, AC3 requested pgrp.
; Session/domain/TTY inheritance is one masked control-word transfer.
        .globl  proc_child_hierarchy
proc_child_hierarchy:
        move    7,1                    ; child slot
        move    6,3                    ; requested pgrp
        move    4,proc_current_ptr     ; parent descriptor
        hlrz    3,(4)
        move    3,PROC_FDCTL_OFFSET(3)               ; parent control word
        ldb     5,[POINT 8,3,32]       ; parent session

        jumpe   2,proc_child_inherit
        caie    2,1
        jrst    proc_child_join
; NEW pgrp.
        jumpn   6,kret_neg1
        move    1,7
        jrst    proc_child_set
proc_child_inherit:
        jumpn   6,kret_neg1
        hrrz    1,(4)
        andi    1,0377
        jumpe   1,kret_neg1
        jrst    proc_child_set
proc_child_join:
        caie    2,2
        jrst    kret_neg1
        jumpe   6,kret_neg1
        caile   6,0377
        jrst    kret_neg1
        movei   1,1                    ; scan slot
        move    2,proc_table
        addi    2,3
proc_child_join_loop:
        caml    1,proc_high_slot
        jrst    kret_neg1
        ; FREE has all state bits clear.  Preserve the original sched word in
        ; AC4 only long enough to classify zombie/live scope below.
        hlrz    4,2(2)
        andi    4,0700000
        jumpe   4,proc_child_join_next
        hrrz    4,(2)
        andi    4,0377
        came    4,6
        jrst    proc_child_join_next
        hlrz    4,2(2)
        andi    4,0700000
        caie    4,0400000              ; zombie scope lives in sched RH
        jrst    proc_child_join_live
        hrrz    4,2(2)
        andi    4,0377
        jrst    proc_child_join_scope
proc_child_join_live:
        hrrz    4,(2)
        trnn    4,0400000
        jrst    proc_child_join_next
        hlrz    4,(2)
        ldb     4,[POINT 8,PROC_FDCTL_OFFSET(4),32]
proc_child_join_scope:
        came    4,5
        jrst    proc_child_join_next
        move    1,6
        jrst    proc_child_set
proc_child_join_next:
        addi    2,3
        aoja    1,proc_child_join_loop

proc_child_set:
        ; AC1 = selected pgrp, AC3 still parent control, AC7 child slot.
        move    2,7
        lsh     2,1
        add     2,7
        add     2,proc_table           ; child descriptor
        move    4,(2)
        andcmi  4,0377
        andi    1,0377
        ior     4,1
        movem   4,(2)
        hlrz    4,(2)
        move    6,PROC_FDCTL_OFFSET(4)
        and     6,[007776000007]       ; clear session/domain/TTY
        move    5,3
        and     5,[770001777770]
        ior     6,5
        movem   6,PROC_FDCTL_OFFSET(4)
        jrst    kret_zero

; int proc_control(unsigned int op, unsigned int arg)
; Compact native PROCCTL dispatcher.  The syscall dispatcher guarantees a live
; current process with a resident u-area.  AC1=op, AC2=arg.  Only AC1..AC7 are
; used except around explicit C calls, so the common query/update cases need no
; GCC save frame.
        .globl  proc_control
        .globl  proc_tty_records
        .globl  proc_tty_release_session
proc_control:
        jumpl   1,kret_neg1
        caie    1,055
        jrst    proc_control_range_v130
        jrst    proc_control_eventmask_v130
proc_control_range_v130:
        cain    1,056
        jrst    proc_scope_cancel_v153
        caile   1,041
        jrst    kret_neg1
        ; AC3 is the current slot/session identity used by NEWSESSION,
        ; NEWDOMAIN, and the TTY ownership operations below.  Do not depend
        ; on an arbitrary user AC3 value surviving the syscall trap.
        move    3,proc_current_slot
        move    4,proc_current_ptr
        move    5,1
        andi    5,1
        lsh     1,-1
        xct     proc_control_half_select(5)
        jrst    (5)
proc_control_half_select:
        hlrz    5,proc_control_table(1)
        hrrz    5,proc_control_table(1)
proc_control_table:
        .word   proc_control_getpgrp,,proc_control_getsession
        .word   proc_control_getdomain,,proc_control_newsession
        .word   proc_control_newdomain,,proc_control_getevents
        .word   proc_control_event_pid,,proc_control_event_pgrp
        .word   proc_control_gettty,,proc_control_tty_attach
        .word   proc_control_tty_detach,,proc_control_tty_getfg
        .word   proc_control_tty_setfg,,proc_control_getuid
        .word   proc_control_getgid,,proc_control_setuid
        .word   kret_neg1,,kret_neg1   ; 020 pipe, 021 mkfifo
        .word   kret_neg1,,kret_neg1   ; 022..023 extension bank
        .word   kret_neg1,,proc_control_setgid ; 024 reserved, 025 SETGID
        .word   proc_control_tty_getmode,,proc_control_tty_setmode
        .word   proc_control_isatty,,proc_control_umask
        ; 032..040 belong to the native UUO extension dispatcher.
        ; Its next free PROCCTL-routed slot is 041 (not 020: PIPE).
        .word   kret_neg1,,kret_neg1   ; 032..033
        .word   kret_neg1,,kret_neg1   ; 034..035
        .word   kret_neg1,,kret_neg1   ; 036..037
        .word   kret_neg1,,proc_control_getteardown_v886 ; 040..041

; Read-only per-slot fatal-teardown diagnostic, no new permanent state.
; AC2 contains a PID (process slot); zero/invalid/FREE return -1.
; Return 0 for normal process or zombie, 1 for owner-stack FILE
; cleanup, (retry_ticks << 2)|2 for deferred post-VM MM cleanup,
; or (retry_ticks << 2)|3 for pre-VM unpublished RUN rollback.
; An opt-in query with bit 01000 also exposes an EXIT PREVM owner
; as stage 3 with bit 18 set. Legacy queries remain unchanged.
; The shared retry interval is already resident in the LH of
; proc_finish_last_tick_v881. Do not expose private stack addresses.
        .globl  proc_control_getteardown_v886
proc_control_getteardown_v886:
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
        hlrz    1,proc_finish_last_tick_v881
        andi    1,0377777
        lsh     1,2
        ori     1,3
        popj    17,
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
        jrst    proc_control_td_prevm_check_v1755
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
        hlrz    1,proc_finish_last_tick_v881
        andi    1,0377777
        lsh     1,2
        ori     1,3                   ; stage 3: pending pre-VM release
        tlo     1,1                   ; bit 18: EXIT, not SIDL RUN
        popj    17,
proc_control_td_vm_none_v886:
        move    6,PROC_FINALIZE_OFFSET(5)
        tlnn    6,PROC_FINALIZE_MARK_LH
        jrst    kret_zero
        trne    7,0400
        jrst    proc_control_td_mm_detail_v887
        hlrz    1,proc_finish_last_tick_v881
        andi    1,0377777
        lsh     1,2
        ori     1,2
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

proc_control_getpgrp:
        jumpn   2,kret_neg1
        hrrz    1,(4)
        andi    1,0377
        popj    17,
proc_control_getsession:
        jumpn   2,kret_neg1
        hlrz    5,(4)
        ldb     1,[POINT 8,PROC_FDCTL_OFFSET(5),32]
        popj    17,
proc_control_getdomain:
        jumpn   2,kret_neg1
        hlrz    5,(4)
        ldb     1,[POINT 8,PROC_FDCTL_OFFSET(5),24]
        popj    17,

proc_control_newsession:
        jumpn   2,kret_neg1
        ; v1082: do not publish a new session until its former TTY
        ; releases its canonical line. The session scanner excludes
        ; the caller via AC3 while the old membership is still live.
        ; A refused MM free must leave the caller in its old session,
        ; which is the remaining natural retry owner for that TTY.
        hlrz    5,(4)
        ldb     1,[POINT 8,PROC_FDCTL_OFFSET(5),32]   ; old session for TTY release
        move    2,3                    ; leaving slot for session scanner
        pushj   17,proc_tty_release_session
        jumpn   1,kret_neg1            ; leave session/pgrp/TTY untouched
        ; Checked TTY MM free never sleeps or changes the current slot.
        ; Reload its caller-scratch AC3/AC4 instead of stacking them.
        move    3,proc_current_slot
        move    4,proc_current_ptr
        hlrz    5,(4)
        move    6,(4)
        andcmi  6,0377                 ; preserve LH, clear pgrp in RH
        move    7,3
        andi    7,0377
        ior     6,7
        movem   6,(4)
        dpb     3,[POINT 8,PROC_FDCTL_OFFSET(5),32]
        hrloi   6,07777
        andm    6,PROC_FDCTL_OFFSET(5)               ; TTY state -> NO_TTY
        move    1,proc_current_slot
        popj    17,

proc_control_newdomain:
        jumpn   2,kret_neg1
        hlrz    5,(4)
        dpb     3,[POINT 8,PROC_FDCTL_OFFSET(5),24]
        move    1,3
        popj    17,

proc_control_getevents:
        jumpn   2,kret_neg1
        hlrz    5,(4)
        ldb     6,[POINT 3,PROC_CRED_OFFSET(5),3]
        iori    6,0170                ; TSTP/CONT/ALRM/CHLD always readable
        ldb     1,[POINT 7,PROC_FDCTL_OFFSET(5),16]
        and     1,6                   ; leave uncaught fatal bits and PIPE
        lsh     6,023
        andcam  6,PROC_FDCTL_OFFSET(5)
        popj    17,

proc_control_eventmask_v130:
        jumpl   2,kret_neg1
        caile   2,010
        jrst    kret_neg1
        move    4,proc_current_ptr
        hlrz    5,(4)
        ldb     1,[POINT 3,PROC_CRED_OFFSET(5),3]
        cain    2,010
        popj    17,
        ; A pending default-fatal event must not be retroactively caught.
        move    7,1
        setca   7,
        and     7,2
        ldb     6,[POINT 7,PROC_FDCTL_OFFSET(5),16]
        tdne    7,6
        jrst    kret_neg1
        dpb     2,[POINT 3,PROC_CRED_OFFSET(5),3]
        ; Disabling a pending caught event restores its fatal disposition
        ; at the same owner-return gate, not by silently dropping it.
        popj    17,

proc_control_event_pid:
        setz    3,
        jrst    proc_control_event
proc_control_event_pgrp:
        movei   3,1
proc_control_event:
        tdne    2,[-04000]
        jrst    kret_neg1
        move    1,2
        andi    1,0377
        lsh     2,-010
        andi    2,07
        jrst    proc_event_send

proc_control_gettty:
        jumpn   2,kret_neg1
        hlrz    5,(4)
        move    1,PROC_FDCTL_OFFSET(5)
        lsh     1,-036
        popj    17,

proc_control_tty_attach:
        cail    2,025
        jrst    kret_neg1
        hlrz    5,(4)
        move    6,PROC_FDCTL_OFFSET(5)
        ldb     7,[POINT 8,PROC_FDCTL_OFFSET(5),32]
        came    7,3
        jrst    kret_neg1
        move    7,6
        lsh     7,-036
        andi    7,077
        cail   7,2
        jrst    kret_neg1
proc_control_tty_attach_state_ok:
        move    7,proc_tty_records(2)
        move    1,7
        andi    1,0377
        jumpe   1,proc_control_tty_attach_claim
        came    1,3
        jrst    kret_neg1
        jrst    proc_control_tty_attach_set
proc_control_tty_attach_claim:
        ; An earlier owner may have left a pinned canonical input buffer
        ; behind during EXIT. Never hand its contents to a new session.
        ; The helper either releases the exact extent or retains its base.
        push    17,2                    ; tty
        push    17,3                    ; session
        push    17,4                    ; descriptor
        push    17,7                    ; preserve TTY output routing
        move    1,2
        pushj   17,proc_tty_line_try_reset_v897
        move    5,1                    ; MM result, separate from route
        pop     17,7
        pop     17,4
        pop     17,3
        pop     17,2
        jumpn   5,kret_neg1
        hrrz    1,(4)
        andi    1,0377
        lsh     1,010
        ior     1,3
        ior     1,[01600000000]         ; canonical + echo + signals
        move    6,7
        and     6,[174000000000]         ; preserve output route
        ior     1,6
        movem   1,proc_tty_records(2)
proc_control_tty_attach_set:
        addi    2,2                    ; encoded ATTACHED(tty)
        move    1,3                    ; session id == session-leader slot
        pushj   17,proc_tty_set_session_state
        move    1,2
        subi    1,2                    ; return tty id
        popj    17,

; Decode and validate the caller's controlling TTY.  Return AC1 = TTY id,
; AC5 = session, AC6 = control word, AC7 = TTY record; AC2/AC3 preserved.
; This shared cold path replaces three copies in DETACH/GETFG/SETFG.
proc_control_tty_owned:
        hlrz    5,(4)
        move    6,PROC_FDCTL_OFFSET(5)
        move    1,6
        lsh     1,-036
        subi    1,2
        jumpl   1,proc_control_tty_owned_bad ; DETACHED becomes -1
        cail    1,025
        jrst    proc_control_tty_owned_bad
        move    7,proc_tty_records(1)
        move    4,7
        andi    4,0377
        ldb     5,[POINT 8,PROC_FDCTL_OFFSET(5),32]
        camn    4,5
        popj    17,
proc_control_tty_owned_bad:
        seto    1,
        popj    17,

proc_control_tty_detach:
        jumpn   2,kret_neg1
        pushj   17,proc_control_tty_owned
        jumpl   1,kret_neg1
        came    5,3                    ; only the session leader detaches
        jrst    kret_neg1
        push    17,5                   ; line MM release may use ACs
        push    17,1
        pushj   17,proc_tty_line_try_reset_v897
        move    7,1
        pop     17,1
        pop     17,5
        jumpn   7,kret_neg1           ; preserve session on MM rejection
        move    2,proc_tty_records(1)
        and     2,[174000000000]         ; preserve output route
        movem   2,proc_tty_records(1)
        move    1,5                    ; session
        movei   2,1                    ; DETACHED
        pushj   17,proc_tty_set_session_state
        jrst    kret_zero

; AC1=session, AC2=packed TTY state.  Update every live member.  AC2 is
; preserved so ATTACH can recover and return its TTY id without stack traffic.
proc_tty_set_session_state:
        move    7,1
        move    6,2
        lsh     6,036
        movei   3,1
        move    4,proc_table
        addi    4,PROC_WORDS
proc_tty_set_session_state_loop:
        caml    3,proc_high_slot
        popj    17,
        hrrz    5,(4)
        trnn    5,0400000              ; no stable u-area: FREE/ZOMB
        jrst    proc_tty_set_session_state_next
        hlrz    5,(4)
        ldb     1,[POINT 8,PROC_FDCTL_OFFSET(5),32]
        came    1,7
        jrst    proc_tty_set_session_state_next
        move    1,PROC_FDCTL_OFFSET(5)
        tlz     1,0770000
        ior     1,6
        movem   1,PROC_FDCTL_OFFSET(5)
proc_tty_set_session_state_next:
        addi    4,PROC_WORDS
        aoja    3,proc_tty_set_session_state_loop

proc_control_tty_getfg:
        jumpn   2,kret_neg1
        pushj   17,proc_control_tty_owned
        jumpl   1,kret_neg1
        ldb     1,[POINT 8,7,27]
        popj    17,


proc_control_tty_getmode:
        jumpn   2,kret_neg1
        pushj   17,proc_control_tty_owned
        jumpl   1,kret_neg1
        move    1,7
        lsh     1,-031
        andi    1,07
        popj    17,

proc_control_tty_setmode:
        tdne    2,[-010]
        jrst    kret_neg1
        push    17,2                   ; requested mode
        pushj   17,proc_control_tty_owned
        jumpl   1,proc_control_tty_setmode_bad
        move    6,proc_current_ptr
        hrrz    6,(6)
        andi    6,0377                 ; caller pgrp
        ldb     5,[POINT 8,proc_tty_records(1),27]
        came    5,6                    ; only foreground owner changes mode
        jrst    proc_control_tty_setmode_bad
        pop     17,2
        jrst    proc_tty_mode_set
proc_control_tty_setmode_bad:
        sub     17,kconst_1_1
        jrst    kret_neg1

proc_control_getuid:
proc_control_getgid:
        jumpn   2,kret_neg1
        hlrz    5,(4)
        hlrz    6,PROC_CRED_OFFSET(5)
        ; Packed dispatch leaves AC1 = opcode >> 1.  GETUID 015 therefore
        ; arrives as 06; GETGID 016 arrives as 07.
        caie    1,06                   ; GETUID keeps LH, GETGID selects RH
        hrrz    6,PROC_CRED_OFFSET(5)
        move    1,6
        andi    1,0777                ; return UID9/GID9 only
        popj    17,

; UID 0 may install login credentials.  An ordinary process may only request
; its current UID/GID, so it cannot acquire another identity.  SETUID (017)
; and SETGID (025) share the path.  Packed dispatch leaves AC1 = opcode >> 1,
; so SETUID arrives as 07 and SETGID as 012.
proc_control_setuid:
proc_control_setgid:
proc_control_setcred:
        caile   2,0777                  ; UID/GID are 9-bit IDs
        jrst    kret_neg1
        hlrz    5,(4)
        move    6,PROC_CRED_OFFSET(5)
        hlrz    7,6                    ; current UID controls privilege
        andi    7,0777
        jumpe   7,proc_control_setcred_store
        caie    1,07                   ; SETUID compares UID, SETGID compares GID
        hrrz    7,6
        andi    7,0777                 ; packed UMASK9 is not part of GID
        came    2,7
        jrst    kret_neg1
proc_control_setcred_store:
        cain    1,07                   ; SETUID executes only the LH store
        dpb     2,[POINT 9,PROC_CRED_OFFSET(5),17] ; preserve upper UID-half bits
        caie    1,07                   ; SETGID executes only the RH store
        dpb     2,[POINT 9,PROC_CRED_OFFSET(5),35] ; preserve packed UMASK9
        move    1,2
        popj    17,

; Return the logical controlling TTY id when FD names the CTY0 conduit.
; A redirected/closed/non-terminal descriptor, or a process without an attached
; controlling terminal, returns -1.  The TTY ownership helper also verifies the
; session association instead of trusting process-local state alone.
proc_control_isatty:
        move    1,2
        pushj   17,file_find
        jumpe   1,kret_neg1
        pushj   17,file_node_from_fd   ; includes high mount bits
        camn    1,[020002000000]       ; MonitorFS device view CTY0 IO endpoint
        jrst    proc_control_tty_owned
        camn    1,[020002000023]       ; TTYDPY0 is TTY0 with DPY output
        jrst    proc_control_tty_owned
        jrst    kret_neg1

; Classic umask semantics: UMASK9 shares the credential word with UID9,GID9
; without changing either. The former umask word 067 is a dedicated 32-bit
; six-bit FILE mount IDs are embedded in each descriptor, not mapped here.
proc_control_umask:
        andi    2,0777
        hlrz    5,(4)
        ldb     1,[POINT 9,PROC_CRED_OFFSET(5),26]
        dpb     2,[POINT 9,PROC_CRED_OFFSET(5),26]
        popj    17,

proc_control_tty_setfg:
        jumpe   2,kret_neg1
        caile   2,0377
        jrst    kret_neg1
        pushj   17,proc_control_tty_owned
        jumpl   1,kret_neg1
        push    17,1                   ; tty id
        push    17,2                   ; requested pgrp
        move    1,5                    ; session
        movei   3,0
        pushj   17,proc_tty_session_has
        pop     17,2
        pop     17,4                   ; tty id
        jumple  1,kret_neg1           ; no member or invalid u-area
        move    5,proc_tty_records(4)
        move    6,5
        lsh     6,-010
        andi    6,0377                  ; old foreground pgrp
        xor     6,2                     ; changed pgrp bits only
        lsh     6,010
        xor     5,6                     ; preserve session and deferred input
        movem   5,proc_tty_records(4)
        move    1,2
        popj    17,

; Compact target implementations of the five multi-terminal data-path helpers.
; Re-deriving the current
; process/u-area here is smaller than KCC's call/save frames on each helper.
        .globl  proc_tty_read_enter
        .globl  proc_tty_input
        .globl  proc_tty_output
        .globl  proc_tty_pending_take
        .globl  proc_tty_pending_store
        .globl  proc_tty_line_take
        .globl  proc_tty_canon_input
        .globl  proc_tty_line_reset
        .globl  proc_tty_mode_set
        .globl  kret_neg2
        .globl  kret_neg3

; Packed canonical-line base helpers: two 18-bit MM bases per word.
        .globl  proc_tty_line_bases
        .globl  proc_tty_line_base_get
proc_tty_line_base_get:
        move    3,1
        lsh     3,-1
        move    3,proc_tty_line_bases(3)
        trnn    1,1
        jrst    proc_tty_line_base_get_even
        hlrz    1,3
        popj    17,
proc_tty_line_base_get_even:
        hrrz    1,3
        popj    17,

        .globl  proc_tty_line_base_set
proc_tty_line_base_set:
        move    3,1
        lsh     3,-1
        trne    1,1
        jrst    proc_tty_line_base_set_odd
        hrrm    2,proc_tty_line_bases(3)
        popj    17,
proc_tty_line_base_set_odd:
        hrlz    2,2
        hllm    2,proc_tty_line_bases(3)
        popj    17,

; Packed canonical-line SIXBIT helpers.  Cooked input admits only ASCII
; 040..0137, so storing the canonical line as six native SIXBIT tokens/word
; saves dynamic RAM and makes bulk S6REC reads a direct word copy.  READCHAR
; still sees ASCII because line_get adds 040 on extraction.
        .globl  proc_tty_line_put
proc_tty_line_put:
        move    6,3                    ; preserve character
        subi    6,040                  ; ASCII -> SIXBIT
        idivi   2,6                    ; AC2=word index, AC3=token index
        addi    2,1                    ; word zero is the line header
        add     2,1                    ; AC2=&line[word]
        movei   4,5
        sub     4,3
        imuli   4,6                    ; shift=(5-token)*6
        movei   5,077
        lsh     5,0(4)                 ; mask
        move    7,0(2)
        setcm   5,5
        and     7,5
        lsh     6,0(4)
        ior     7,6
        movem   7,0(2)
        popj    17,

        .globl  proc_tty_line_get
proc_tty_line_get:
        idivi   2,6                    ; AC2=word index, AC3=token index
        addi    2,1
        add     2,1
        movei   4,5
        sub     4,3
        imuli   4,6
        move    5,0(2)
        movn    4,4
        lsh     5,0(4)
        andi    5,077
        addi    5,040                  ; SIXBIT -> ASCII
        move    1,5
        popj    17,

; int proc_tty_line_take(unsigned int tty)
; Drain one cooked byte, allocate the bounded line block before a hardware
; read, or return -3 when the caller must obtain another device byte.
proc_tty_line_take:
        cail    1,025
        jrst    kret_neg1
        move    2,proc_tty_records(1)
        move    3,2
        lsh     3,-031
        trnn    3,01                   ; RAW mode never allocates a line
        jrst    kret_neg3
        push    17,1                   ; tty survives allocator/helper calls
        pushj   17,proc_tty_line_ensure
        jumpe   1,proc_tty_line_take_bad
        move    7,1                    ; line base; byte helper preserves AC7
        move    6,0(7)                 ; line header
        trnn    6,0200000              ; READY
        jrst    proc_tty_line_take_more
        move    2,6
        andi    2,0377                 ; length
        move    3,6
        lsh     3,-010
        andi    3,0377                 ; drain index
        camge   3,2
        jrst    proc_tty_line_take_byte
        trne    6,0400000              ; submitted by CR/LF
        jrst    proc_tty_line_take_nl
        jrst    proc_tty_line_take_eof ; explicit EOF or exhausted partial
proc_tty_line_take_byte:
        movei   4,1(3)                 ; new drain index
        and     6,[-0177401]           ; clear old drain field
        move    5,4
        lsh     5,010
        ior     6,5
        movem   6,0(7)
        move    1,7
        move    2,3
        pushj   17,proc_tty_line_get
        move    2,6
        andi    2,0377                 ; length
        move    3,6
        lsh     3,-010
        andi    3,0377                 ; updated drain index
        came    3,2
        jrst    proc_tty_line_take_ret
        trne    6,0400000              ; newline remains for next read
        jrst    proc_tty_line_take_ret
        ; Preserve a one-shot EOF after the last byte of a partial ^D
        ; line, as an empty READY EOF record. Neither a following byte
        ; read nor a word read may consume the next line or replay data.
        move    6,[000001200000]
        movem   6,0(7)
proc_tty_line_take_ret:
        sub     17,kconst_1_1              ; discard saved tty
        popj    17,
proc_tty_line_take_nl:
        move    1,0(17)
        pushj   17,proc_tty_line_reset
        sub     17,kconst_1_1
        movei   1,012
        popj    17,
proc_tty_line_take_eof:
        move    1,0(17)
        pushj   17,proc_tty_line_reset
        sub     17,kconst_1_1
        jrst    kret_neg2
proc_tty_line_take_more:
        sub     17,kconst_1_1
        jrst    kret_neg3
proc_tty_line_take_bad:
        sub     17,kconst_1_1
        jrst    kret_neg1

/**
 * @brief Process one input byte through the resident canonical TTY editor.
 *
 * AC1=TTY, AC2=character. AC10..AC13 preserve editor state across echo/MM
 * helpers and satisfy the KCC callee-save ABI.
 */
proc_tty_canon_input:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        move    10,1                   ; tty
        move    11,2                   ; input byte
        cail    10,025
        jrst    proc_tty_canon_bad
        move    3,proc_tty_records(10)
        move    13,3
        lsh     13,-031
        andi    13,07                  ; mode bits
        trnn    13,01
        jrst    proc_tty_canon_raw
        andi    11,0177
        move    4,3
        lsh     4,-034                 ; suppress LF immediately after CR
        trnn    4,1
        jrst    proc_tty_canon_no_cr_pending
        move    4,[02000000000]
        andcam  4,proc_tty_records(10)
        caie    11,012
        jrst    proc_tty_canon_no_cr_pending
        jrst    proc_tty_canon_repeat
proc_tty_canon_no_cr_pending:
        move    1,10
        pushj   17,proc_tty_line_base_get
        jumpn   1,proc_tty_canon_have_base_v41
        ; A read blocked in the device driver can outlive a stop/mode
        ; reset. We are in the authorized reader, not interrupt context.
        move    1,10
        pushj   17,proc_tty_line_ensure
proc_tty_canon_have_base_v41:
        move    12,1                   ; current canonical line block
        jumpe   12,proc_tty_canon_bad
        move    6,0(12)                ; header
        trne    6,0200000              ; already submitted
        jrst    proc_tty_canon_take
        move    7,6
        andi    7,0377                 ; current length
        caie    11,015                 ; CR
        jrst    proc_tty_canon_check_lf
        move    4,[02000000000]
        iorm    4,proc_tty_records(10) ; remember CR so a following LF vanishes
        jrst    proc_tty_canon_newline
proc_tty_canon_check_lf:
        cain    11,012                 ; bare LF is also a newline
        jrst    proc_tty_canon_newline
        caie    11,010                 ; BS
        cain    11,0177                ; DEL
        jrst    proc_tty_canon_erase
        caie    11,025                 ; ^U
        jrst    proc_tty_canon_not_kill
        trnn    13,02                  ; echo each erased column when enabled
        jrst    proc_tty_canon_kill_store
        push    17,7
proc_tty_canon_kill_loop:
        skipn   0(17)
        jrst    proc_tty_canon_kill_done
        sos     0(17)
        move    1,10
        pushj   17,proc_tty_echo_erase
        jrst    proc_tty_canon_kill_loop
proc_tty_canon_kill_done:
        sub     17,kconst_1_1
proc_tty_canon_kill_store:
        and     6,[-0400]              ; length = 0
        movem   6,0(12)
        jrst    proc_tty_canon_repeat
proc_tty_canon_not_kill:
        caie    11,004                 ; ^D
        jrst    proc_tty_canon_not_eof
        jumpn   7,proc_tty_canon_partial_eof
        tlo     6,1                    ; EOF is bit 18, low bit of left half
        iori    6,0200000              ; READY for an empty ^D
        jrst    proc_tty_canon_eof_store
proc_tty_canon_partial_eof:
        iori    6,0200000              ; submit nonempty partial line
proc_tty_canon_eof_store:
        movem   6,0(12)
        jrst    proc_tty_canon_take
proc_tty_canon_not_eof:
        cail    7,0170                 ; 120-byte bounded canonical line
        jrst    proc_tty_canon_full
        ; Cooked DAIMOS input is systemwide SIXBIT text.  Fold lowercase
        ; before both storage and echo, then reject printable non-SIXBIT.
        caige   11,0141                ; 'a'
        jrst    proc_tty_canon_sixbit_range
        caile   11,0172                ; 'z'
        jrst    proc_tty_canon_sixbit_range
        subi    11,040                 ; ASCII lowercase -> uppercase
proc_tty_canon_sixbit_range:
        caige   11,040
        jrst    proc_tty_canon_repeat
        caile   11,0137                ; '_' is highest ASCII SIXBIT glyph
        jrst    proc_tty_canon_full    ; bell + retry
        move    4,6
        and     4,[-0400]
        movei   5,1(7)
        ior     4,5
        movem   4,0(12)                ; commit length before helper call
        move    1,12
        move    2,7
        move    3,11
        pushj   17,proc_tty_line_put
        trnn    13,02
        jrst    proc_tty_canon_repeat
        caige   11,040
        jrst    proc_tty_canon_repeat
        caile   11,0176
        jrst    proc_tty_canon_repeat
        move    1,10
        move    2,11
        pushj   17,proc_tty_echo
        jrst    proc_tty_canon_repeat
proc_tty_canon_newline:
        iori    6,0600000              ; READY|NL
        movem   6,0(12)
        trnn    13,02
        jrst    proc_tty_canon_take
        move    1,10
        movei   2,015
        pushj   17,proc_tty_echo
        move    1,10
        movei   2,012
        pushj   17,proc_tty_echo
        jrst    proc_tty_canon_take
proc_tty_canon_erase:
        jumpe   7,proc_tty_canon_repeat
        subi    7,1
        and     6,[-0400]
        ior     6,7
        movem   6,0(12)
        trnn    13,02
        jrst    proc_tty_canon_repeat
        move    1,10
        pushj   17,proc_tty_echo_erase
        jrst    proc_tty_canon_repeat
proc_tty_canon_full:
        trnn    13,02
        jrst    proc_tty_canon_repeat
        move    1,10
        movei   2,007
        pushj   17,proc_tty_echo
proc_tty_canon_repeat:
        movni   1,3
        jrst    proc_tty_canon_return
proc_tty_canon_raw:
        move    1,11
        andi    1,0177
        jrst    proc_tty_canon_return
proc_tty_canon_bad:
        seto    1,
        jrst    proc_tty_canon_return
proc_tty_canon_take:
        pop     17,013
        pop     17,012
        pop     17,011
        pop     17,010
        ; Submission is non-draining.  READCHAR retries through line_take;
        ; READ_WORDS consumes the complete packed READY line directly.
        jrst    kret_neg3
proc_tty_canon_return:
        pop     17,013
        pop     17,012
        pop     17,011
        pop     17,010
        popj    17,

/** @brief Enter or resume a blocking read on the current controlling TTY. */
proc_tty_read_enter:
proc_tty_read_enter_retry:
        move    5,proc_current_ptr
        hlrz    6,(5)
        move    1,PROC_FDCTL_OFFSET(6)
        tlne    1,016                 ; pending native INT/TERM/HUP
        jrst    kret_neg1
        trne    1,1
        jrst    kret_neg1
        lsh     1,-036                 ; packed TTY state
        jumpe   1,kret_zero       ; NO_TTY -> historical CTY
        subi    1,2                    ; attached state -> tty id
        jumpl   1,kret_neg1        ; DETACHED becomes -1
        cail    1,025
        jrst    kret_neg1
        move    2,proc_tty_records(1)
        move    3,2
        andi    3,0377                 ; record session
        ldb     4,[POINT 8,PROC_FDCTL_OFFSET(6),32]
        came    3,4
        jrst    kret_neg1
        ldb     3,[POINT 8,proc_tty_records(1),27] ; foreground pgrp
        hrrz    4,(5)
        andi    4,0377                 ; current pgrp
        camn    3,4
        popj    17,                    ; AC1 still tty id
        move    1,4                    ; stop the current background pgrp
        movei   2,3                    ; SYS_EVENT_TSTP
        movei   3,1                    ; group delivery
        pushj   17,proc_event_send
        jumpn   1,kret_neg1
        jrst    proc_tty_read_enter_retry

/** @brief Route one hardware input byte to the owning foreground process group. */
proc_tty_input:
        move    4,1                    ; tty
        move    5,2                    ; character
        cail    4,025
        jrst    kret_neg1
        move    7,proc_current_ptr
        hlrz    2,(7)                  ; u-area; keep callee-saved AC10+ intact
        hlrz    3,PROC_FDCTL_OFFSET(2)
        lsh     3,-014                 ; TTY state
        jumpn   3,proc_tty_input_attached
        jumpn   4,kret_neg1       ; NO_TTY accepts CTY only
        move    1,5
        andi    1,0177
        popj    17,
proc_tty_input_attached:
        subi    3,2
        came    3,4
        jrst    kret_neg1
        move    1,proc_tty_records(4)  ; retain record until mode extraction
        move    3,1
        andi    3,0377
        ldb     6,[POINT 8,PROC_FDCTL_OFFSET(2),32]
        came    3,6
        jrst    kret_neg1
        ldb     6,[POINT 8,proc_tty_records(4),27] ; foreground pgrp
        jumpe   6,kret_neg1
        hrrz    3,(7)
        andi    3,0377
        came    6,3
        jrst    kret_neg1
        andi    5,0177
        move    3,1
        lsh     3,-031
        andi    3,07                   ; canonical/echo/signals mode
        trnn    3,04                   ; SIGNALS disabled: do not consume ^C/^Z
        jrst    proc_tty_input_mode
        caie    5,3                    ; ^C
        jrst    proc_tty_input_tstp
        move    1,6
        movei   2,0                    ; SYS_EVENT_INT
        movei   3,1
        pushj   17,proc_event_send
        jrst    kret_neg1         ; interrupted, including a caught self INT
proc_tty_input_tstp:
        caie    5,032                  ; ^Z
        jrst    proc_tty_input_mode
        move    1,6
        movei   2,3                    ; SYS_EVENT_TSTP
        movei   3,1
        pushj   17,proc_event_send
        jumpn   1,kret_neg1
        jrst    kret_neg3         ; consumed: caller retries
proc_tty_input_mode:
        trnn    3,01                   ; RAW: return byte directly
        jrst    proc_tty_input_char
        move    1,4                    ; canonical helper(tty, ch)
        move    2,5
        jrst    proc_tty_canon_input
proc_tty_input_char:
        move    1,5
        popj    17,

/** @brief Emit one packed TTY output character after ownership validation. */
proc_tty_output:
        move    4,1                    ; character
        move    6,proc_current_ptr
        hlrz    7,(6)
        hlrz    1,PROC_FDCTL_OFFSET(7)
        lsh     1,-014
        jumpe   1,proc_tty_output_pack_cty
        subi    1,2                    ; tty id
        jumpl   1,kret_neg1        ; DETACHED becomes -1
        cail    1,025
        jrst    kret_neg1
        move    3,proc_tty_records(1)
        andi    3,0377
        ldb     5,[POINT 8,PROC_FDCTL_OFFSET(7),32]
        came    3,5
        jrst    kret_neg1
        lsh     1,010
        andi    4,0377
        ior     1,4
        popj    17,
proc_tty_output_pack_cty:
        move    1,4
        andi    1,0377
        popj    17,

; int proc_tty_output_route_get(unsigned int tty)
; Return the effective output sink.  Zero route bits mean native tty->tty.
        .globl  proc_tty_output_route_get
proc_tty_output_route_get:
        cail    1,025
        jrst    kret_neg1
        ldb     2,[POINT 5,proc_tty_records(1),6]
        jumpe   2,proc_tty_output_route_native
        subi    2,1
        move    1,2
        popj    17,
proc_tty_output_route_native:
        popj    17,

; int proc_tty_output_route_set(unsigned int tty, unsigned int sink)
; sink 077 restores native routing; otherwise 0..025 selects CTY/DCS/GE/DPY.
        .globl  proc_tty_output_route_set
proc_tty_output_route_set:
        cail    1,025
        jrst    kret_neg1
        move    3,2
        cain    3,077
        jrst    proc_tty_output_route_clear
        caile   3,025
        jrst    kret_neg1
        aoja    3,proc_tty_output_route_store
proc_tty_output_route_clear:
        setz    3,
proc_tty_output_route_store:
        dpb     3,[POINT 5,proc_tty_records(1),6]
        move    1,2
        popj    17,

; int proc_tty_pending_take(unsigned int tty)
proc_tty_pending_take:
        cail    1,025
        jrst    kret_neg1
        move    2,proc_tty_records(1)
        move    3,2
        lsh     3,-020
        andi    3,0777
        jumpe   3,kret_neg1
        and     2,[777600177777]       ; clear pending byte field
        movem   2,proc_tty_records(1)
        move    1,3
        subi    1,1
        popj    17,

; int proc_tty_pending_store(unsigned int tty, unsigned int ch)
proc_tty_pending_store:
        cail    1,025
        jrst    kret_neg1
        caile   2,0377
        jrst    kret_neg1
        move    4,proc_tty_records(1)
        move    3,4
        lsh     3,-020
        andi    3,0777
        jumpn   3,kret_neg1
        addi    2,1                    ; validated byte 0..0377 -> marker 1..0400
        lsh     2,020
        ior     4,2
        movem   4,proc_tty_records(1)
        jrst    kret_zero

/**
 * @brief Sleep the current process for AC1 monotonic 60 Hz ticks.
 *
 * The deadline lives in sched RH while the process is asleep. RH bit 17 tags
 * it as a timer rather than a real kernel event pointer; permanent kernel
 * addresses live below that range. proc_timer_next keeps only the nearest
 * deadline, so ordinary clock ticks do not scan the process table.
 */
        .globl  proc_sleep_user_v130
proc_sleep_user_v130:
        push    17,1
        pushj   17,proc_sleep_check_v130
        pop     17,2
        jumpn   1,kret_neg1
        move    1,2
        pushj   17,proc_sleep_user_ticks_v349
        jumpn   1,kret_neg1
proc_sleep_check_v130:
        move    2,file_table
        move    2,-2(2)
        tlne    2,016
        jrst    kret_neg1
        trne    2,1
        jrst    kret_neg1
        jrst    kret_zero

proc_sleep_ticks:
        movsi   4,PROC_STATE_SLEEP+PROC_WAIT_EVENT_LH+0400000
        jrst    proc_sleep_request_v349
proc_sleep_user_ticks_v349:
        movsi   4,PROC_STATE_SLEEP+PROC_WAIT_INTR_LH+0400000
proc_sleep_request_v349:
        hrrz    1,1
        jumpe   1,kret_zero
        hrr     4,1
        move    1,proc_current_slot
        jumpe   1,kret_neg1
        pushj   17,proc_runq_sleep_v348
        jumpe   5,kret_zero
        pushj   17,proc_sched_resched_current
        jrst    kret_zero

/**
 * @brief Sleep on a kernel event, optionally allowing ALRM interruption.
 * @param AC1 Event-word address.
 *
 * proc_wait_event() is noninterruptible. proc_wait_event_intr() rejects an
 * already-pending ALRM or fatal event, and returns -1 when one arrives
 * during the user-visible wait. Both paths remove the current process
 * from the run queue before PI6.
 */
proc_wait_event_intr:
        skipe   (1)
        jrst    kret_zero
        skipn   proc_current_slot
        jrst    proc_wait_event
        move    2,file_table
        move    2,-2(2)                 ; packed process control word
        tlne    2,0116                  ; ALRM or pending INT/TERM/HUP
        jrst    kret_neg1
        trne    2,1                     ; fatal PIPE event
        jrst    kret_neg1
        movsi   4,PROC_WAIT_INTR_LH
        jrst    proc_wait_event_common

proc_wait_event:
        movsi   4,PROC_WAIT_EVENT_LH
proc_wait_event_common:
        skipe   (1)
        jrst    kret_zero
        skipn   proc_current_slot
        jrst    proc_wait_boot
        hrr     4,1                     ; wait class,,event address
        tlo     4,PROC_STATE_SLEEP
        move    1,proc_current_slot
        pushj   17,proc_runq_sleep_v348
        jumpe   5,proc_wait_event_result_v348
        setom   proc_sched_kick
        cono    0004,004002             ; only after atomic publication
proc_wait_event_result_v348:
        tlne    4,040000                ; INTR class, not internal EVENT
        jrst    proc_wait_intr_return
        jrst    kret_zero
proc_wait_boot:
        skipn   (1)
        jrst    proc_wait_boot
        jrst    kret_zero

proc_wait_intr_return:
        move    2,file_table
        move    2,-2(2)
        tlne    2,0116                  ; ALRM or pending INT/TERM/HUP
        jrst    kret_neg1
        trne    2,1                     ; fatal PIPE event
        jrst    kret_neg1
        jrst    kret_zero


/**
 * @brief Request an immediate software PI6 reschedule.
 *
 * Call only at an explicit suspendable boundary: a published wait,
 * completed job-control transition, RT release or syscall return.
 * A RUN executive continuation is otherwise not preemptible.
 */
proc_sched_resched_current:
        setom   proc_sched_kick
        cono    0004,004002
proc_sched_resume_v350:
        popj    17,

; int proc_wait_child(void)
; WAIT scans while executive code is non-preemptible.  If live children exist
; but none is reportable, arm a child wait and request PI6 immediately.
; Fatal events, including PIPE, must not arm a wait whose only wakeup
; would be a child completion that might never occur (v1773).
proc_wait_child:
        move    1,proc_current_slot
        jumpe   1,kret_neg1
        movsi   4,PROC_STATE_SLEEP+PROC_WAIT_CHILD_LH
        pushj   17,proc_runq_sleep_v348
        jumpe   5,proc_wait_intr_return
        pushj   17,proc_sched_resched_current
        jrst    proc_wait_intr_return

/**
 * @brief Wake every process sleeping on one kernel event word.
 * @param AC1 Event-word address.
 *
 * PI-safe. Swapped sleepers are included because logical sleep state remains
 * resident in the compact process descriptor.
 */
proc_wakeup_event:
        push    17,0
        push    17,2
        push    17,3
        push    17,4
        push    17,5
        push    17,6
        push    17,7                  ; proc_runq_add uses AC7; PI must preserve it
        movei   3,1
        move    2,proc_table
        addi    2,PROC_WORDS
proc_wakeup_scan:
        caml    3,proc_high_slot
        jrst    proc_wakeup_done
        hrrz    4,2(2)                 ; cheap scan filter, rechecked below
        came    1,4
        jrst    proc_wakeup_next
        pushj   17,proc_wakeup_match_v347
        jumpe   4,proc_wakeup_next
        .globl  proc_wakeup_after_runq  ; v849 trace of matched sleepers
proc_wakeup_after_runq:
        ; The RT owner regains preference immediately when its wait completes.
        ; Idle wakeups likewise request PI6 instead of waiting for a clock tick.
        camn    3,proc_rt_owner
        jrst    proc_wakeup_kick
        skipn   proc_current_slot
        jrst    proc_wakeup_kick
        jrst    proc_wakeup_next
proc_wakeup_kick:
        setom   proc_sched_kick
        cono    0004,004002
proc_wakeup_next:
        addi    2,PROC_WORDS
        aoja    3,proc_wakeup_scan
proc_wakeup_done:
        pop     17,7
        pop     17,6
        pop     17,5
        pop     17,4
        pop     17,3
        pop     17,2
        pop     17,0
        popj    17,

/**
 * @brief Complete one matching EVENT/INTR wait and publish queue membership.
 * AC1 event address, AC2 descriptor, AC3 slot; preserve AC1..AC3.
 * AC4 nonzero iff matched, AC0/5/6/7 scratch. A stopped waiter remains
 * stopped. A sleeping descriptor is not a queue member by policy.
 * Validate the complete original word inside the short PI-off window,
 * so a nested wakeup cannot overwrite a live sched RH or enqueue twice.
 * Keep the process table scan and all preparation interruptible.
 */
proc_wakeup_match_v347:
        move    7,2(2)                 ; original scheduler record
        hrrz    5,7
        camn    5,1
        jrst    proc_wakeup_class_v347
proc_wakeup_nomatch_v347:
        setz    4,
        popj    17,
proc_wakeup_class_v347:
        tlnn    7,PROC_WAIT_EVENT_LH    ; EVENT or INTR, not CHILD or RUN
        jrst    proc_wakeup_nomatch_v347
        hlrz    5,7
        andi    5,PROC_STATE_LH_MASK
        caie    5,PROC_STATE_SLEEP
        cain    5,PROC_STATE_STOP
        jrst    proc_wakeup_prepare_v347
        jrst    proc_wakeup_nomatch_v347
proc_wakeup_prepare_v347:
        hllz    4,7
        tlz     4,PROC_WAIT_LH_MASK+PROC_CPU_SLEEP_LH_MASK
        tlz     4,0100000               ; SLEEP -> RUN, STOP stays STOP
        coni    0004,0
        cono    0004,000400
        camn    7,2(2)
        jrst    proc_wakeup_publish_v347
        trne    0,000200
        cono    0004,000200
        jrst    proc_wakeup_match_v347
proc_wakeup_publish_v347:
        tlne    4,0400000
        jrst    proc_wakeup_stopped_v347
        hrr     4,proc_runq_head
        movem   4,2(2)
        movem   3,proc_runq_head
        jrst    proc_runq_commit_v347
proc_wakeup_stopped_v347:
        movem   4,2(2)
        jrst    proc_runq_unlock_v345

; Test-only written-stack high-water. Scan from the highest legal
; word down: a compiler may reserve a frame with untouched holes.
; AC3 is the deepest overwritten offset (zero for a clean stack),
; not the first untouched sentinel. Address canaries measure writes,
; not an entirely unwritten reservation made by changing AC17.
.if PROC_STACK_WATERMARK
        .globl  proc_stack_highwater
        .globl  kernel_idle_stack_highwater
proc_stack_watermark_scan:
        move    2,1
        addi    2,PROC_USTACK_BASE+PROC_KSTACK_WORDS
        movei   3,PROC_KSTACK_WORDS
proc_stack_watermark_loop:
        camn    2,(2)
        jrst    proc_stack_watermark_next
        jrst    proc_stack_watermark_done
proc_stack_watermark_next:
        subi    2,1
        sojg    3,proc_stack_watermark_loop
proc_stack_watermark_done:
        camle   3,proc_stack_highwater
        movem   3,proc_stack_highwater
        popj    17,

; The idle reservation includes its empty-stack base word, which
; is not a legal pushed word. The maximum usable depth is 0377.
kernel_idle_stack_watermark_scan:
        move    1,mach_kernel_stack_base
        move    2,1
        addi    2,KERNEL_IDLE_STACK_WORDS-1
        movei   3,KERNEL_IDLE_STACK_WORDS-1
kernel_idle_stack_watermark_loop:
        camn    2,(2)
        jrst    kernel_idle_stack_watermark_next
        jrst    kernel_idle_stack_watermark_done
kernel_idle_stack_watermark_next:
        subi    2,1
        sojg    3,kernel_idle_stack_watermark_loop
kernel_idle_stack_watermark_done:
        camle   3,kernel_idle_stack_highwater
        movem   3,kernel_idle_stack_highwater
        popj    17,

.endif

; Save a user-origin PI6 context.  AC1..AC3 and AC17 were already preserved by
; the common PI entry path; all other user ACs are still live here.
proc_save_user:
        move    1,proc_current_slot
        pushj   17,proc_uarea_slot
.if PROC_STACK_WATERMARK
        pushj   17,proc_stack_watermark_scan
.endif
        move    2,1                    ; common save area = user AC0..AC17
        movei   3,proc_save_user_tail
        jrst    proc_save_common

; Save a sleeping executive context.  User-preemption and sleeping-executive
; contexts cannot coexist for one process, so both states share AC0..AC17.
; The private kernel stack already carries the syscall's eventual user return.
proc_save_kernel:
        move    1,proc_current_slot
        pushj   17,proc_uarea_slot
.if PROC_STACK_WATERMARK
        pushj   17,proc_stack_watermark_scan
.endif
        move    2,1
        movei   3,proc_save_kernel_tail

; AC2 = destination AC0 base, AC3 = continuation.  PI entry already preserved
; AC1..AC3 and AC17 in low core, so those registers are free as copy scratch.
proc_save_common:
        movem   0,0(2)
        movei   0,4(2)
        hrli    0,4
        blt     0,016(2)              ; save contiguous AC4..AC16
        move    1,000032
        movem   1,1(2)
        move    1,000033
        movem   1,2(2)
        move    1,000055
        movem   1,3(2)
        move    1,pdp10_pi_sp_save+012
        movem   1,017(2)
        jrst    0(3)

proc_save_user_tail:
        move    1,pdp10_pi_level6
        movem   1,CTX_PC(2)
        move    1,mach_kernel_sp
        movem   1,CTX_KSP(2)
        popj    17,

proc_save_kernel_tail:
        move    1,pdp10_pi_level6
        movem   1,CTX_PC(2)
        move    1,mach_user_sp
        movem   1,CTX_M_USER_SP(2)
        move    1,mach_syscall_save
        movem   1,CTX_M_SYSCALL_SAVE(2)
        move    1,mach_kernel_sp
        movem   1,CTX_KSP(2)
        popj    17,

; Restore user ACs and PI return state for proc_current_slot.
proc_restore_user:
        ; proc_sched_restore_selected already supplies the selected u-area.
        move    2,1                    ; user AC-image base
        movei   3,proc_restore_user_tail
        jrst    proc_restore_pi_common

; Restore a previously sleeping executive context and its syscall globals.
proc_restore_kernel:
        move    2,1
        movei   3,proc_restore_kernel_tail

; AC2 = saved AC-image base, AC3 = context-specific continuation.  PI6 saved
; AC1..AC3/AC17 in low core before either path ran, so their image offsets are
; identical for user and sleeping-executive contexts.
proc_restore_pi_common:
        move    1,1(2)
        movem   1,000032
        move    1,2(2)
        movem   1,000033
        move    1,3(2)
        movem   1,000055
        move    1,017(2)
        movem   1,pdp10_pi_sp_save+012
        jrst    0(3)

proc_restore_user_tail:
        move    1,CTX_PC(2)
        movem   1,pdp10_pi_level6
        movei   1,PI6_SAVED_LOGICAL_V1
        iorm    1,mach_stack_state_v1  ; selected return uses logical AC17
        move    1,CTX_KSP(2)
        movem   1,mach_kernel_sp
        pushj   17,vm_activate_current
        move    1,proc_current_slot
        pushj   17,proc_uarea_slot
        move    2,1
        movei   3,PROC_FILE_TABLE_OFFSET(1)
        movem   3,file_table
        jrst    proc_restore_common

proc_restore_kernel_tail:
        move    1,CTX_PC(2)
        movem   1,pdp10_pi_level6
        movei   1,PI6_SAVED_LOGICAL_V1
        andcam  1,mach_stack_state_v1  ; selected return is physical
        setzm   CTX_PC(2)
        move    1,CTX_M_USER_SP(2)
        movem   1,mach_user_sp
        move    1,CTX_M_SYSCALL_SAVE(2)
        movem   1,mach_syscall_save
        move    1,CTX_KSP(2)
        movem   1,mach_kernel_sp
        ; A VM-less EXEC replacement or fatal-close continuation must not
        ; program an APR from VM_NONE. Selection already validated its
        ; private executive PC and transaction/fatal ownership.
        move    1,proc_current_ptr
        move    3,1(1)
        camn    3,[-1]                 ; vm_space_destroy publishes NONE=-1
        jrst    proc_restore_kernel_no_vm_v879
        trne    3,0777777
        jrst    proc_restore_kernel_apr_v879
        ; A zero-base fatal owner uses the existing separate admission.
        hlrz    3,(1)
        move    3,PROC_FDCTL_OFFSET(3)
        trne    3,PROC_FATAL_CLOSE_BIT
        jrst    proc_restore_kernel_no_vm_v879
proc_restore_kernel_apr_v879:
        pushj   17,vm_activate_current
proc_restore_kernel_no_vm_v879:
        move    1,proc_current_slot
        pushj   17,proc_uarea_slot
        move    2,1
        movei   3,PROC_FILE_TABLE_OFFSET(1)
        movem   3,file_table

; AC2 points at the saved AC0 image for either a user or sleeping-kernel
; context.  AC1..AC3 are PI-saved scratch and are restored by the PI return
; path, so only the live unsaved set is copied here.
proc_restore_common:
        movei   1,4
        hrli    1,4(2)
        blt     1,016                  ; restore contiguous AC4..AC16
        move    0,0(2)
        popj    17,

; Switch to the slot-0 executive idle loop when no resident user process runs.
proc_restore_idle:
        setzm   proc_current_slot
        setzm   proc_current_ptr
        setzm   file_table
        movei   1,proc_idle_loop
        movem   1,pdp10_pi_level6
        movei   1,PI6_SAVED_LOGICAL_V1
        andcam  1,mach_stack_state_v1
        move    1,mach_kernel_stack_base
        movem   1,pdp10_pi_sp_save+012
        movem   1,mach_kernel_sp
        popj    17,

; Software PI6 reschedule requested by proc_wait_event.  This is not a clock
; tick: save the sleeping executive continuation and select a runnable process
; without charging recent CPU or aging sleepers.
proc_sched_pi_resched:
        ; PI6 may preempt the lower-priority PI7 device path.  Never save or
        ; replace an executive continuation while PI7 is held: that
        ; continuation is the nested PI7 frame, not an ordinary process
        ; kernel context.  Abandoning it would resume user code with PI7 still
        ; held and permanently mask subsequent PI7 requests.
        coni    0004,1
        trne    1,000400               ; CONI PI: PIH level 7 = bit 0400
        popj    17,
        ; A logical AC17 with an executive saved PC is an unfinished
        ; user/kernel transition, not a suspendable kernel continuation.
        move    1,mach_stack_state_v1
        trnn    1,PI6_SAVED_LOGICAL_V1
        jrst    proc_sched_resched_safe_v1
        move    1,pdp10_pi_level6
        tlnn    1,010000
        popj    17,
proc_sched_resched_safe_v1:
        move    1,proc_current_slot
        jumpn   1,proc_sched_resched_process_v350
        ; Slot 0 is also used while KINIT still owns the bootstrap executive
        ; stack.  Only the permanent idle loop is a schedulable slot-0
        ; context; switching away from any other executive continuation would
        ; strand clk_pi_service's save frame on the old stack.
        hrrz    1,pdp10_pi_level6
        caige   1,proc_idle_loop
        popj    17,
        cail    1,proc_idle_loop_end
        popj    17,
        move    1,proc_sched_cursor
        trne    1,0400                  ; slot-0 swap service owns idle stack
        popj    17,
        jrst    proc_sched_resched_choose
proc_sched_resched_process_v350:
        move    1,pdp10_pi_level6
        tlne    1,010000
        jrst    proc_sched_resched_user_v350
        pushj   17,proc_sched_exec_allowed_v350
        jumpe   1,proc_sched_tick_fast_return
proc_sched_resched_save:
        pushj   17,proc_save_kernel
        jrst    proc_sched_resched_choose
proc_sched_resched_user_v350:
        pushj   17,proc_save_user
        .globl  proc_sched_resched_choose  ; v849 dispatch trace
proc_sched_resched_choose:
        setzm   proc_sched_kick         ; consume only on authorized dispatch
        ; A deferred timer frontier must be consumed on software PI6 as
        ; well as the clock-quantum path. Slot-0 swap I/O can defer the
        ; clock's scheduling half for many ticks; its explicit PI6 kick
        ; may be the first safe scheduling boundary after the deadline.
        ; Skip the call and stack traffic unless a frontier is due.
        move    7,proc_timer_next
        tlne    7,PROC_TIMER_DUE_LH
        pushj   17,proc_timer_service
        pushj   17,proc_sched_resched_select
        jrst    proc_sched_restore_selected

; Called once per qualified line-clock PI6 after the hardware clock flag is
; cleared.  User code is preemptible.  Ordinary executive code is not; only a
; process which explicitly sleeps can be switched while in the kernel.
proc_sched_pi_tick:
        ; Maintain the compact 17-bit monotonic epoch used by SYS_EXT_SLEEP.
        ; proc_timer_next carries ACTIVE in LH bit 400000, DUE in LH bit
        ; 200000, and the next deadline in RH.  The process table is scanned
        ; only after the exact frontier tick becomes due.
        aos     1,proc_timer_clock
        skipg   proc_swap_pressure_ticks
        jrst    proc_sched_pressure_clock_done
        sos     proc_swap_pressure_ticks
proc_sched_pressure_clock_done:
        skipn   2,proc_timer_next
        jrst    proc_sched_timer_done
        tlne    2,PROC_TIMER_DUE_LH
        jrst    proc_sched_timer_done
        xor     1,2                    ; compare only the low 17 deadline bits
        trne    1,PROC_TIMER_CLOCK_MASK
        jrst    proc_sched_timer_done
        movsi   2,PROC_TIMER_DUE_LH
        iorm    2,proc_timer_next
proc_sched_timer_done:
        ; A real PI6 clock tick may nest inside PI7.  Timekeeping above is
        ; safe, but a process switch is not: proc_save_kernel would save the
        ; nested PI7 continuation and proc_restore_* could return directly to
        ; user mode, leaving PI7 set in the hardware hold register forever.
        ; Defer only the scheduling decision; the next 60 Hz tick retries it
        ; after PI7 has dismissed normally.
        coni    0004,1
        trne    1,000400               ; CONI PI: PIH level 7 = bit 0400
        popj    17,
        skipn   proc_current_slot
        jrst    proc_sched_tick_idle_check
        jrst    proc_sched_tick_ready
proc_sched_tick_idle_check:
        ; proc_current_slot == 0 is ambiguous during bootstrap.  Permit a
        ; slot-0 context switch only when PI6 interrupted the real idle loop.
        ; KINIT and other bootstrap executive code must run to completion on
        ; the stack on which clk_pi_service saved AC2/AC3.
        hrrz    1,pdp10_pi_level6
        caige   1,proc_idle_loop
        popj    17,
        cail    1,proc_idle_loop_end
        popj    17,
.if PROC_STACK_WATERMARK
        pushj   17,kernel_idle_stack_watermark_scan
.endif
proc_sched_tick_idle:
        move    1,proc_timer_next
        tlne    1,PROC_TIMER_DUE_LH
        jrst    proc_sched_select
        move    1,proc_sched_cursor
        trne    1,0400                  ; do not preempt slot-0 swap I/O
        popj    17,
proc_sched_tick_ready:
        skipn   proc_sched_cursor
        popj    17,
        move    1,pdp10_pi_level6
        tlnn    1,010000
        jrst    proc_sched_exec_tick

        ; AC2 is already saved by clk_pi_service, so it is safe to use as the
        ; one-word quantum counter without saving the full user context.
        aos     2,proc_sched_deferred_ticks
        move    2,proc_rt_owner
        camn    2,proc_current_slot
        popj    17,                     ; RT owner: clock runs, no quantum switch
        skipn   proc_sched_kick         ; deferred wakeup at safe user boundary
        jrst    proc_sched_tick_timer_v350
        jrst    proc_sched_timer_save_user
proc_sched_tick_timer_v350:
        move    2,proc_timer_next
        tlne    2,PROC_TIMER_DUE_LH
        jrst    proc_sched_timer_quantum
        move    2,proc_sched_deferred_ticks
        caige   2,PROC_SCHED_QUANTUM_TICKS
        jrst    proc_sched_tick_fast_return
        jrst    proc_sched_timer_save_user
proc_sched_timer_quantum:
        movei   2,PROC_SCHED_QUANTUM_TICKS
        movem   2,proc_sched_deferred_ticks
proc_sched_timer_save_user:
        pushj   17,proc_save_user
        jrst    proc_sched_select
proc_sched_tick_fast_return:
        popj    17,
proc_sched_exec_tick:
        move    1,mach_stack_state_v1
        trne    1,PI6_SAVED_LOGICAL_V1
        popj    17,                    ; do not suspend a stack transition
        skipn   proc_current_slot
        jrst    proc_sched_select
        pushj   17,proc_sched_exec_allowed_v350
        jumpe   1,proc_sched_tick_fast_return
proc_sched_exec_switch:
        ; SLEEP and STOP both require a switch.  In particular, a real clock
        ; tick can coincide with a software reschedule request after TSTP;
        ; Consume that request only when dispatch is actually authorized.
        pushj   17,proc_save_kernel
proc_sched_select:
        setzm   proc_sched_kick         ; consume only on authorized dispatch
        pushj   17,proc_timer_service
        pushj   17,proc_sched_tick_select
        .globl  proc_sched_restore_selected ; v849 dispatch trace
proc_sched_restore_selected:
        movem   1,proc_current_slot
        jumpe   1,proc_restore_idle
        pushj   17,proc_slot_ptr
        movem   1,proc_current_ptr
        hlrz    1,(1)
        move    2,CTX_PC(1)
        tlne    2,010000               ; saved PI return is user mode
        jrst    proc_restore_user
        jrst    proc_restore_kernel

; AC1 = true only at an explicit executive suspension boundary or when
; a published SLEEP/STOP already requires dispatch. The caller has checked
; the saved executive stack and PI7 nesting. Keep a deferred asynchronous
; kick pending rather than suspending an arbitrary RUN syscall.
proc_sched_exec_allowed_v350:
        hrrz    1,pdp10_pi_level6
        caie    1,proc_sched_resume_v350
        jrst    proc_sched_exec_state_v350
proc_sched_exec_yes_v350:
        movei   1,1
        popj    17,
proc_sched_exec_state_v350:
        move    1,proc_current_slot
        pushj   17,proc_slot_ptr
        hlrz    1,2(1)
        andi    1,PROC_STATE_LH_MASK
        caie    1,PROC_STATE_SLEEP
        cain    1,PROC_STATE_STOP
        jrst    proc_sched_exec_yes_v350
        setz    1,
        popj    17,

; Service the due timer frontier after the interrupted process context has
; already been saved (or while slot 0 is idle).  AC0..AC7 are therefore free
; scratch here.  Expired stopped jobs lose only their timer wait; CONT still
; decides when they become runnable.
proc_timer_service:
        move    7,proc_timer_next
        tlne    7,PROC_TIMER_DUE_LH
        jrst    proc_timer_service_active
        popj    17,
proc_timer_service_active:
        hrrz    7,7                    ; frontier deadline
        hrrz    6,proc_timer_clock
        andi    6,PROC_TIMER_CLOCK_MASK
        sub     6,7
        andi    6,PROC_TIMER_CLOCK_MASK ; elapsed ticks since frontier
        setz    4,                     ; best future offset from frontier
        movei   1,1
        move    2,proc_table
        addi    2,PROC_WORDS
proc_timer_service_loop:
        caml    1,proc_high_slot
        jrst    proc_timer_service_done
        hrrz    3,2(2)
        trnn    3,PROC_TIMER_TAG_RH
        jrst    proc_timer_service_next
        andi    3,PROC_TIMER_CLOCK_MASK ; process deadline
        move    0,3
        sub     0,7
        andi    0,PROC_TIMER_CLOCK_MASK ; offset from old frontier
        camle   0,6                    ; deadline passed since frontier?
        jrst    proc_timer_service_future

        ; A timer-tagged process is either sleeping or job-control stopped.
        ; SLEEP(3) becomes RUN(2) by clearing state bit 0100000; STOP(6) keeps
        ; its state and merely loses the expired timer wait.
        move    3,2(2)
        tlz     3,PROC_WAIT_LH_MASK
        hllz    3,3                    ; clear deadline/wait channel
        tlz     3,PROC_CPU_SLEEP_LH_MASK
        tlnn    3,0400000              ; high state bit clear only for SLEEP
        tlz     3,0100000              ; SLEEP -> RUN
        movem   3,2(2)
        tlne    3,0400000              ; STOP remains off the run queue
        jrst    proc_timer_service_next
        ; The run-queue helper uses AC6/AC7 while checking membership.
        ; Preserve the active timer frontier across the wakeup insertion.
        push    17,6
        push    17,7
        pushj   17,proc_runq_add
        pop     17,7
        pop     17,6
        jrst    proc_timer_service_next

proc_timer_service_future:
        jumpe   4,proc_timer_service_best
        camge   0,4                    ; choose nearest offset from frontier
        jrst    proc_timer_service_best
        jrst    proc_timer_service_next
proc_timer_service_best:
        move    4,0
proc_timer_service_next:
        addi    2,PROC_WORDS
        aoja    1,proc_timer_service_loop

proc_timer_service_done:
        jumpe   4,proc_timer_service_none
        move    1,7
        add     1,4                    ; next absolute deadline
        andi    1,PROC_TIMER_CLOCK_MASK
        hrli    1,PROC_TIMER_ACTIVE_LH
        movem   1,proc_timer_next
        popj    17,
proc_timer_service_none:
        setzm   proc_timer_next
        popj    17,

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
        addi    012,PROC_WORDS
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
        andi    016,PROC_STATE_LH_MASK
        caie    016,PROC_STATE_SLEEP
        cain    016,PROC_STATE_STOP
        jrst    proc_swap_victim_state_ok
        caie    016,PROC_STATE_RUN
        jrst    proc_swap_victim_next

proc_swap_victim_state_ok:
        move    1,(012)                 ; meta
        trne    1,PROC_TRANSITION_RH
        jrst    proc_swap_victim_next
        trnn    1,0400000               ; PROC_F_UAREA in meta RH
        jrst    proc_swap_victim_next
        hlrz    1,1                     ; stable u-area base
        move    2,PROC_FDCTL_OFFSET(1)
        trne    2,PROC_USER_MAP_BIT
        jrst    proc_swap_victim_next
        trne    2,PROC_FATAL_CLOSE_BIT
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
        andi    1,PROC_STATE_LH_MASK
        caie    1,PROC_STATE_SLEEP
        cain    1,PROC_STATE_STOP
        jrst    proc_swap_victim_sleep_score

        move    016,015                 ; recent CPU penalty
        lsh     016,-6
        andi    016,PROC_CPU_LH_MASK
        move    1,015                   ; biased nice
        andi    1,PROC_NICE_LH_MASK
        add     016,1
        addi    016,01000
        caig    1,PROC_NICE_BIAS
        jrst    proc_swap_victim_consider
        subi    1,PROC_NICE_BIAS
        lsh     1,3                     ; *010
        add     016,1
        addi    016,02000
        jrst    proc_swap_victim_consider

proc_swap_victim_sleep_score:
        move    016,015
        lsh     016,-012                ; sleep age is LH bits 10..12
        andi    016,PROC_SLEEP_LH_MASK
        lsh     016,6                   ; *0100
        addi    016,04000
        move    1,015
        lsh     1,-015                  ; wait class is LH bits 13..14
        andi    1,PROC_WAIT_LH_FIELD_MASK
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
        addi    012,PROC_WORDS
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

        .globl  proc_idle_loop         ; v843 scheduler handoff trace
proc_idle_loop:
        ; Both timer-driven admission and this already-running idle
        ; loop must enforce the shared retry interval. Merely checking
        ; for a different tick would retry a permanently pinned u-area
        ; 60 times/second when no runnable user leaves slot 0.
        ; The timer epoch and capped backoff share the original word.
        move    2,proc_finish_last_tick_v881
        tlnn    2,0400000
        jrst    proc_idle_swap_v881   ; no deferred work, skip MM scan
        move    1,proc_timer_clock
        andi    1,PROC_TIMER_CLOCK_MASK
        hrrz    3,2                    ; epoch of previous attempt
        sub     1,3
        andi    1,PROC_TIMER_CLOCK_MASK ; wrapping elapsed interval
        hlrz    3,2
        andi    3,0377777             ; current shared retry delay
        jumpe   3,proc_idle_swap_v881 ; malformed zero delay: fail closed
        camge   1,3
        jrst    proc_idle_swap_v881   ; next retry not yet due
        move    1,proc_timer_clock
        andi    1,PROC_TIMER_CLOCK_MASK
        hrrm    1,proc_finish_last_tick_v881
        pushj   17,mach_pi_disable
        push    17,1
        cono    0004,01002             ; inhibit scheduler PI6 only
        move    2,(17)
        trne    2,000200
        cono    0004,000200           ; allow disk PI3/PI5
        ; Advance the existing interval BEFORE servicing owners.
        ; A new post-VM stage or another owner's first refusal may
        ; reset the shared epoch/delay during the scan. Advancing
        ; afterward would immediately double that fresh 020 delay
        ; to 040, violating first-refusal timing (v1765).
        pushj   17,proc_finish_backoff_advance_v885
        ; The reaper itself decides after scanning whether a retry is
        ; still pending. Clearing this bit here reset every persistent
        ; -4/-5 refusal to the initial 020-tick delay (v1102).
        pushj   17,proc_finish_service_v881
        move    3,1                   ; last deferred user now gone?
        pop     17,1
        jumpn   3,proc_exit_halt       ; do not reenable PI6 before HALT
        trne    1,000002
        cono    0004,02002
        ; Return control to runnable users immediately. Staying in
        ; slot 0 until the next hardware tick wastes a user quantum.
        setom   proc_sched_kick
        cono    0004,004002
proc_idle_swap_v881:
        ; Disk-backed swap-in must never run in PI context.  The scheduler
        ; marks the exact swapped winner in proc_sched_cursor.  Slot 0 services
        ; only that request, then asks PI6 to perform the normal context switch.
        move    1,proc_sched_cursor
        trnn    1,0400
        jrst    proc_idle_wait
        pushj   17,proc_swap_service_one
.if PROC_STACK_WATERMARK
        ; FULL executes on slot zero, outside the ordinary PI6 idle scan.
        pushj   17,kernel_idle_stack_watermark_scan
.endif
        setom   proc_sched_kick
        cono    0004,004002
proc_idle_wait:
        jrst    proc_idle_loop
proc_idle_loop_end:

/** Advance the existing interval before the retry scan, under PI6
 * inhibition. A first failure discovered during that scan can then
 * restore its own initial 020-tick interval without being doubled.
 */
        .globl  proc_finish_backoff_advance_v885
proc_finish_backoff_advance_v885:
        ; Increase the interval for already pending retry owners
        ; (16,32,64,...,512 ticks). A subsequent successful scan clears
        ; the pending bit and interval; new owners reset the epoch.
        move    4,proc_finish_last_tick_v881
        tlnn    4,0400000
        jrst    proc_finish_idle_clear_v885
        hlrz    4,4
        andi    4,0377777
        caige   4,01000
        lsh     4,1
        ori     4,0400000
        hrlm    4,proc_finish_last_tick_v881
        popj    17,
proc_finish_idle_clear_v885:
        hrrzs   proc_finish_last_tick_v881
        popj    17,

        .bss
; One shared clock-quantum delay, no per-process resident retry table.
proc_swap_pressure_ticks:
        .block 1
proc_timer_clock:
        .block 1
proc_timer_next:
        .block 1
proc_finish_last_tick_v881:
        .block 1
.if KINIT_STACK_WATERMARK
        .globl  kinit_stack_highwater
.endif
.if PROC_STACK_WATERMARK
proc_stack_highwater:
        .long   0
kernel_idle_stack_highwater:
        .long   0
.endif
.if KINIT_STACK_WATERMARK
kinit_stack_highwater:
        .long   0
.endif

; PDP-6 private low core. KINIT clears it before interrupts and
; publishes the permanent idle stack during the late handoff.
        .ifdef DAIMOS_KA10
mach_kernel_stack_base:
        .block 1
        .else
        .equ mach_kernel_stack_base,000061
        .endif

        .data
        .globl  proc_comm_words
proc_comm_words:
        .word   0636741606045          ; SIXBIT /SWAPPE/
        .word   0515651640000          ; SIXBIT /INIT  /
        .word   0656345620000          ; SIXBIT /USER  /

        .text
; AC1 = exiting scoped owner. Runs only after VM destruction, before
; u-area release. Non-sleeping scan; never remotely close a child's FILE.
; All children inherited scope at RUN publication. A zombie therefore
; represents a fully finished subtree. A SIDL discard retains the slot
; until its own exact rollback succeeds. Return 1 while any live child
; remains, to reuse the existing post-VM finalizer retry clock.
proc_scope_drain_v152:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        move    010,1
        movei   011,1
        move    012,proc_table
        addi    012,PROC_WORDS
        setz    013,
proc_scope_scan_v152:
        caml    011,proc_high_slot
        jrst    proc_scope_done_v152
        move    1,2(012)
        lsh     1,-041
        jumpe   1,proc_scope_next_v152
        move    2,(012)
        lsh     2,-010
        andi    2,0377
        came    2,010
        jrst    proc_scope_next_v152
        cain    1,4
        jrst    proc_scope_reap_v152
        movei   013,1
        ; Unpublished or transitioning children must retain ownership.
        cain    1,1
        jrst    proc_scope_next_v152
        move    2,(012)
        trne    2,PROC_TRANSITION_RH
        jrst    proc_scope_next_v152
        trnn    2,0400000
        jrst    proc_scope_next_v152
        hlrz    2,2
        jumpe   2,proc_scope_next_v152
        move    3,PROC_FDCTL_OFFSET(2)
        trne    3,PROC_FATAL_CLOSE_BIT
        jrst    proc_scope_next_v152
        move    1,011
        move    2,012
        pushj   17,proc_scope_queue_v152
        jrst    proc_scope_next_v152
proc_scope_reap_v152:
        setzm   (012)
        setom   1(012)
        setzm   2(012)
proc_scope_next_v152:
        addi    012,PROC_WORDS
        aoja    011,proc_scope_scan_v152
proc_scope_done_v152:
        pushj   17,proc_trim_high
        move    1,013
        pop     17,013
        pop     17,012
        pop     17,011
        pop     17,010
        popj    17,

        .text
; Explicit lifetime cancellation, not generic event delivery. Authority
; is the exact direct-parent relation plus the irreversible scoped bit
; established at RUN. Ordinary PID/PGRP permissions are unchanged.
; A scoped child cannot detach that lifetime by changing domain/UID.
; Return 0 when queued or already terminal, -2 for temporary transition,
; -1 for invalid/unowned/unmarked live child. No remote FILE close.
proc_scope_cancel_v153:
        jumpe   2,kret_neg1
        caml    2,proc_high_slot
        jrst    kret_neg1
        move    7,2
        move    1,2
        pushj   17,proc_slot_ptr
        move    6,1
        move    3,(6)
        lsh     3,-010
        andi    3,0377
        came    3,proc_current_slot
        jrst    kret_neg1
        move    3,2(6)
        lsh     3,-041
        jumpe   3,kret_neg1
        cain    3,4
        jrst    kret_zero             ; already reaped resources
        cain    3,1
        jrst    kret_neg1             ; unpublished RUN, not caller's PID
        move    4,(6)
        trnn    4,0400000
        jrst    kret_neg1
        hlrz    5,4
        jumpe   5,kret_neg1
        skipge  PROC_CRED_OFFSET(5)
        jrst    proc_scope_cancel_owned_v153
        jrst    kret_neg1
proc_scope_cancel_owned_v153:
        move    3,PROC_FDCTL_OFFSET(5)
        trne    3,PROC_FATAL_CLOSE_BIT
        jrst    kret_zero
        trnn    4,PROC_TRANSITION_RH
        jrst    proc_scope_cancel_queue_v153
        move    3,PROC_FINALIZE_OFFSET(5)
        tlnn    3,PROC_FINALIZE_MARK_LH
        jrst    proc_scope_cancel_busy_v153
        jrst    kret_zero             ; terminal finalizer already owns EXIT
proc_scope_cancel_busy_v153:
        movni   1,2
        popj    17,
proc_scope_cancel_queue_v153:
        move    1,7
        move    2,6
        jrst    proc_scope_queue_v152
