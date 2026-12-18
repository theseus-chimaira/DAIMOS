; Convert an unsigned 36-bit integer to a counted SIXBIT decimal record.
; AC1 = destination (3 words), AC2 = value. All three words are written.
; No stack or static scratch. Accumulate digits right-to-left in AC5/6;
; shifting the pair right makes room for the next most significant digit.
        .text
        .globl u_uint_s6
; Convert an unsigned 36-bit word to a counted decimal SIXBIT string in caller-provided storage.
u_uint_s6:
        move 4,2
        setzb 5,6
        setz 7,
uint_s6_loop:
        move 3,4
        lsh 3,-43
        tlz 4,0400000           ; unsigned dividend as positive 71-bit pair
        divi 3,012
        lshc 5,-6
        addi 4,020
        dpb 4,[POINT 6,5,5]
        aoj 7,
        move 4,3
        jumpn 4,uint_s6_loop
        movem 7,(1)
        movem 5,1(1)
        movem 6,2(1)
        popj 17,
