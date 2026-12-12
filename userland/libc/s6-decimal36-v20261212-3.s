; Full unsigned 36-bit specialization of u_s6_number_v1.
; AC1 counted SIXBIT input; AC2 destination, unchanged on failure.
; Cutoff = floor((2^36-1)/10), final allowed digit = 5.
        .text
        .globl u_s6_decimal36_v1
u_s6_decimal36_v1:
        hrrz 3,(1)
        jumpe 3,s6dec_bad_v3
        movei 4,1(1)
        hrli 4,0440600
        setz 5,
s6dec_loop_v3:
        ildb 6,4
        subi 6,020
        cail 6,0
         caile 6,011
          jrst s6dec_bad_v3
        jumpl 5,s6dec_bad_v3
        camle 5,[063146314631]
         jrst s6dec_bad_v3
        camn 5,[063146314631]
         caig 6,5
          jrst s6dec_acc_v3
        jrst s6dec_bad_v3
s6dec_acc_v3:
        move 7,5
        lsh 5,3
        lsh 7,1
        add 5,7
        add 5,6
        sojg 3,s6dec_loop_v3
        movem 5,(2)
        setz 1,
        popj 17,
s6dec_bad_v3:
        movei 1,1
        popj 17,
