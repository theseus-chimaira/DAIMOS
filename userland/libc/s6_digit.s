; Return one raw SIXBIT digit. AC1 payload, AC2 caller-validated index
; in [0,2^18). Only AC1..3 are clobbered; no extra stack words.
        .text
        .globl u_s6_digit
u_s6_digit:
        idivi 2,6
        add 1,2
        imuli 3,6
        move 1,(1)
        lsh 1,-036(3)
        andi 1,077
        popj 17,
