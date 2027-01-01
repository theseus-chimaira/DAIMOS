; Native SIXBIT packed editor. The C instantiation remains the portable
; reference. Native71, local word addresses, all lengths in characters.
; Mutation validates all bounds before any store. Unused suffix bits and
; vacated words are cleared exactly as in the portable implementation.
        .abi native71
        .text
        .globl edcore_s6_erase_range
        .globl edcore_s6_edit
        .globl edcore_s6_replace
        .globl edcore_s6_undo_save
        .globl edcore_s6_undo_restore

; AC1 words, AC2 length address, AC3 position, AC4 count.
; The shifted source is never below the destination. AC7:10 is the
; LSHC pair; AC11 holds the last occupied source word.
edcore_s6_erase_range:
        jumpe 1,ed_s6_bad
        jumpe 2,ed_s6_bad
        move 5,(2)
        move 6,5
        ior 6,3
        ior 6,4
        tlne 6,0777777
         jrst ed_s6_bad
        camle 3,5
         jrst ed_s6_bad
        move 6,5
        sub 6,3
        camle 4,6
         jrst ed_s6_bad
        jumpe 4,ed_s6_ok
        push 17,010
        push 17,011
        ; Old end word, new length and number of surviving suffix bits.
        subi 5,1
        idivi 5,6
        movei 011,(1)
        add 011,5
        movn 0,4
        addm 0,(2)
        move 0,(2)
        sub 0,3
        imuli 0,6
        ; Starting word, first-word room and suffix mask.
        move 6,3
        idivi 6,6
        add 1,6
        imuli 7,6
        movei 5,044
        sub 5,7
        seto 6,
        movn 7,7
        lsh 6,(7)
        ; Count quotient and remainder determine source and shift.
        move 3,4
        idivi 3,6
        movei 2,(1)
        add 2,3
        move 3,4
        imuli 3,6
        move 4,0
ed_s6_erase_loop:
        setz 7,
        jumpe 4,ed_s6_merge
        move 7,(2)
        jumpe 3,ed_s6_merge
        setz 010,
        camge 2,011
         move 010,1(2)
        lshc 7,(3)
ed_s6_merge:
        xor 7,(1)
        and 7,6
        xor 7,(1)
        camge 4,5
         jrst ed_s6_erase_tail
        movem 7,(1)
        addi 1,1
        addi 2,1
        sub 4,5
        movei 5,044
        seto 6,
        jrst ed_s6_erase_loop
ed_s6_erase_tail:
        sub 5,4
        movn 4,5
        lsh 7,(4)
        lsh 7,(5)
        movem 7,(1)
        caml 1,011
         jrst ed_s6_erase_done
ed_s6_clear_tail:
        setzm 1(1)
        cain 1,-1(011)
         jrst ed_s6_erase_done
        aoja 1,ed_s6_clear_tail
ed_s6_erase_done:
        pop 17,011
        pop 17,010
        jrst ed_s6_ok

; AC1 words, AC2 length address, AC3 capacity, AC4 position,
; code at -1(SP). Insert with a single word carry; erase tail-calls
; the same range primitive. Only volatile ACs are used.
edcore_s6_edit:
        jumpe 1,ed_s6_bad
        jumpe 2,ed_s6_bad
        move 5,(2)
        move 6,5
        ior 6,3
        ior 6,4
        tlne 6,0777777
         jrst ed_s6_bad
        camle 5,3
         jrst ed_s6_bad
        camle 4,5
         jrst ed_s6_bad
        move 0,-1(17)
        jumpge 0,ed_s6_insert
        aojn 0,ed_s6_bad
        move 3,4
        movei 4,1
        jrst edcore_s6_erase_range
ed_s6_insert:
        came 5,3
         caile 0,077
          jrst ed_s6_bad
        aos (2)
        sub 5,4
        imuli 5,6
        move 3,4
        idivi 3,6
        add 1,3
        imuli 4,6
        movei 6,044
        sub 6,4
        movn 4,4
        seto 7,
        lsh 7,(4)
ed_s6_insert_loop:
        move 2,(1)
        move 3,2
        and 3,7
        lsh 3,-6
        lsh 0,-6(6)
        ior 3,0
        move 0,2
        andi 0,077
        xor 3,2
        and 3,7
        xor 3,2
        camge 5,6
         jrst ed_s6_insert_tail
        movem 3,(1)
        addi 1,1
        sub 5,6
        movei 6,044
        seto 7,
        jrst ed_s6_insert_loop
ed_s6_insert_tail:
        sub 6,5
        subi 6,6
        movn 4,6
        lsh 3,(4)
        lsh 3,(6)
        movem 3,(1)
        jrst ed_s6_ok

; AC1 words, AC2 length, AC3 position, AC4 raw SIXBIT digit.
edcore_s6_replace:
        jumpe 1,ed_s6_bad
        move 5,2
        ior 5,3
        tlne 5,0777777
         jrst ed_s6_bad
        caml 3,2
         jrst ed_s6_bad
        jumpl 4,ed_s6_bad
        caile 4,077
         jrst ed_s6_bad
        move 5,4
        idivi 3,6
        add 1,3
        imuli 4,-6
        lsh 4,036
        hrli 1,0360600
        add 1,4
        dpb 5,1
        jrst ed_s6_ok

; AC1 checkpoint, AC2 source, AC3 length, AC4 cursor, group at -1(SP).
; Caller owns separate same-capacity buffers; copy occupied words only.
edcore_s6_undo_save:
        jumpe 1,ed_s6_save_done
        move 5,3(1)
        cain 5,2
         popj 17,
        movem 3,1(1)
        movem 4,2(1)
        move 5,3
        addi 5,5
        idivi 5,6
        jumpe 5,ed_s6_save_state
        hrl 6,2
        hrr 6,(1)
        add 5,(1)
        blt 6,-1(5)
ed_s6_save_state:
        movei 5,1
        skipe -1(17)
         movei 5,2
        movem 5,3(1)
ed_s6_save_done:
        popj 17,

; AC1 checkpoint, AC2 destination, AC3 length address.
edcore_s6_undo_restore:
        jumpe 1,ed_s6_bad
        skipn 3(1)
         jrst ed_s6_bad
        move 4,1(1)
        move 5,4
        addi 5,5
        idivi 5,6
        jumpe 5,ed_s6_restore_clear
        hrl 6,(1)
        hrr 6,2
        movei 7,(2)
        add 7,5
        blt 6,-1(7)
ed_s6_restore_clear:
        move 6,(3)
        addi 6,5
        idivi 6,6
        add 6,2
        add 2,5
        caml 2,6
         jrst ed_s6_restore_done
ed_s6_restore_loop:
        setzm (2)
        addi 2,1
        camge 2,6
         jrst ed_s6_restore_loop
ed_s6_restore_done:
        movem 4,(3)
        setzm 3(1)
ed_s6_ok:
        setz 1,
        popj 17,
ed_s6_bad:
        seto 1,
        popj 17,
