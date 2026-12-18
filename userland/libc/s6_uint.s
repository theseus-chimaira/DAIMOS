; Parse raw SIXBIT digits in [first,len), radix 2..10.
; AC1 source, AC2 len, AC3 first, AC4 radix, -1(SP) maximum.
; Maximum <= 077777777, so multiply and add cannot overflow.
; Return value or -1. No read for empty range.
        .text
        .globl u_s6_uint
; Parse a bounded unsigned SIXBIT number in the specified radix, rejecting overflow and invalid digits.
u_s6_uint:
        sub 2,3
        jumple 2,s6uint_bad
        move 5,-1(17)
        move 6,4
        idivi 3,6
        add 1,3
        imuli 4,6
        movn 4,4
        addi 4,044
        lsh 4,014
        iori 4,0600
        hrl 1,4
        move 7,1
        setz 1,
s6uint_loop:
        ildb 0,7
        subi 0,020
        jumpl 0,s6uint_bad
        caml 0,6
         jrst s6uint_bad
        imul 1,6
        add 1,0
        camle 1,5
         jrst s6uint_bad
        sojg 2,s6uint_loop
        popj 17,
s6uint_bad:
        seto 1,
        popj 17,
