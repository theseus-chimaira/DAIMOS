; Existing fixed-object copy, isolated for whole-object linking.
        .text
        .globl dsh_s6_copy
; Copy the complete fixed SIXBIT object with BLT; return -1 for a null
; source or destination.
dsh_s6_copy:
        jumpe 1,s6_copy_bad
        jumpe 2,s6_copy_bad
        hrl 3,2
        hrri 3,(1)
        blt 3,013(1)
        jrst s6_copy_zero

s6_copy_bad:
        seto 1,
        popj 17,
s6_copy_zero:
        setz 1,
        popj 17,
