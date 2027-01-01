/**
 * @file dsk_io.s
 * @brief Resident PDP-6 Type 270 disk controller and request scheduler.
 *
 * Type 136 DCT ownership/state lives in fixed KCORE storage_router.s. This
 * optional MRES contains only disk-specific PI leaves, one-sector transfer
 * setup, a bounded two-request-per-unit elevator queue, and a five-second
 * active-transfer watchdog. The shared router is the sole generic PI3/PI5
 * entry point.
 *
 * Runtime requests use three-word descriptors on caller kernel stacks. The
 * active-request word packs a 300-tick watchdog countdown in its left half and
 * the 18-bit descriptor pointer in its right half. Each dsk_queue word packs
 * q0 in the left half and q1 in the right half, avoiding separate queue-node
 * storage. dsk_current_cyl keeps only the raw cylinder field for each unit.
 */

        .globl mfsdev_io_in
        .globl mfsdev_io_out
        .globl mfsdev_storage_errors
        .text
        .globl dsk_pi_handler
        .globl dsk_dct_handler
        .globl dsk_watchdog_tick
        .globl dsk_enqueue
        .globl dsk_queue
        .globl dsk_current_cyl
        .globl dsk_read_sector
        .globl dsk_write_sector
        .globl dsk_boot_timeout
        .globl dsk_start_active
        .globl dsk_active_request
        .globl dsk_address_wait
        .globl dsk_address_adt_datao
        .globl dsk_address_idle

        .equ DSK_TIMEOUT_TICKS,0454     ; 300 ticks at 60 Hz
        .equ DSK_TIMEOUT_NEG_RH,0777324
        .equ DSK_IDS,0400000
        .equ DSK_SNA,0200000
        .equ DSK_ADT,0100000
        .equ DSK_DFR,0040000
        .globl pdp10_pi_dispatch_done
        .globl storage_state
        .globl storage_iowd
        .globl storage_count
        .globl kret_ok
        .globl kret_zero
        .globl kret_one
        .globl kret_neg5
        .globl kret_busy
        .globl proc_table
        .globl proc_current_slot
        .globl proc_wait_event
        .globl storage_request_init
        .globl proc_wakeup_event

/**
 * @brief Service the Type 270 PI5 status/idle/error leaf.
 * @return Does not return normally; jumps to pdp10_pi_dispatch_done.
 *
 * AC1 and AC2 are scratch here because the storage router's direct completion
 * path restores interrupted ACs rather than resuming generic PI fanout. Runtime
 * idle completion sets the request event to +1 and accounts the operation;
 * boot completion converts the negative storage_state code to 3/4 for the
 * polling path. Controller errors fail the active request or set boot state 7.
 */
dsk_pi_handler:
        coni 0270,1
        trne 1,001777
        jrst dsk_pi_error
        trne 1,0400000
        jrst dsk_pi_idle
        trnn 1,040000
        jrst pdp10_pi_dispatch_done
        move 2,storage_state
        addi 2,3
        jumpe 2,dsk_pi_start_read
        cono 0200,003403
        cono 0270,002105
        jrst pdp10_pi_dispatch_done
dsk_pi_start_read:
        cono 0200,004003
        cono 0270,001105
        jrst pdp10_pi_dispatch_done

dsk_pi_idle:
        cono 0270,0
        skipn 2,dsk_active_request
        jrst dsk_pi_boot_done
        aos 1,2(2)
        move 1,1(2)
        aos @dsk_account_table(1)       ; operation 0=read, 1=write
        hrrz 1,dsk_active_request
        setzm storage_state
        setzm dsk_active_request
        addi 1,2
        pushj 017,proc_wakeup_event
        jrst pdp10_pi_dispatch_done
dsk_pi_boot_done:
        movns storage_state
        jrst pdp10_pi_dispatch_done

dsk_pi_error:
        cono 0270,030200
        cono 0200,0
        skipn dsk_active_request
        jrst dsk_pi_boot_error
        pushj 017,dsk_fail_runtime
        jrst pdp10_pi_dispatch_done
dsk_pi_boot_error:
        movei 2,7
        movem 2,storage_state
        jrst pdp10_pi_dispatch_done

/**
 * @brief Service the Type 136 PI3 final-word/drain sequence.
 * @return Does not return normally; jumps to pdp10_pi_dispatch_done.
 *
 * Reads end the sector immediately. Writes require two additional DCT drain
 * acknowledgements before END/CLEAR because the Type 270 pipeline still owns
 * buffered words. dsk_dct_select is a one-word self-patched state jump.
 */
dsk_dct_handler:
dsk_dct_select:
        jrst dsk_dct_count_done

dsk_dct_count_done:
        move 2,storage_state
        addi 2,3
        jumpe 2,dsk_dct_read_done
        movei 1,dsk_dct_write_ack1
        hrrm 1,dsk_dct_select
        move 1,000047
        movem 1,000046
        jrst pdp10_pi_dispatch_done

dsk_dct_write_ack1:
        movei 1,dsk_dct_write_ack2
        hrrm 1,dsk_dct_select
        jrst pdp10_pi_dispatch_done
dsk_dct_write_ack2:
dsk_dct_read_done:
        cono 0270,030115
        cono 0200,0
        jrst pdp10_pi_dispatch_done

dsk_fail_runtime:
        hrrz 1,dsk_active_request
        setzm storage_state
        setzm dsk_active_request
dsk_fail_descriptor:
        aos mfsdev_storage_errors+2   ; DSK0
        setom 2(1)
        addi 1,2
        jrst proc_wakeup_event

/**
 * @brief Age and fail the single active Type 270 request after five seconds.
 *
 * CLK calls this at 60 Hz even while slot-0 swap service suppresses scheduler
 * preemption. The left half of dsk_active_request is the remaining tick count;
 * its right half is the request descriptor pointer and is unchanged by ADDM.
 */
dsk_watchdog_tick:
        skipn dsk_active_request
        popj 017,
        ; PI3/PI5 can interrupt the PI6 clock. Claim the countdown
        ; atomically, then recheck the descriptor before ageing it.
        ; A completion which won that race must not be aged or failed.
        coni 0004,2
        cono 0004,000400
        skipn dsk_active_request
        jrst dsk_watchdog_restore
        movsi 1,-1
        addm 1,dsk_active_request
        hlrz 1,dsk_active_request
        jumpn 1,dsk_watchdog_restore
dsk_watchdog_timeout:
        ; END/CLR request real controller termination, not a fake IDS.
        ; Stop DCT before releasing the stack-resident descriptor.
        cono 0270,030200
        cono 0200,0
        pushj 017,dsk_fail_runtime
dsk_watchdog_restore:
        trne 2,000200
        cono 0004,000200
        popj 017,

/**
 * @brief Build the direct PI3 transfer instruction and -count,,buffer-1 IOWD.
 * @param AC2 Buffer address; @param AC3 word count (normally 0200).
 * @return storage_iowd and low-memory DCT vector prepared; AC4 clobbered.
 */
dsk_setup_read:
        move 4,dsk_dct_blki
        jrst dsk_setup_common
dsk_setup_write:
        move 4,dsk_dct_blko
dsk_setup_common:
        movem 4,000046
        movei 4,dsk_dct_count_done
        hrrm 4,dsk_dct_select
        subi 2,1
        movn 4,3
        hrl 2,4
        movem 2,storage_iowd
        popj 017,
dsk_dct_blki:
        blki 0200,storage_iowd
dsk_dct_blko:
        blko 0200,storage_iowd

; Submit one raw disk-sector read with AC1 hardware address and AC2 buffer.
dsk_read_sector:
        setz 4,
        jrst dsk_sector_request

; Submit one raw disk-sector write through the shared boot/runtime path.
dsk_write_sector:
        movei 4,1
dsk_sector_request:
        skipn proc_table
        jrst dsk_boot_request

dsk_runtime_request:
        add 017,kconst_3_3
        pushj 017,storage_request_init
        movei 1,-2(017)
dsk_runtime_submit:
        ; Slot 0 performs synchronous swap I/O on the permanent idle stack.
        ; PI6 is suppressed while that service is active, so it must not put
        ; its request into the ordinary queue and then depend on a sleeping
        ; process resuming to dispatch it.  Drain older requests in order,
        ; then start the slot-0 descriptor directly and poll its event word.
        skipn proc_current_slot
        jrst dsk_runtime_slot0
        skipe dsk_active_request
        jrst dsk_runtime_queue
        skipe storage_state
        jrst dsk_runtime_busy
        ; An IRQ can finish the old active request before its caller
        ; dispatches the queue. Do not bypass those older descriptors.
        pushj 017,dsk_dispatch
        jumpn 1,dsk_runtime_queue
        movei 1,-2(017)
        pushj 017,dsk_start_active
        jrst dsk_runtime_wait
dsk_runtime_queue:
        movei 1,-2(017)
        pushj 017,dsk_enqueue
        jumpl 1,dsk_runtime_submit_fail
        ; Close the completion/enqueue race: if the active request completed
        ; between the test above and enqueue, immediately promote the queued
        ; request before this process sleeps.
        pushj 017,dsk_dispatch
dsk_runtime_wait:
        movei 1,(017)
        pushj 017,proc_wait_event
        pushj 017,dsk_dispatch
        jrst dsk_runtime_finish

dsk_runtime_slot0:
        pushj 017,dsk_dispatch
        ; A positive result requires another scan even if the active
        ; request completed between the dispatch return and this test.
        jumpn 1,dsk_runtime_slot0
        movei 1,-2(017)
        pushj 017,dsk_start_active
dsk_runtime_slot0_wait:
        skipn (017)
        jrst dsk_runtime_slot0_wait
dsk_runtime_finish:
        move 1,(017)
        sub 017,kconst_3_3
        sojn 1,kret_neg5
        popj 017,
dsk_runtime_busy:
        hrroi 1,0777775
dsk_runtime_submit_fail:
        sub 017,kconst_3_3
        popj 017,

/**
 * @brief Insert a runtime descriptor into its unit's two-entry elevator queue.
 * @param AC1 Descriptor address; descriptor word 0 contains rawaddr,,buffer.
 * @return AC1 = 0, or STORAGE_E_BUSY when both pending slots are occupied.
 *
 * q0 is the left-half descriptor pointer and is ordered nearest at/above the
 * current cylinder; q1 is the later right-half request. No queue node storage
 * exists beyond the four packed dsk_queue words.
 */
dsk_enqueue:
        hlrz 2,(1)
        move 4,2
        lsh 4,-020
        hlrz 5,dsk_queue(4)
        jumpe 5,dsk_enqueue_first
        hrrz 6,dsk_queue(4)
        jumpn 6,kret_busy
        hrrm 1,dsk_queue(4)
        move 6,dsk_current_cyl(4)
        sub 2,6
        andi 2,0177700
        hlrz 7,(5)
        sub 7,6
        andi 7,0177700
        caml 2,7
        jrst dsk_enqueue_ok
        hrlm 1,dsk_queue(4)
        hrrm 5,dsk_queue(4)
dsk_enqueue_ok:
        jrst kret_zero
dsk_enqueue_first:
        hrlm 1,dsk_queue(4)
        jrst dsk_enqueue_ok

; AC1=0 only after observing an empty queue and no active owner.
; AC1=1 means retry later, even if an IRQ has since completed the I/O.
dsk_dispatch:
        skipe dsk_active_request
        jrst kret_one
        skipe storage_state
        jrst kret_one
        hrlzi 4,0777774             ; AOBJN count -4, unit index 0
dsk_dispatch_scan:
        hlrz 1,dsk_queue(4)
        jumpn 1,dsk_dispatch_found
        aobjn 4,dsk_dispatch_scan
        jrst kret_zero
dsk_dispatch_found:
        hrlzs 2,dsk_queue(4)          ; promote q1 RH -> q0 LH, clear q1
        pushj 017,dsk_start_active
        ; Admission can fail synchronously without an interrupt.
        ; Drain the remaining older waiters before a slot-0 caller
        ; starts its own request; otherwise q1 can be stranded.
        skipe dsk_active_request
        jrst kret_one
        jrst dsk_dispatch

/** @brief Decode AC1 descriptor, arm watchdog state, and start one sector. */
dsk_start_active:
        ; Normal executive code is not scheduler-preemptible; no
        ; outstanding driver owns storage_state here. The shared clock
        ; can run while the controller drains a previous READ. A stuck
        ; WRITE must fail this descriptor without DATAO or DCT setup.
        move 4,1
        hlrz 1,(4)
        hrrz 2,(4)
        pushj 017,dsk_address_wait
        jrst dsk_address_fail
        move 5,1
        lsh 5,-020
        move 6,1
        andi 6,0177700
        movem 6,dsk_current_cyl(5)
        move 6,4
        movei 3,0200
        skipe 1(4)
        jrst dsk_start_write
        pushj 017,dsk_setup_read
        hrroi 3,0777775
        jrst dsk_start_go
dsk_start_write:
        pushj 017,dsk_setup_write
        hrroi 3,0777774
dsk_start_go:
        hrli 6,DSK_TIMEOUT_TICKS
        movem 6,dsk_active_request
        movem 3,storage_state
        cono 0270,000125
        jrst kret_zero
dsk_address_fail:
        move 1,4
        jrst dsk_fail_descriptor

dsk_boot_request:
        skipe storage_state
        jrst kret_busy
        pushj 017,dsk_address_wait
        jrst kret_neg5
        ; Separate transfer deadline: address admission may have
        ; consumed part of its own bounded wait.
        hrroi 5,DSK_TIMEOUT_NEG_RH
        movem 5,storage_count
        movei 3,0200
        jumpe 4,dsk_boot_read
        pushj 017,dsk_setup_write
        hrroi 3,0777774
        jrst dsk_boot_start
dsk_boot_read:
        pushj 017,dsk_setup_read
        hrroi 3,0777775
dsk_boot_start:
        movem 3,storage_state
        cono 0270,000125
dsk_wait:
        move 1,storage_state
        jumpge 1,dsk_boot_result
        skipn storage_count
        jrst dsk_boot_timeout
        jrst dsk_wait
; Claim timed-out polled I/O under PI exclusion; preserve a completion that
; won the race.
dsk_boot_timeout:
        ; Claim the outstanding request atomically against PI3/PI5.
        ; A completion that won the race remains authoritative.
        coni 0004,4
        cono 0004,000400
        move 1,storage_state
        jumpge 1,dsk_boot_timeout_restore
        ; END/CLR terminate the command according to the controller
        ; protocol; they do not manufacture an idle state. Disable
        ; controller and DCT interrupts before releasing ownership.
        cono 0270,030200
        cono 0200,0
        movei 1,7
        movem 1,storage_state
        aos mfsdev_storage_errors+2
dsk_boot_timeout_restore:
        trne 4,000200
        cono 0004,000200
dsk_boot_result:
        setzm storage_count
        caie 1,7
        jrst dsk_wait_done
        setzm storage_state
        jrst    kret_neg5
dsk_wait_done:
        aos @dsk_account_table-3(1)     ; completed sector request
        setzm storage_state
        jrst kret_ok

/**
 * @brief Submit a raw address, proving it was accepted before any command.
 * @param AC1 Raw Type-270 address; AC2 and AC4 preserved, AC5 scratch.
 * @return Skip on accepted DATAO; ordinary return on 300-tick timeout.
 *
 * H-270 pp. 2-11, 3-10/11 and Fig. 3-1: IDS is quiescent, but ADT
 * alternates with DFR until a command arrives. A legal CONI sample
 * does not guarantee that the following DATAO in ADT is accepted.
 * In ADT require the new address's SNA phase (43 us after ADS);
 * if DFR appears instead, retry. Do not send a transfer command to
 * the previous address. Wait through PTA/ADS rather than repeatedly
 * issuing DATAO while the new address is being selected.
 * The line clock bounds the whole admission, including retries.
 */
dsk_address_wait:
        hrroi 5,DSK_TIMEOUT_NEG_RH
        movem 5,storage_count
dsk_address_poll:
        coni 0270,5
        trne 5,DSK_IDS
        jrst dsk_address_idle
        trnn 5,DSK_ADT
        jrst dsk_address_retry
; Submit in ADT phase and confirm SNA before accepting the new address.
dsk_address_adt_datao:
        datao 0270,1
dsk_address_confirm:
        coni 0270,5
        trne 5,DSK_SNA
        jrst dsk_address_ready
        trne 5,DSK_DFR
        jrst dsk_address_retry
        skipn storage_count
        popj 017,
        jrst dsk_address_confirm
dsk_address_retry:
        skipn storage_count
        popj 017,
        jrst dsk_address_poll
; Submit the address in the stable IDS phase and return with the admission
; skip.
dsk_address_idle:
        datao 0270,1
dsk_address_ready:
        setzm storage_count
        aos (017)
        popj 017,

dsk_account_table:
        .word mfsdev_io_in+016
        .word mfsdev_io_out+016

        .bss
/** Active request: watchdog ticks in LH, 18-bit descriptor pointer in RH. */
dsk_active_request: .block 1
/** Last serviced raw cylinder field for each of four physical units. */
dsk_current_cyl: .block 4
/** Four packed two-entry queues: q0 descriptor in LH, q1 descriptor in RH. */
dsk_queue: .block 4
