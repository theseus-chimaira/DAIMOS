/**
 * @file clk_io.s
 * @brief Resident PDP-6 APR 60 Hz monotonic-clock interrupt service.
 *
 * KINIT probes the APR clock and copies this file's MRES package into permanent
 * memory only when the clock is usable.  The package then remains resident for
 * the life of the kernel: it owns the monotonic tick counter, clears each APR
 * clock flag, advances storage timeouts, and enters the scheduler once per
 * qualified tick.  Software PI6 requests use the same entry to reschedule a
 * sleeping process without fabricating elapsed time.
 *
 * APR and the line clock share one PDP-6 PIA.  The Type 340 display may attach
 * a post-service hook to the clock handler, but the CLK handler itself remains
 * the registered PI6 owner.  The generic PI dispatcher keeps its span cursor
 * in AC2 and its level-return address in AC3; clk_pi_service preserves both in
 * resident words because scheduler work may change the active kernel stack.
 */
        .text
        .globl clk_pi_handler
        .globl clk_pi_tail
        .globl clk_pi_post_handler
        .globl clk_pi_service
        .globl clk_tick_count
        .globl pdp10_pi_handler_return
        .globl proc_sched_pi_tick
        .globl proc_sched_pi_resched
        .globl proc_sched_kick
        .globl storage_clock_tick
        .globl pdp10_pi_level6
        .globl pdp10_pi_sp_save
        .globl mach_kernel_sp
        .globl mach_stack_state
        .globl proc_fatal_close_current

        .equ APR_ST_CLOCK,0001000
        .ifdef DAIMOS_KA10
        .equ APR_ST_FAULTS,0270000
        .equ APR_CO_CLEAR_FAULTS,0470000
        .else
        .equ APR_ST_FAULTS,0230000
        .equ APR_CO_CLEAR_FAULTS,0430000
        .endif
        .equ APR_CO_RUNTIME,002006
        .equ SYS_WAIT_EVENT_TERM,0400001

/**
 * @brief PI6 handler entry registered by CLK MINIT.
 *
 * @return Does not return normally; control jumps to pdp10_pi_handler_return.
 *
 * AC1 may be clobbered.  AC2 and AC3 are preserved by clk_pi_service because
 * the common PI dispatcher still owns them.  AC17 is the active kernel stack.
 */
clk_pi_handler:
        pushj 017,clk_pi_service
; MINIT-patchable post-service hook, normally continuing to the PI return
; tail.
clk_pi_post_handler:
        jrst clk_pi_tail
; Default clock-handler continuation to the common PI return.
clk_pi_tail:
        jrst pdp10_pi_handler_return

/**
 * @brief Service a possible APR clock event or software PI6 reschedule request.
 *
 * @return Returns to the caller through AC17 with AC2 and AC3 unchanged.
 *
 * The routine is also called by the optional DPY clock wrapper when a Type 340
 * is installed. A set APR clock flag denotes a real 60 Hz tick: increment
 * clk_tick_count, clear/re-enable the
 * hardware flag, advance storage timers, and run the scheduler tick path.
 * The scheduler consumes a pending kick only at an authorized dispatch.
 * Without a clock flag, a nonzero
 * proc_sched_kick requests an immediate reschedule only; it must not increment
 * time, age sleepers, or charge a quantum.
 *
 * AC1 may be clobbered by the called services.  AC2/AC3 live in dedicated
 * resident save words because the generic PI dispatcher requires them to
 * survive every handler and the scheduler may switch kernel stacks.
 */
clk_pi_service:
        ; AC2/AC3 belong to the compact PI dispatcher, not to the scheduler.
        ; Do not preserve them on AC17: proc_sched_pi_tick may select another
        ; process/kernel-stack context before returning here.  PI6 cannot nest
        ; itself, so one resident save pair is sufficient and remains valid
        ; across any such scheduling decision.
        movem 2,clk_pi_saved_ac2
        movem 3,clk_pi_saved_ac3
        coni 0000,1
        trne 1,APR_ST_FAULTS
        jrst clk_pi_fault
        trnn 1,APR_ST_CLOCK
        jrst clk_pi_kick
clk_pi_tick:
        aos clk_tick_count
        cono 0000,003006
        pushj 017,storage_clock_tick
        pushj 017,proc_sched_pi_tick
        jrst clk_pi_service_done

; Both paths leave a rejected asynchronous kick pending. Only the scheduler
; consumes it at dispatch, including a coincident clock tick.
clk_pi_kick:
        skipn proc_sched_kick
        jrst clk_pi_service_done
        pushj 017,proc_sched_pi_resched
clk_pi_service_done:
        move 3,clk_pi_saved_ac3
        move 2,clk_pi_saved_ac2
        popj 017,

/*
 * APR faults share the line-clock PIA on PDP-6.  Clear NXM, protected/illegal
 * address, and pushdown overflow while preserving PI6 and clock enable.  The
 * interrupted-mode bit in the PI save word decides whether the condition is
 * a userspace fault or an executive/kernel fault.
 */
clk_pi_fault:
        cono 0000,APR_CO_CLEAR_FAULTS+APR_CO_RUNTIME
        move 1,pdp10_pi_level6
        tlnn 1,010000
        jrst clk_pi_kernel_fault

        /*
         * Dismiss PI6 normally before tearing down the process.  The PI return
         * is redirected to an executive trampoline and restores the process's
         * private kernel stack rather than its user stack.  The trampoline can
         * then perform ordinary fatal-process cleanup outside PI context.
         */
        movei 1,clk_pi_user_fault_exit
        movem 1,pdp10_pi_level6
        move 1,mach_kernel_sp
        movem 1,pdp10_pi_sp_save+012
        movei 1,0100                    ; PI6 now returns to a physical stack
        andcam 1,mach_stack_state

        /* Preserve elapsed time if the APR clock flag arrived simultaneously. */
        coni 0000,1
        trnn 1,APR_ST_CLOCK
        jrst clk_pi_service_done
        jrst clk_pi_tick

/* PI6 has been dismissed and AC17 is the process-private executive stack. */
clk_pi_user_fault_exit:
        movei 1,SYS_WAIT_EVENT_TERM
        jrst proc_fatal_close_current

/* Executive APR faults indicate a kernel defect or failed hardware state. */
clk_pi_kernel_fault:
        halt
        jrst clk_pi_kernel_fault

        .bss
/** The single clock counter is in the fixed KCORE gateway, not this MRES. */
/** PI6 dispatcher cursor saved across scheduler/storage service calls. */
clk_pi_saved_ac2:
        .block 1
/** PI6 level-return stub saved across scheduler/storage service calls. */
clk_pi_saved_ac3:
        .block 1
