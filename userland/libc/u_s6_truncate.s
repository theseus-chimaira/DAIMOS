; Truncate canonical count-prefixed packed SIXBIT; clear the unused tail.
; AC1=counted buffer, AC2=new character count, AC3=payload word capacity.
; Caller guarantees a writable object, len <= 6*capacity, address range
; fits the allocated object, nonnegative bounded counts. No allocation.
; Clear the tail even when the new length is an exact word boundary.
        .abi native71
        .text
        .globl u_s6_truncate
; Shorten the counted SIXBIT string in place and clear trailing padding and unused words within capacity.
u_s6_truncate:
        movem 2,(1)
        move 5,1
        add 5,3
        idivi 2,6
        add 1,2
        addi 1,1
        jumpe 3,s6tr_zero
        imuli 3,6
        subi 3,044
        move 4,(1)
        lsh 4,(3)
        movn 3,3
        lsh 4,(3)
        movem 4,(1)
        addi 1,1
s6tr_zero:
        camle 1,5
         popj 17,
        setzm (1)
        caml 1,5
         popj 17,
        hrl 2,1
        hrri 2,1(1)
        blt 2,(5)
        popj 17,
