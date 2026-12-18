; Full unsigned 36-bit specialization of u_s6_number.
; AC1 counted SIXBIT input; AC2 destination, unchanged on failure.
; Cutoff = floor((2^36-1)/10), final allowed digit = 5.
        .text
        .globl u_s6_decimal36
; Parse a full unsigned 36-bit decimal SIXBIT value, leaving the destination unchanged on error.
u_s6_decimal36:
        hrrz 3,(1)
        jumpe 3,s6dec_bad
        movei 4,1(1)
        hrli 4,0440600
        setz 5,
s6dec_loop:
        ildb 6,4
        subi 6,020
        cail 6,0
         caile 6,011
          jrst s6dec_bad
        jumpl 5,s6dec_bad
        camle 5,[063146314631]
         jrst s6dec_bad
        camn 5,[063146314631]
         caig 6,5
          jrst s6dec_acc
        jrst s6dec_bad
s6dec_acc:
        move 7,5
        lsh 5,3
        lsh 7,1
        add 5,7
        add 5,6
        sojg 3,s6dec_loop
        movem 5,(2)
        setz 1,
        popj 17,
s6dec_bad:
        movei 1,1
        popj 17,
