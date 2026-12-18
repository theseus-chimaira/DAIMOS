/**
 * @file syscall_info.s
 * @brief Fixed PROCINFO gateway and MEMINFO query implementation.
 * MEMINFO reuses its destination fields as temporary filesystem request
 * storage. Its resident-word immediate and optional MEMFS call are
 * patched by KINIT/MINIT, so the body remains fixed.
 */
        .text
        .globl  kret_zero
        .globl  kret_neg1
        .globl  file_table
        .globl  proc_table
        .globl  proc_slots
        .globl  proc_high_slot
        .globl  proc_comm_words
        .globl  sys_memfs_usage_call
        .globl  mm_core_words
        .globl  mm_extents
        .globl  mm_extent_count

        .equ    MM_TYPE_PROCESS,1
        .equ    MM_TYPE_PACKED_PROCESS,4
        .equ    PROC_WORDS,3
        .equ    PROC_UAREA_WORDS,0510
        .equ    PROC_STATE_LH_MASK,0700000
        .equ    PROC_UAREA_RH,0400000
        .equ    PROC_TRANSITION_RH,0200000
        .equ    PROC_BRK_OFFSET,0507
        .equ    STARTUP_WORDS,02000
        .equ    RUN_MAX_ARGC,030
        .equ    RUN_MAX_ENVC,020
        .equ    RUN_MAX_ARG_CHARS,0146

        .globl  sys_procinfo
        .globl  mfs_procinfo_entry
; Fixed PROCINFO gateway; returns -1 until the optional resident implementation is bound.
sys_procinfo:
; MonitorFS alias of the fixed PROCINFO gateway at the same instruction word.
mfs_procinfo_entry:
        jrst    kret_neg1

/**
 * @brief Fill runtime memory, MEMFS, process-slot, and file-slot counters.
 * @param AC1 Validated sys_meminfo pointer.
 * @return Zero; unavailable optional MEMFS statistics are reported as zero.
 */
        .globl  sys_meminfo
sys_meminfo:
        move    2,1                    ; validated info pointer
        move    3,mm_core_words
        movem   3,(2)
        .globl  sys_resident_words_immediate
; KINIT-patched immediate carrying the installed resident word count for MEMINFO.
sys_resident_words_immediate:
        movei   3,0
        movem   3,1(2)
; Reuse info[2..8] as the seven-word filesystem request.  These fields are
; filled with their final values after the optional MEMFS call returns.
        setzm   2(2)
        movei   1,3(2)
        hrli    1,2(2)
        blt     1,010(2)
        movei   1,2(2)
        push    17,2                    ; MRES calls may clobber AC2
; Optional MEMFS usage query patch slot; failure yields zero MEMFS counters.
sys_memfs_usage_call:
        pushj   17,kret_neg1
        pop     17,2                    ; restore struct sys_meminfo pointer
        jumpn   1,sys_meminfo_no_memfs
        move    4,3(2)
        move    5,4(2)
        jrst    sys_meminfo_have_memfs
sys_meminfo_no_memfs:
        movei   4,0
        movei   5,0
sys_meminfo_have_memfs:
        ; Commit MEMFS results before reusing AC4 as an index register.
        movem   4,3(2)
        movem   5,4(2)
        ; The filesystem MRES request reuses words 2..8, including
        ; file_slots_used at word 7. Count FILEs only after that BLT.
        movei   1,0                    ; count active FILE slots in place
        move    3,file_table
        movei   4,020                   ; FILE_NFILE = 16 (octal 020)
sys_meminfo_file_loop:
        skipe   (3)
        addi    1,1
sys_meminfo_file_next:
        addi    3,2
        sojg    4,sys_meminfo_file_loop
        movem   1,7(2)
        ; Snapshot occupied slots, stable u-areas and physical user extents.
        ; Preserve the previous PI6 enable state, as in the MM allocator.
        ; Device PI remains enabled; there is no blocking call in this scan.
        coni    0004,5
        cono    0004,01002
        movei   1,0                    ; physical process words
        movei   3,0                    ; occupied logical slots
        movei   6,0                    ; slot index
        move    4,proc_table           ; process pointer; AC4 is caller-scratch
sys_meminfo_proc_loop:
        caml    6,proc_high_slot
        jrst    sys_meminfo_proc_done
        hlrz    7,2(4)
        andi    7,PROC_STATE_LH_MASK
        jumpe   7,sys_meminfo_proc_next
        addi    3,1
        move    7,(4)
        trne    7,PROC_UAREA_RH
        addi    1,PROC_UAREA_WORDS      ; stable u-area remains while swapped
sys_meminfo_proc_next:
        addi    4,PROC_WORDS
        aoja    6,sys_meminfo_proc_loop
sys_meminfo_proc_done:
        movem   3,5(2)
        ; MM is authoritative for physical user ownership. Both source and
        ; destination are real allocations while a restore is in progress.
        ; Kernel-dynamic u-areas were counted above; never count other types.
        move    6,mm_extent_count
        jumple  6,sys_meminfo_mm_done
        movei   4,mm_extents
sys_meminfo_mm_loop:
        hlrz    7,1(4)
        andi    7,7                     ; ignore owner and pin bits
        hlrz    3,(4)                   ; physical span size
        caie    7,MM_TYPE_PROCESS
        cain    7,MM_TYPE_PACKED_PROCESS
        add     1,3
        addi    4,2
        sojg    6,sys_meminfo_mm_loop
sys_meminfo_mm_done:
        movem   1,2(2)
        trne    5,000002
        cono    0004,02002              ; restore PI6 only if previously on
        move    3,proc_slots
        movem   3,6(2)
        movei   3,020                   ; same FILE_NFILE as the scan
        movem   3,010(2)
        jrst    kret_zero
