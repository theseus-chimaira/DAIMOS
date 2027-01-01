; Native read-only SIXMD bundle binary search. The five-word entry buffer
; is automatic. Borrow the complete key until a hit, even if it aliases
; the output. Return a bounded, validated descriptor or zero.
; Native71: AC1 fd, AC2 four-word key, AC3 output; AC10,11,13..15 saved.
; AC11 packs key,,output (local word addresses).
; AC13 bounds (index-end,,file-size), AC14 range (first,,count),
; AC15 current file offset. Caller owns the descriptor and closes fd.
        .abi native71
        .text
        .globl sixmd_bundle_find
sixmd_bundle_find:
        push 17,010
        push 17,011
        push 17,013
        push 17,014
        push 17,015
        add 17,[5,,5]
        move 010,1
        hrl 011,2
        hrr 011,3
        setz 2,
        movei 3,2
        pushj 17,dsys_seek       ; SYS_SEEK_END
        tlne 1,0777777           ; includes negative error returns
         jrst scb_miss
        move 013,1
        move 1,010
        setzb 2,3
        pushj 17,dsys_seek       ; SYS_SEEK_SET 0
        jumpn 1,scb_miss
        move 1,010
        movei 2,-4(17)
        movei 3,1
        pushj 17,dsys_read_words
        caie 1,1
         jrst scb_miss
        move 014,-4(17)
        move 4,014
        lsh 4,-016
        came 4,[014707041]       ; SIXBIT SCB, version 1
         jrst scb_miss
        andi 014,037777
        move 4,014
        imuli 4,5
        caml 4,013
         jrst scb_miss
        hrl 013,4
scb_search:
        hrrz 2,014
        jumpe 2,scb_miss
        lsh 2,-1
        hlrz 3,014
        add 2,3
        imuli 2,5
        addi 2,1
        move 015,2
        move 1,010
        setz 3,
        pushj 17,dsys_seek
        came 1,015
         jrst scb_miss
        move 1,010
        movei 2,-4(17)
        movei 3,5
        pushj 17,dsys_read_words
        caie 1,5
         jrst scb_miss
        movei 4,-4(17)
        hrli 4,-4
        hlrz 5,011
scb_compare:
        move 7,(4)
        camn 7,(5)
         jrst scb_equal
        ; Key words are unsigned 36-bit values. Bias both signs before
        ; using the machine's signed comparison.
        tlc 7,0400000
        move 0,(5)
        tlc 0,0400000
        caml 7,0
         jrst scb_before
        hrrz 5,014
        lsh 5,-1
        addi 5,1
        hrlz 6,5
        sub 6,5
        add 014,6
        jrst scb_search
scb_before:
        hrrz 4,014
        lsh 4,-1
        hrr 014,4
        jrst scb_search
scb_equal:
        addi 5,1
        aobjn 4,scb_compare
        ; Entry[4] packs length and absolute word offset. Only a hit
        ; may write the caller's output. Check both file boundaries.
        hrrz 015,(17)
        hlrz 014,(17)
        jumpe 014,scb_miss
        caile 014,021
         jrst scb_miss
        hlrz 4,013
        camg 015,4
         jrst scb_miss
        hrrz 4,013
        move 5,015
        add 5,014
        camle 5,4
         jrst scb_miss
        move 1,010
        move 2,015
        setz 3,
        pushj 17,dsys_seek
        came 1,015
         jrst scb_miss
        move 1,010
        hrrz 2,011
        move 3,014
        pushj 17,dsys_read_words
        came 1,014
         jrst scb_miss
        hrrz 1,011
        move 2,014
        pushj 17,sixmd_desc_validate
        jumpe 1,scb_miss
        move 1,014
        jrst scb_return
scb_miss:
        setz 1,
scb_return:
        sub 17,[5,,5]
        pop 17,015
        pop 17,014
        pop 17,013
        pop 17,011
        pop 17,010
        popj 17,
