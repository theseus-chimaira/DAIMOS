; Copy a substring of raw SIXBIT payload to a disjoint destination.
; AC1 dst, AC2 src, AC3 first character, AC4 character count.
; Caller bounds the source and destination. No read for zero count.
; Full aligned words use BLT; unaligned words use LSHC. The final
; word is masked, and the next source word is read only if needed.
        .text
        .globl u_s6_slice
u_s6_slice:
        jumpe 4,s6slice_done_v1
        move 7,4
        idivi 3,6
        add 2,3
        imuli 4,6
        move 6,7
        idivi 6,6
        move 3,6
        jumpe 3,s6slice_tail_v1
        jumpn 4,s6slice_shift_v1
        hrl 5,2
        hrr 5,1
        add 1,3
        add 2,3
        blt 5,-1(1)
        jrst s6slice_tail_v1
s6slice_shift_v1:
        move 5,(2)
s6slice_loop_v1:
        move 6,1(2)
        lshc 5,(4)
        movem 5,(1)
        addi 1,1
        addi 2,1
        move 5,(2)
        sojg 3,s6slice_loop_v1
s6slice_tail_v1:
        jumpe 7,s6slice_done_v1
        imuli 7,6
        move 5,(2)
        movei 6,044
        sub 6,4
        camg 7,6
         jrst s6slice_one_v1
        move 6,1(2)
        lshc 5,(4)
        jrst s6slice_mask_v1
s6slice_one_v1:
        lsh 5,(4)
s6slice_mask_v1:
        subi 7,044
        lsh 5,(7)
        movn 7,7
        lsh 5,(7)
        movem 5,(1)
s6slice_done_v1:
        popj 17,
