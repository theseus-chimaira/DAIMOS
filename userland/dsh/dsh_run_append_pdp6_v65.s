; Native counted RUN record and fixed SIXBIT pathname have the same
; leading length word and packed payload. Both callers supply canonical
; plain records, not lexer records with masks. Typed C entry points.
; AC1 block, AC2 capacity, AC3 used pointer, AC4 record/path.
; Use only caller-saved accumulators; count-only does not touch block.
        .text
        .globl dsh_append_record_v65
        .globl dsh_append_path_v65
dsh_append_record_v65:
dsh_append_path_v65:
        move 5,(4)
        jumpl 5,run_append_bad_v65
        caile 5,0102          ; at most eleven payload words
         jrst run_append_bad_v65
        addi 5,5
        idivi 5,6
        addi 5,1
        move 6,(3)
        add 5,6
        caile 5,0300          ; DSH_RUN_WORDS
         jrst run_append_bad_v65
        camle 5,2
         jrst run_append_count_v65
        add 6,1
        hrl 6,4
        add 1,5
        subi 1,1
        blt 6,(1)
run_append_count_v65:
        movem 5,(3)
        setz 1,
        popj 17,
run_append_bad_v65:
        seto 1,
        popj 17,
