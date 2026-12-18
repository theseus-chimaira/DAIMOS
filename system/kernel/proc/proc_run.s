; proc_run.s -- compact resident RUN construction for PDP-6.
;
; RUN is implemented here rather than keeping the boot-time C constructor
; resident.  The three-word process descriptor remains the permanent table
; cost.  The child u-area contains explicit descriptor inheritance state.
;
; C ABI entry:
;   AC1 = physical address of struct sys_run
;   AC2 = user words available from AC1 through end of user extent
; Return AC1 = child PID/slot, or -1.

        .equ    PROC_WORDS,3
        .equ    PROC_STATE_LH_MASK,0700000
        .equ    PROC_SCHED_SIDL_LH,0100024
        .equ    PROC_SCHED_SRUN_LH,0200024
        .equ    PROC_F_UAREA_RH,0400000
        .equ    PROC_UAREA_WORDS,0510
        .equ    PROC_FDCTL_OFFSET,024
        .equ    PROC_FILE_CWD_OFFSET,025
        .equ    PROC_FILE_TABLE_OFFSET,026
        .equ    PROC_CRED_OFFSET,066
        .equ    PROC_USTACK_BASE,070
        .equ    PROC_SWAP_BACKING_OFFSET,0506
        .equ    PROC_UAREA_OWNER_BASE,01000
        .equ    MM_TYPE_KERNEL_DYNAMIC,3
        .equ    RUN_VERSION,2
        .equ    RUN_MIN_WORDS,010
        .equ    RUN_FIXED_WORDS,6
        .equ    RUN_MAX_FDMAP,020
        .equ    RUN_MAX_ARGC,030        ; SYS_RUN_ARG_MAX (including argv[0])
        .equ    RUN_MAX_ENVC,020
        .equ    RUN_MAX_PATH_CHARS,0146
        .equ    RUN_MAX_ARG_CHARS,0146
        .equ    PROC_TTY_COUNT,025
        .equ    PROC_ROOT_RESERVED_SLOTS,2

        .text
        .globl  proc_run_block
        ; v845: zero-word native RUN admission failure tracing.
        .globl  proc_run_bad
        .globl  proc_run_claimed_bad
        .globl  proc_run_mm_bad
        .globl  proc_run_exec_bad
        .globl  proc_run_startup_failed
        .globl  proc_run_slot_next
        .globl  proc_table
        .globl  proc_slots
        .globl  proc_high_slot
        .globl  proc_current_slot
        .globl  file_table
        .globl  exec_load_process
        .globl  mm_alloc_aligned
        .globl  fs_zero_words
        .globl  file_commit_refs
        .globl  proc_slot_discard
        .globl  proc_child_hierarchy
        .globl  proc_scope_id
        .globl  proc_tty_records
        .globl  proc_runq_add
        .globl  vm_space_startup
        .globl  sixbit_record_words

; Validate and execute a RUN launch block; publish the child only after image, hierarchy and FILE setup.
proc_run_block:
        ; Seven-word frame: six saved ACs plus validated records pointer.
        add     17,kconst_7_7
        movei   0,-6(17)
        hrli    0,010
        blt     0,-1(17)
        move    010,1
        move    011,2

        jumpe   010,proc_run_bad
        skipn   proc_table
        jrst    proc_run_bad
        skipn   proc_current_slot
        jrst    proc_run_bad
        caige   011,RUN_MIN_WORDS
        jrst    proc_run_bad
        hlrz    3,(010)
        caie    3,RUN_VERSION
        jrst    proc_run_bad
        hrrz    3,(010)
        caige   3,RUN_MIN_WORDS
        jrst    proc_run_bad
        camle   3,011
        jrst    proc_run_bad
        move    011,3

        ; Every scalar count is a nonnegative 18-bit value.
        move    3,3(010)
        tlne    3,0777777
        jrst    proc_run_bad
        caile   3,RUN_MAX_FDMAP
        jrst    proc_run_bad
        move    3,4(010)
        tlne    3,0777777
        jrst    proc_run_bad
        caile   3,RUN_MAX_ARGC
        jrst    proc_run_bad
        move    3,5(010)
        tlne    3,0777777
        jrst    proc_run_bad
        caile   3,RUN_MAX_ENVC
        jrst    proc_run_bad

        ; Validate path and all inline startup records within the mapped block.
        move    7,010
        add     7,011
        movei   014,RUN_FIXED_WORDS(010)
        ; RUN_MIN_WORDS exceeds RUN_FIXED_WORDS, so path begins before end.
        move    1,014
        movei   2,1
        pushj   17,sixbit_record_words
        jumpe   1,proc_run_bad
        move    015,014
        add     015,1
        camle   015,7
        jrst    proc_run_bad
        movem   015,(17)               ; validated argv/environment start

        ; Upper halves were rejected above; both counts are pure RH values.
        move    5,4(010)
        add     5,5(010)
proc_run_record_scan:
        jumpe   5,proc_run_records_done
        caml    015,7
        jrst    proc_run_bad
        move    1,015
        setz    2,
        pushj   17,sixbit_record_words
        jumpe   1,proc_run_bad
        add     015,1
        camle   015,7
        jrst    proc_run_bad
        sojg    5,proc_run_record_scan
proc_run_records_done:
        hrrz    4,3(010)
        add     4,015
        came    4,7
        jrst    proc_run_bad

        ; Count exact startup storage, excluding the path and FD map.
        move    4,015
        sub     4,(17)
        add     4,4(010)
        add     4,5(010)
        aoj     4,                     ; argc,,envc word
        skipn   5(010)
         jrst    proc_run_stack_counted
        aoj     4,                     ; environment terminator
proc_run_stack_counted:
        hrlm    4,(17)                 ; startup words,,records pointer

        ; Keep the highest slots available to UID 0 so an ordinary account
        ; cannot consume every process descriptor and lock out administration.
        ; No quota state is needed: non-root allocation simply stops before
        ; the reserved tail of the already-bounded process table.
        move    011,proc_slots
        move    4,file_table
        ldb     4,[POINT 9,040(4),17]  ; UID9 only
        jumpe   4,proc_run_slot_limit_ready
        subi    011,PROC_ROOT_RESERVED_SLOTS
proc_run_slot_limit_ready:
        movei   012,1
        move    013,proc_table
        addi    013,PROC_WORDS
proc_run_slot_loop:
        move    4,2(013)
        tlne    4,PROC_STATE_LH_MASK
        jrst    proc_run_slot_next
        pushj   17,proc_run_id_in_use
        jumpn   1,proc_run_slot_next
        move    4,proc_current_slot
        lsh     4,010
        movem   4,(013)
        setzm   1(013)
        movsi   4,PROC_SCHED_SIDL_LH
        movem   4,2(013)
        movei   4,1(012)
        camle   4,proc_high_slot
        movem   4,proc_high_slot
        jrst    proc_run_slot_found
; Advance the free-slot search past unavailable IDs; fail at the slot limit.
proc_run_slot_next:
        addi    013,PROC_WORDS
        aos     012
        caml    012,011
        jrst    proc_run_bad
        jrst    proc_run_slot_loop

; Return nonzero if the candidate slot in AC12 is still a live scope ID.
; Derive lifetime from compact process/TTY state; allocate no permanent table.
proc_run_id_in_use:
        movei   4,1                    ; first user slot
        move    3,proc_table
        addi    3,PROC_WORDS
proc_run_id_scan:
        caml    4,proc_high_slot
        jrst    proc_run_id_tty_begin
        ldb     2,[POINT 8,(3),35]     ; process group
        camn    2,012
        jrst    kret_one
        move    1,3
        pushj   17,proc_scope_id        ; packed domain,,session in RH
        move    2,1
        andi    2,0377
        camn    2,012
        jrst    kret_one
        ldb     1,[POINT 8,1,27]
        camn    1,012
        jrst    kret_one
        addi    3,PROC_WORDS
        aoja    4,proc_run_id_scan
proc_run_id_tty_begin:
        movei   4,PROC_TTY_COUNT-1
proc_run_id_tty_loop:
        move    2,proc_tty_records(4)
        andi    2,0377                  ; controlling session
        camn    2,012
        jrst    kret_one
        sojge   4,proc_run_id_tty_loop
        jrst    kret_zero
proc_run_slot_found:
        move    1,013
        move    2,012
        move    3,014
        hlrz    4,(17)
        pushj   17,exec_load_process
        jumpge  1,proc_run_exec_ok
        ; All loader errors discard the claimed child slot identically.
        jrst    proc_run_claimed_bad
proc_run_exec_ok:
        hlrz    4,1
        hrlm    4,(17)                 ; span/2,,records pointer
        hlrz    011,(013)

        add     17,kconst_3_3
        setzm   -2(17)
        movei   4,-2(17)
        movem   4,-1(17)
        setzm   (17)
        movei   1,PROC_UAREA_WORDS
        movei   2,1
        movei   3,MM_TYPE_KERNEL_DYNAMIC
        movei   4,PROC_UAREA_OWNER_BASE(012)
        pushj   17,mm_alloc_aligned
        move    014,-2(17)
        sub     17,kconst_3_3
        jumpn   1,proc_run_mm_bad
        jumpe   014,proc_run_mm_bad

        move    1,014
        movei   2,PROC_UAREA_WORDS
        pushj   17,fs_zero_words
.if PROC_STACK_WATERMARK
        move    1,014
        addi    1,PROC_USTACK_BASE+1
        move    2,014
        ; Leave the stable swap-backing and BRK tail words untouched.
        addi    2,PROC_SWAP_BACKING_OFFSET
proc_run_watermark_loop:
        movem   1,(1)
        addi    1,1
        camge   1,2
        jrst    proc_run_watermark_loop
.endif

        ; Publish MM ownership before startup can fail.  Discard uses the
        ; stable descriptor to release this u-area on *every* later error;
        ; attaching it only after startup stranded its allocation if that
        ; helper rejected construction.  The freshly zeroed u-area has no
        ; FILE references and remains unpublished in SIDL.
        hrlm    014,(013)
        movei   4,PROC_F_UAREA_RH
        iorm    4,(013)

        ; Reuse the previously validated record start, without reparsing path.
        move    6,(17)
        add     17,kconst_4_4
        move    1,013
        move    2,6
        hrlz    3,4(010)
        hrr     3,5(010)               ; validated argc,,envc
        movei   4,-3(17)
        pushj   17,vm_space_startup
        jumpn   1,proc_run_startup_failed
        movei   4,1(014)
        hrli    4,-3(17)
        blt     4,3(014)               ; argc, argv, envp
        move    4,(17)
        movem   4,017(014)
        sub     17,kconst_4_4

        ; RUN constructs the stable u-area directly rather than calling the
        ; boot-time C context initializer.  Seed the same floor,,current break
        ; pair here: the initial heap begins immediately above the complete
        ; allocated user VM, including the declared startup/stack reservation.
        hlrz    4,1(013)
        hrl     4,4
        move    5,(17)
        hrri    5,0
        ior     4,5
        movem   4,0507(014)             ; PROC_BRK_OFFSET

        hrrz    4,011
        tlo     4,010000
        movem   4,020(014)
        movei   4,PROC_USTACK_BASE(014)
        movem   4,021(014)

        ; Inherit SESSION/DOMAIN and resolve INHERIT/NEW/JOIN process-group
        ; semantics only after the child owns a stable u-area.  The helper
        ; also verifies that JOIN names an existing group in this session.
        move    1,012
        move    2,1(010)
        ; Only modes 0..2 with optional explicit scoped bit 4.
        tdne    2,[-010]
        jrst    proc_run_hierarchy_bad
        andi    2,3
        move    3,2(010)
        pushj   17,proc_child_hierarchy
        jumpn   1,proc_run_hierarchy_bad

        skipn   7,file_table
        jrst    proc_run_filetable_bad
        move    4,-1(7)
        movem   4,PROC_FILE_CWD_OFFSET(014)
        ; file_table points at parent u-area 026. Credentials including
        ; Packed UMASK9 lives in credential word 066.
        move    4,040(7)
        tlz     4,0377000              ; retain scope, not exec ID/catch
        move    5,1(010)
        trne    5,4
        tlo     4,0400000              ; inherited irreversible lifetime bit
        movem   4,PROC_CRED_OFFSET(014)
        ; Copy staged eligibility/provider bits 2..5 and mount bit 0, not the
        ; SIDL rollback flag at bit 1, before publishing SRUN.
        ldb     4,[POINT 4,2(013),33]
        dpb     4,[POINT 4,PROC_CRED_OFFSET(014),7]
        ldb     4,[POINT 1,2(013),35]
        dpb     4,[POINT 1,PROC_CRED_OFFSET(014),8]
proc_run_pure_ext_ready:
        ; Child's descriptor table starts zero; all mount bits are embedded
        ; in the full first word copied during explicit RUN mapping.
        setz    4,                      ; child-fd duplicate bitmap
        hrrz    3,3(010)
        jumpe   3,proc_run_map_done
proc_run_map_loop:
        move    2,(015)
        move    1,2
        and     1,[017,,017]
        came    1,2
        jrst    proc_run_fdmap_bad
        hlrz    1,2                    ; both halves already validated
        hrrz    2,2
        movei   7,1
        lsh     7,0(1)
        tdne    4,7
        jrst    proc_run_fdmap_bad
        ior     4,7

        move    7,2
        lsh     7,1
        add     7,file_table
        skipn   (7)
        jrst    proc_run_fdmap_bad
        lsh     1,1
        add     1,014
        addi    1,PROC_FILE_TABLE_OFFSET
        move    2,1
        hrl     2,7
        blt     2,1(1)
        ; Vnode and full mount ID were copied with descriptor word zero.
proc_run_map_next:
        addi    015,1
        sojg    3,proc_run_map_loop
proc_run_map_done:
        ; RUN may have slept. Do not publish under an uncaught fatal owner.
        ; All mapped FILE words remain borrowed until the commit below.
        move    2,file_table
        ldb     3,[POINT 3,040(2),3]
        lsh     3,023
        andca   3,-2(2)
        tlne    3,016
        jrst    proc_run_claimed_bad
        trne    3,1
        jrst    proc_run_claimed_bad
        movei   1,PROC_FILE_TABLE_OFFSET(014)
        pushj   17,file_commit_refs
        movsi   4,PROC_SCHED_SRUN_LH
        movem   4,2(013)
        move    1,012
        pushj   17,proc_runq_add
        move    1,012
        jrst    proc_run_return

; Discard the startup call's four stack words before rolling back the claimed child.
proc_run_startup_failed:
        sub     17,kconst_4_4
        jrst    proc_run_claimed_bad

; Image-load failure witness; enter rollback of the unpublished RUN slot.
proc_run_exec_bad:
; Child u-area allocation failure witness; enter rollback of the unpublished RUN slot.
proc_run_mm_bad:
proc_run_start_record_bad:
proc_run_startup_bad:
proc_run_hierarchy_bad:
proc_run_filetable_bad:
proc_run_fdmap_bad:
        jrst    proc_run_claimed_bad

; Discard the unpublished child through its checked teardown path before returning failure.
proc_run_claimed_bad:
        move    1,012
        pushj   17,proc_slot_discard
; Return RUN failure (-1) and restore the caller frame.
proc_run_bad:
        seto    1,
proc_run_return:
        sub     17,kconst_1_1           ; discard records pointer
        jrst    kret_restore6
