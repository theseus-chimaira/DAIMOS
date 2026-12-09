/**
 * @file syscall_info.s
 * @brief Compact generic PROCINFO and MEMINFO query implementations.
 *
 * These routines inspect packed process/file/MM state without depending on
 * PDP-6 trap mechanics, so the source intentionally has no machine suffix.
 * MEMINFO reuses its destination fields as a temporary filesystem request to
 * avoid a resident scratch buffer.
 *
 * v1605: sys_procinfo_user_comm still reads startup strings directly from
 * the PDP-6 vm_state RH physical base. This is a VM-backend dependency,
 * not generic process policy. A future KI10 implementation must use
 * bounded VM reads (possibly across page boundaries), and a KA10 variant
 * must select the correct segment. Keep current direct path until then.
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

/**
 * @brief Fill one sys_procinfo record for a live process-table slot.
 * @param AC1 Slot/PID.
 * @param AC2 Validated result pointer.
 * @return Zero or -1 for an invalid/FREE slot.
 */
        .globl  sys_procinfo
sys_procinfo:
        caml    1,proc_slots
        jrst    kret_neg1
        move    4,1                    ; preserve slot
        move    5,1
        lsh     5,1
        add     5,4                    ; 3 * slot
        add     5,proc_table           ; AC5 -> struct proc
        hlrz    3,2(5)
        andi    3,PROC_STATE_LH_MASK
        jumpe   3,kret_neg1       ; FREE slots are not processes
        movem   4,(2)                  ; pid is the process-table slot
        move    3,(5)
        move    6,3
        lsh     6,-010
        andi    6,0377
        movem   6,1(2)                 ; parent slot
        hlrz    6,2(5)
        lsh     6,-017
        andi    6,07
        movem   6,2(2)                 ; logical scheduler state
        hlrz    6,1(5)
        ; VM_SPACE_NONE (-1) after EXIT is not a 0777777-word VM.
        ; Preserve real logical sizes and report zero for zombies.
        cain    6,0777777
        setz    6,
        movem   6,3(2)                 ; logical user words
        move    3,proc_comm_words+2    ; fallback USER
        jumpe   4,sys_procinfo_swapper
        caie    4,1
        jrst    sys_procinfo_user_comm
        move    3,proc_comm_words+1
        jrst    sys_procinfo_comm
sys_procinfo_swapper:
        move    3,proc_comm_words
        jrst    sys_procinfo_comm

; Ordinary process names are already present as basename(argv[0]) in the
; live startup image.  Reconstruct the first SIXBIT word directly instead of
; spending one permanent word per process on a duplicate COMM field.
sys_procinfo_user_comm:
        move    6,1(5)                 ; logical words,,VM image base
        ; vm_space_destroy publishes VM_SPACE_NONE (-1) for zombies.
        ; A negative descriptor has no readable startup image.
        jumpl   6,sys_procinfo_comm
        hrrz    7,6
        jumpe   7,sys_procinfo_comm    ; swapped/unavailable image: USER
        ; BRK changes the allocation, not the original startup location.
        ; Read the stable initial floor from the u-area, not current VM end.
        ; A transitioning descriptor can carry escrow metadata instead.
        move    1,(5)
        trnn    1,PROC_UAREA_RH
        jrst    sys_procinfo_comm
        trne    1,PROC_TRANSITION_RH
        jrst    sys_procinfo_comm
        hlrz    5,1
        jumpe   5,sys_procinfo_comm
        addi    5,PROC_BRK_OFFSET
        caml    5,mm_core_words
        jrst    sys_procinfo_comm
        hlrz    4,(5)                  ; immutable initial VM floor
        caige   4,STARTUP_WORDS
        jrst    sys_procinfo_comm
        trne    4,STARTUP_WORDS-1      ; APR-aligned, no escrow bits
        jrst    sys_procinfo_comm
        hlrz    6,6
        camle   4,6
        jrst    sys_procinfo_comm
        add     6,7                    ; physical allocation end
        camle   6,mm_core_words
        jrst    sys_procinfo_comm
        ; The startup area is writable user RAM. Validate the counts,
        ; logical pointer and complete record before following any of it.
        move    5,4
        subi    5,STARTUP_WORDS
        add     5,7                    ; physical argc,,envc word
        hlrz    1,(5)
        jumpe   1,sys_procinfo_comm
        caile   1,RUN_MAX_ARGC
        jrst    sys_procinfo_comm
        hrrz    6,(5)
        caile   6,RUN_MAX_ENVC
        jrst    sys_procinfo_comm
        add     1,6
        skipn   6                      ; envp NULL slot only when envc != 0
        jrst    sys_procinfo_arg_table
        aoj     1,
sys_procinfo_arg_table:
        addi    1,1                    ; skip metadata and pointer table
        add     1,5                    ; first possible physical record
        move    6,1(5)                 ; logical argv[0] pointer
        tlne    6,0777777
        jrst    sys_procinfo_comm
        add     6,7
        camge   6,1
        jrst    sys_procinfo_comm
        add     4,7                    ; exclusive physical startup end
        caml    6,4
        jrst    sys_procinfo_comm
        move    7,6
        move    6,(7)                  ; complete counted record header
        jumple  6,sys_procinfo_comm
        caile   6,RUN_MAX_ARG_CHARS
        jrst    sys_procinfo_comm
        sub     4,7
        subi    4,1                    ; available payload words
        imuli   4,6
        camge   4,6
        jrst    sys_procinfo_comm
        move    0,[POINT 6,1(7)]       ; ILDB pointer before first SIXBIT char
        setz    3,                     ; COMM accumulator
        setz    4,                     ; basename chars retained, max six
sys_procinfo_comm_scan:
        ildb    1,0
        caie    1,017                  ; SIXBIT '/'
        jrst    sys_procinfo_comm_char
        setz    3,                     ; a later component is the basename
        setz    4,
        jrst    sys_procinfo_comm_next
sys_procinfo_comm_char:
        caige   4,6
        jrst    sys_procinfo_comm_append
        jrst    sys_procinfo_comm_next
sys_procinfo_comm_append:
        lsh     3,6
        ior     3,1
        aoj     4,
sys_procinfo_comm_next:
        sojg    6,sys_procinfo_comm_scan
        jumpn   4,sys_procinfo_pad
        move    3,proc_comm_words+2    ; empty basename: USER
        jrst    sys_procinfo_comm
sys_procinfo_pad:
        movei   1,6
        sub     1,4
        imuli   1,6
        lsh     3,0(1)                 ; pad short names with SIXBIT spaces
sys_procinfo_comm:
        movem   3,4(2)
        jrst    kret_zero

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
        skipn   (3)
        jrst    sys_meminfo_file_next
        addi    1,1
sys_meminfo_file_next:
        addi    3,2
        sojg    4,sys_meminfo_file_loop
        movem   1,7(2)
        ; Count occupied slots and resident process+u-area words.
        movei   1,0                    ; resident process words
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
        hrrz    7,1(4)
        jumpe   7,sys_meminfo_proc_next
        hlrz    7,1(4)
        ; VM_SPACE_NONE (-1) marks an EXITed child awaiting WAIT.
        ; Its all-ones high half must not inflate PROCESS-WORDS.
        cain    7,0777777
        jrst    sys_meminfo_proc_next
        add     1,7
sys_meminfo_proc_next:
        addi    4,PROC_WORDS
        aoja    6,sys_meminfo_proc_loop
sys_meminfo_proc_done:
        movem   1,2(2)
        movem   3,5(2)
        move    3,proc_slots
        movem   3,6(2)
        movei   3,020                   ; same FILE_NFILE as the scan
        movem   3,010(2)
        jrst    kret_zero
