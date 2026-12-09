; Shared packed SIXBIT primitives. Native word-addressed ABI:
; AC1..AC7 scratch, AC10..AC15 preserved, AC17 pushdown pointer.
; All lengths and indices are checked before bounded signed IDIVI.
; dsh_s6 and dsh_line both start with length, then packed words.
        .text
        .globl dsh_token_clear
        .globl dsh_s6_clear
        .globl dsh_line_clear
        .globl dsh_s6_append
        .globl dsh_s6_get
        .globl dsh_line_get
        .globl dsh_s6_copy
        .globl dsh_s6_pack
        .globl dsh_s6_from_counted
        .globl dsh_mask_clear
        .globl dsh_mask_set
        .globl dsh_mask_test

; Zero a fixed object with one overlapping BLT. AC3=last offset.
dsh_token_clear:
        jumpe 1,s6_ret_v20
        movei 3,020
        jrst s6_clear_v20
dsh_line_clear:
        jumpe 1,s6_ret_v20
        movei 3,036
        jrst s6_clear_v20
dsh_s6_clear:
        movei 3,013
s6_clear_v20:
        setzm (1)
        hrl 2,1
        hrri 2,1(1)
        add 3,1
        blt 2,(3)
s6_ret_v20:
        popj 17,

; Locate a SIXBIT character: AC3=word address, AC4=right shift.
; Caller supplies bounded nonnegative index in AC3, base in AC1.
s6_locate_v20:
        idivi 3,6
        add 3,1
        imuli 4,6
        movn 4,4
        addi 4,036              ; 30 - 6 * remainder
        popj 17,

dsh_s6_append:
        jumpe 1,s6_bad_v20
        cail 2,040
         caile 2,0137
          jrst s6_bad_v20
        move 3,(1)
        jumpl 3,s6_bad_v20
        cail 3,0100
         jrst s6_bad_v20
        pushj 17,s6_locate_v20
        subi 2,040
        lsh 2,(4)
        iorm 2,1(3)
        aos (1)
        jrst s6_zero_v20

dsh_s6_get:
        jumpe 1,s6_bad_v20
        jumpl 2,s6_bad_v20
        cail 2,0100
         jrst s6_bad_v20
        caml 2,(1)
         jrst s6_bad_v20
        jrst s6_get_v20

        .globl dsh_record_get
dsh_record_get:
        jumpe 1,s6_bad_v20
        jumpl 2,s6_bad_v20
        cail 2,0100
         jrst s6_bad_v20
        hrrz 3,(1)
        caml 2,3
         jrst s6_bad_v20
        jrst s6_get_v20

; Append from disjoint fixed/count-prefixed SIXBIT input. AC1 destination,
; AC2 source. The unused destination bits are zero (canonical buffer).
; Accept up to 66 source characters from u_text_gets6. A partial append
; fills the destination to 64 and returns -1, like repeated append.
        .globl dsh_s6_append_s6
        .globl dsh_s6_append_record
dsh_s6_append_s6:
dsh_s6_append_record:
        jumpe 1,s6_bad_v20
        jumpe 2,s6_bad_v20
        hrrz 3,(2)
        addi 2,1
        jrst s6_append_raw_v209

; int dsh_s6_append_words_v209(dst,len,words)
        .globl dsh_s6_append_words_v209
dsh_s6_append_words_v209:
        jumpe 1,s6_bad_v20
        jumpe 3,s6_bad_v20
        exch 2,3
        jumpl 3,s6_bad_v20
s6_append_raw_v209:
        caile 3,0102
         jrst s6_bad_v20
        move 4,(1)
        jumpl 4,s6_bad_v20
        caile 4,0100
         jrst s6_bad_v20
        movei 0,0100
        sub 0,4
        move 7,3
        camle 7,0
         move 7,0
        sub 3,7              ; unconsumed source count
        jumpe 7,s6_append_done_v52
        addm 7,(1)
        hrli 2,0440600       ; P=36, S=6, first source word
        move 5,4
        idivi 5,6
        addi 5,1(1)
        imuli 6,6
        movn 6,6
        addi 6,044
        lsh 6,014
        iori 6,0600
        hrl 5,6              ; P=36-6*(old length modulo 6)
s6_append_loop_v52:
        ildb 0,2
        idpb 0,5
        sojn 7,s6_append_loop_v52
s6_append_done_v52:
        jumpe 3,s6_zero_v20
        jrst s6_bad_v20

dsh_line_get:
        jumpe 1,s6_zero_v20
        jumpl 2,s6_zero_v20
        caml 2,(1)
         jrst s6_zero_v20
        ; Valid lines have <=180 chars. Do not divide malformed indices.
        cail 2,0264
         jrst s6_zero_v20
s6_get_v20:
        move 3,2
        pushj 17,s6_locate_v20
        movn 4,4
        move 1,1(3)
        lsh 1,(4)
        andi 1,077
        addi 1,040
        popj 17,

dsh_s6_copy:
        jumpe 1,s6_bad_v20
        jumpe 2,s6_bad_v20
        hrl 3,2
        hrri 3,(1)
        blt 3,013(1)
        jrst s6_zero_v20

; Counted-record transfers share the same bounded word copy. AC1 source,
; AC2 destination, AC3 destination capacity, AC4 validated length.
; Source and destination are separate objects, as in the portable API.
dsh_s6_pack:
        jumpe 1,s6_bad_v20
        jumpe 2,s6_bad_v20
        move 4,(1)
        jumpl 4,s6_bad_v20
        caile 4,0102           ; 11 packed words (66 characters)
         jrst s6_bad_v20
        jrst s6_pack_v20
dsh_s6_from_counted:
        jumpe 1,s6_bad_v20
        jumpe 2,s6_bad_v20
        hrrz 4,(2)
        caile 4,0100
         jrst s6_bad_v20
        exch 1,2
        movei 3,014
s6_pack_v20:
        movei 5,5(4)
        idivi 5,6
        addi 5,1               ; include header
        camge 3,5
         jrst s6_bad_v20
        movem 4,(2)
        caig 5,1
         jrst s6_pad_v20
        movei 6,1(1)
        hrl 6,6
        hrri 6,1(2)
        movei 7,-1(5)
        add 7,2
        blt 6,(7)
s6_pad_v20:
        sub 3,5
        jumpe 3,s6_zero_v20
        add 2,5
s6_pad_loop_v20:
        setzm (2)
        addi 2,1
        sojn 3,s6_pad_loop_v20
        jrst s6_zero_v20

; Two 32-bit mask lanes. The upper four bits are not character bits.
dsh_mask_clear:
        setzm (1)
        setzm 1(1)
        popj 17,
dsh_mask_set:
        jumpl 2,s6_ret_v20
        cail 2,0100
         popj 17,
        move 3,2
        lsh 3,-5
        add 3,1
        andi 2,037
        movei 4,1
        lsh 4,(2)
        iorm 4,(3)
        popj 17,
dsh_mask_test:
        jumpe 1,s6_zero_v20
        jumpl 2,s6_zero_v20
        cail 2,0100
         jrst s6_zero_v20
        move 3,2
        lsh 3,-5
        add 3,1
        andi 2,037
        movn 2,2
        move 1,(3)
        lsh 1,(2)
        andi 1,1
        popj 17,
s6_bad_v20:
        seto 1,
        popj 17,
s6_zero_v20:
        setz 1,
        popj 17,

; v28 packed token ABI: type, length, 11 text words, 4 mask lanes.
; All input records are validated by the lexer; lengths are <=64.
; Scratch AC0..AC7 only. No stack frame and no unsigned divide.
        .globl dsh_record_pack
        .globl dsh_record_words
        .globl dsh_record_copy

dsh_record_pack:
        move 3,1(1)
        addi 3,5
        idivi 3,6
        addi 3,1               ; counted text words
        hrlz 5,(1)
        hrr 5,1(1)
        jumpe 2,rec_masks_v28
        movei 6,1(1)
        hrl 6,6
        hrri 6,(2)
        movei 7,-1(3)
        add 7,2
        blt 6,(7)
rec_masks_v28:
        movei 6,015(1)
        addi 1,021             ; end of fixed token
        movei 4,040
        hrlz 4,4              ; first mask flag, bit 23
rec_pack_loop_v28:
        skipn 7,(6)
         jrst rec_pack_next_v28
        ior 5,4
        jumpe 2,rec_pack_count_v28
        move 0,2
        add 0,3
        movem 7,@0
rec_pack_count_v28:
        addi 3,1
rec_pack_next_v28:
        lsh 4,1
        aoj 6,
        camge 6,1
         jrst rec_pack_loop_v28
        jumpe 2,rec_pack_done_v28
        movem 5,(2)
rec_pack_done_v28:
        move 1,3
        popj 17,

dsh_record_words:
        setz 2,
dsh_record_copy:
        hrrz 3,(1)
        addi 3,5
        idivi 3,6
        addi 3,1
        hlrz 4,(1)
        lsh 4,-5
rec_words_loop_v28:
        trne 4,1
         addi 3,1
        lsh 4,-1
        jumpn 4,rec_words_loop_v28
        jumpe 2,rec_copy_done_v28
        hrl 5,1
        hrri 5,(2)
        movei 6,-1(3)
        add 6,2
        blt 5,(6)
rec_copy_done_v28:
        move 1,3
        popj 17,

        .globl dsh_record_masks
dsh_record_masks:
        hrrz 3,(1)
        addi 3,5
        idivi 3,6
        hlrz 4,(1)
        lsh 4,-5
        addi 1,1(3)
        move 6,2
        movei 7,4(2)
rec_masks_loop_v53:
        setz 5,
        trnn 4,1
         jrst rec_masks_lane_v53
        move 5,(1)
        aoj 1,
rec_masks_lane_v53:
        movem 5,(6)
        lsh 4,-1
        aoj 6,
        camge 6,7
         jrst rec_masks_loop_v53
        popj 17,

; Exact counted comparison, including noncanonical padding. AC1 fixed
; dsh_s6, AC2 plain counted record. Never read beyond either payload.
        .text
        .globl dsh_s6_equal_record
        .globl dsh_s6_equal
dsh_s6_equal:
dsh_s6_equal_record:
        jumpe 1,s6_neq_v46
        jumpe 2,s6_neq_v46
        move 3,(1)
        jumpl 3,s6_neq_v46
        caile 3,0100
         jrst s6_neq_v46
        came 3,(2)
         jrst s6_neq_v46
s6_eq_loop_v46:
        caige 3,6
         jrst s6_eq_tail_v46
        move 4,1(1)
        came 4,1(2)
         jrst s6_neq_v46
        addi 1,1
        addi 2,1
        subi 3,6
        jrst s6_eq_loop_v46
s6_eq_tail_v46:
        jumpe 3,s6_eq_yes_v46
        imuli 3,6
        subi 3,044
        move 4,1(1)
        xor 4,1(2)
        lsh 4,(3)
        jumpn 4,s6_neq_v46
s6_eq_yes_v46:
        movei 1,1
        popj 17,
s6_neq_v46:
        setz 1,
        popj 17,
