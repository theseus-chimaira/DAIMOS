/**
 * @file syscall_procinfo_v20261211_32.s
 * @brief Read-only process diagnostic in pinned MonitorFS MRES.
 *
 * Startup COMM reads the PDP-6 contiguous VM physical base. Future
 * segmented/paged backends need bounded VM reads instead.
 * The public sys_procinfo gateway is fixed and bound during MINIT.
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
        .globl  mfs_procinfo_v20261211_32
mfs_procinfo_v20261211_32:
        jumpl   1,kret_neg1
        caml    1,proc_slots
        jrst    kret_neg1
        move    4,1                    ; preserve slot
        move    5,1
        imuli   5,3                    ; 3 * slot
        add     5,proc_table           ; AC5 -> struct proc
        hlrz    3,2(5)
        andi    3,PROC_STATE_LH_MASK
        jumpe   3,kret_neg1       ; FREE slots are not processes
        movem   4,(2)                  ; pid is the process-table slot
        move    3,(5)
        ldb     6,[POINT 8,3,27]
        movem   6,1(2)                 ; parent slot
        ldb     6,[POINT 3,2(5),2]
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
        hlrz    4,(5)                  ; packed initial floor and span
        move    5,4
        andi    4,0776000
        andi    5,01777
        lsh     5,1
        jumpe   5,sys_procinfo_comm     ; stackless XIP
        caml    5,4
        jrst    sys_procinfo_comm
        hlrz    6,6
        camle   4,6
        jrst    sys_procinfo_comm
        add     6,7                    ; physical allocation end
        camle   6,mm_core_words
        jrst    sys_procinfo_comm
        ; The startup area is writable user RAM. Validate the counts,
        ; logical pointer and complete record before following any of it.
        movn    5,5
        add     5,4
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
        cail    4,6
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
