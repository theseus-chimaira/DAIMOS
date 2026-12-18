/**
 * @file kcore_pi_pdp6.s
 * @brief Minimal resident PDP-6 priority-interrupt runtime.
 *
 * The seven PDP-6 PI levels enter through fixed low-core JSR vectors installed
 * by MINIT.  Each entry saves AC1, AC2, AC3, and AC17 before dispatching the
 * registered resident handlers for that level.  AC1..AC3 are private to the
 * interrupt ABI; all other accumulators are left untouched by the dispatcher.
 * Separate save cells for every level make higher-priority nesting safe even
 * while a lower level is in its handler or return path.
 *
 * Low-core AC save layout:
 *   PI1: AC1=020 AC2=021 AC3=043
 *   PI2: AC1=022 AC2=023 AC3=045
 *   PI3: AC1=024 AC2=025 AC3=036
 *   PI4: AC1=026 AC2=027 AC3=051
 *   PI5: AC1=030 AC2=031 AC3=053
 *   PI6: AC1=032 AC2=033 AC3=055
 *   PI7: AC1=034 AC2=035 AC3=057
 *
 * AC17 is saved in pdp10_pi_sp_save at even offsets 0,2,...,014.  The unused
 * odd words of that table are deliberately overlaid with process globals to
 * avoid permanent BSS waste; the return calculation can only address even
 * offsets.  MINIT directly patches each level entry and same-level handler
 * continuation, so no resident handler table or span interpreter is needed.
 *
 * AC17 ownership is independent of the processor mode: a monitor UUO
 * changes mode before its entry can switch stacks. The same window exists
 * on user return and during nested PI entry/return. A packed resident word
 * records logical-stack ownership (bit 0) and each held level's saved
 * ownership (bits 1..7). On entry select the physical stack BEFORE clearing
 * bit 0; on return restore bit 0 BEFORE restoring AC17. The intermediate
 * physical stack is the empty mach_kernel_sp, so a higher interrupt may
 * safely select it again. XORM changes both bits in one instruction.
 * Executive locations 040 and 041 remain reserved for the user-UUO trap.
 */

        .text
        .globl pdp10_pi_handler_return
        .globl pdp10_pi_dispatch_done
        .globl pdp10_pi_level1
        .globl pdp10_pi_level1_dispatch_jump
        .globl pdp10_pi_level2
        .globl pdp10_pi_level2_dispatch_jump
        .globl pdp10_pi_level3
        .globl pdp10_pi_level3_dispatch_jump
        .globl pdp10_pi_level4
        .globl pdp10_pi_level4_dispatch_jump
        .globl pdp10_pi_level5
        .globl pdp10_pi_level5_dispatch_jump
        .globl pdp10_pi_level6
        .globl pdp10_pi_level6_dispatch_jump
        .globl pdp10_pi_level7
        .globl pdp10_pi_level7_dispatch_jump
        .globl pdp10_pi_sp_save
        .globl mach_kernel_sp
        .globl mach_stack_state

/** @brief PI level 1 entry; saves AC1..AC3/AC17 and dispatches its span. */
pdp10_pi_level1:
        .word 0
        movem 1,000020
        movem 2,000021
        movem 3,000043
        movem 17,pdp10_pi_sp_save+0
        move 1,mach_stack_state
        trnn 1,1
        jrst pi_stack_ready_1
        move 17,mach_kernel_sp
        movei 1,03
        xorm 1,mach_stack_state
pi_stack_ready_1:
        move 1,pdp10_pi_level1
        movei 3,pdp10_pi_return_level1
; PI1 handler-chain entry patched by MINIT; unbound returns directly.
pdp10_pi_level1_dispatch_jump:
        jrst pdp10_pi_dispatch_done
/** @brief PI level 2 entry; saves AC1..AC3/AC17 and dispatches its span. */
pdp10_pi_level2:
        .word 0
        movem 1,000022
        movem 2,000023
        movem 3,000045
        movem 17,pdp10_pi_sp_save+2
        move 1,mach_stack_state
        trnn 1,1
        jrst pi_stack_ready_2
        move 17,mach_kernel_sp
        movei 1,05
        xorm 1,mach_stack_state
pi_stack_ready_2:
        move 1,pdp10_pi_level2
        movei 3,pdp10_pi_return_level2
; PI2 handler-chain entry patched by MINIT; unbound returns directly.
pdp10_pi_level2_dispatch_jump:
        jrst pdp10_pi_dispatch_done
/** @brief PI level 3 entry; shared completion path for the block-data channel. */
pdp10_pi_level3:
        .word 0
        movem 1,000024
        movem 2,000025
        movem 3,000036
        movem 17,pdp10_pi_sp_save+4
        move 1,mach_stack_state
        trnn 1,1
        jrst pi_stack_ready_3
        move 17,mach_kernel_sp
        movei 1,011
        xorm 1,mach_stack_state
pi_stack_ready_3:
        move 1,pdp10_pi_level3
        movei 3,pdp10_pi_return_level3
; PI3 handler-chain entry patched by MINIT; unbound returns directly.
pdp10_pi_level3_dispatch_jump:
        jrst pdp10_pi_dispatch_done
/** @brief PI level 4 entry; saves AC1..AC3/AC17 and dispatches its span. */
pdp10_pi_level4:
        .word 0
        movem 1,000026
        movem 2,000027
        movem 3,000051
        movem 17,pdp10_pi_sp_save+6
        move 1,mach_stack_state
        trnn 1,1
        jrst pi_stack_ready_4
        move 17,mach_kernel_sp
        movei 1,021
        xorm 1,mach_stack_state
pi_stack_ready_4:
        move 1,pdp10_pi_level4
        movei 3,pdp10_pi_return_level4
; PI4 handler-chain entry patched by MINIT; unbound returns directly.
pdp10_pi_level4_dispatch_jump:
        jrst pdp10_pi_dispatch_done
/** @brief PI level 5 entry; saves AC1..AC3/AC17 and dispatches its span. */
pdp10_pi_level5:
        .word 0
        movem 1,000030
        movem 2,000031
        movem 3,000053
        movem 17,pdp10_pi_sp_save+010
        move 1,mach_stack_state
        trnn 1,1
        jrst pi_stack_ready_5
        move 17,mach_kernel_sp
        movei 1,041
        xorm 1,mach_stack_state
pi_stack_ready_5:
        move 1,pdp10_pi_level5
        movei 3,pdp10_pi_return_level5
; PI5 handler-chain entry patched by MINIT; unbound returns directly.
pdp10_pi_level5_dispatch_jump:
        jrst pdp10_pi_dispatch_done
/** @brief PI level 6 entry; saves AC1..AC3/AC17 and dispatches its span. */
pdp10_pi_level6:
        .word 0
        movem 1,000032
        movem 2,000033
        movem 3,000055
        movem 17,pdp10_pi_sp_save+012
        move 1,mach_stack_state
        trnn 1,1
        jrst pi_stack_ready_6
        move 17,mach_kernel_sp
        movei 1,0101
        xorm 1,mach_stack_state
pi_stack_ready_6:
        move 1,pdp10_pi_level6
        movei 3,pdp10_pi_return_level6
; PI6 handler-chain entry patched by MINIT; unbound returns directly.
pdp10_pi_level6_dispatch_jump:
        jrst pdp10_pi_dispatch_done
/** @brief PI level 7 entry; saves AC1..AC3/AC17 and dispatches its span. */
pdp10_pi_level7:
        .word 0
        movem 1,000034
        movem 2,000035
        movem 3,000057
        movem 17,pdp10_pi_sp_save+014
        move 1,mach_stack_state
        trnn 1,1
        jrst pi_stack_ready_7
        move 17,mach_kernel_sp
        movei 1,0201
        xorm 1,mach_stack_state
pi_stack_ready_7:
        move 1,pdp10_pi_level7
        movei 3,pdp10_pi_return_level7
; PI7 handler-chain entry patched by MINIT; unbound returns directly.
pdp10_pi_level7_dispatch_jump:
        jrst pdp10_pi_dispatch_done

/* Compatibility name for terminal handlers.  Shared-level handlers instead
 * branch through their MINIT-patched local continuation tail. */
pdp10_pi_handler_return:
pdp10_pi_dispatch_done:
pdp10_pi_return_common:

        ; AC3 names a two-word-stride return stub.  Its offset therefore equals
        ; the even save-table offset for this level, allowing one common
        ; AC17/AC1/AC2 restore before the level-specific AC3/PI dismissal.
        move 2,3
        subi 2,pdp10_pi_return_level1
        ; Restore the saved logical-stack flag before AC17. A nested PI
        ; between these instructions selects the empty private stack.
        move 1,2
        lsh 1,-1
        move 1,pi_stack_return_masks(1)
        tdne 1,mach_stack_state
        xorm 1,mach_stack_state
        move 17,pdp10_pi_sp_save(2)
        move 1,000020(2)
        move 2,000021(2)
        jrst (3)

pdp10_pi_return_level1:
        move 3,000043
        jrst 012,@pdp10_pi_level1
pdp10_pi_return_level2:
        move 3,000045
        jrst 012,@pdp10_pi_level2
pdp10_pi_return_level3:
        move 3,000036
        jrst 012,@pdp10_pi_level3
pdp10_pi_return_level4:
        move 3,000051
        jrst 012,@pdp10_pi_level4
pdp10_pi_return_level5:
        move 3,000053
        jrst 012,@pdp10_pi_level5
pdp10_pi_return_level6:
        move 3,000055
        jrst 012,@pdp10_pi_level6
        .globl pdp10_pi_return_level7
; Restore PI7's saved AC3 and dismiss the held level via its saved
; PC/flags.
pdp10_pi_return_level7:
        move 3,000057
        jrst 012,@pdp10_pi_level7

; Mask bit zero and the saved ownership bit for the matching PI level.
pi_stack_return_masks:
        .word 03
        .word 05
        .word 011
        .word 021
        .word 041
        .word 0101
        .word 0201

        .bss
; Bit 0: AC17 is logical, or at the empty physical stack transition.
; Bits 1..7: saved logical ownership for active PI levels 1..7.
mach_stack_state:
        .block 1
/** AC17 save slots at even offsets; odd offsets are safely reusable globals. */
pdp10_pi_sp_save:
        .block 1                       ; PI1 stack slot, offset 0
        .globl proc_table
; Managed-core base of the three-word process descriptor array.
proc_table:
        .block 1                       ; unreachable PI offset 1
        .block 1                       ; PI2 stack slot, offset 2
        .globl proc_slots
; Allocated descriptor capacity, including the reserved slot zero.
proc_slots:
        .block 1                       ; unreachable PI offset 3
        .block 1                       ; PI3 stack slot, offset 4
        .globl proc_high_slot
; Exclusive descriptor scan bound; trailing FREE slots are excluded.
proc_high_slot:
        .block 1                       ; unreachable PI offset 5
        .block 1                       ; PI4 stack slot, offset 6
        .globl proc_current_slot
; Current process slot; zero denotes idle or bootstrap context.
proc_current_slot:
        .block 1                       ; unreachable PI offset 7
        .block 1                       ; PI5 stack slot, offset 010
        .globl proc_sched_cursor
; Previous selection slot in low eight bits; octal 0400 marks pending slot-
; zero swap service.
proc_sched_cursor:
        .block 1                       ; unreachable PI offset 011
        .block 1                       ; PI6 stack slot, offset 012
        .globl proc_sched_kick
; Deferred reschedule request, consumed only at an authorized dispatch
; boundary.
proc_sched_kick:
        .block 1                       ; unreachable PI offset 013
        .block 1                       ; PI7 stack slot, offset 014
        .globl proc_sched_deferred_ticks
; Clock ticks accumulated until the scheduler can charge the current
; context.
proc_sched_deferred_ticks:
        .block 1
        .globl proc_runq_head
; Head slot of the runnable chain, zero when empty.
proc_runq_head:
        .block 1
        .globl proc_rt_owner
; Slot holding the real-time scheduling lease, zero when unowned.
proc_rt_owner:
        .block 1
        .globl proc_current_ptr
; Cached descriptor address of the current non-idle process.
proc_current_ptr:
        .block 1

        .text
/**
 * @brief Save global PI state and disable priority interrupts.
 *
 * @return AC1 receives the CONI PI state word.
 * @clobber AC1.
 *
 * CONO PI,0400 clears only the global PI enable.  Individual level-enable
 * bits remain unchanged, allowing mach_pi_restore() to restore just the prior
 * global on/off state after a short kernel critical section.
 */
        .globl mach_pi_disable
        .globl mach_pi_restore
mach_pi_disable:
        coni 0004,1
        cono 0004,000400
        popj 017,

/**
 * @brief Restore the saved global PI enable state.
 *
 * @param AC1 CONI PI state returned by mach_pi_disable().
 * @return Preserves AC1 and all other accumulators.
 *
 * State bit 000200 means PI was globally enabled.  If it was clear, return
 * without touching PI state; otherwise re-enable the global PI gate.  The
 * individual level-enable bits are never rewritten.
 */
mach_pi_restore:
        trne 1,000200
        cono 0004,000200
        popj 017,
