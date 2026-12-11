; Existing fixed-object copy, isolated for whole-object linking.
        .text
        .globl dsh_s6_copy
dsh_s6_copy:
        jumpe 1,s6_copy_bad_v257
        jumpe 2,s6_copy_bad_v257
        hrl 3,2
        hrri 3,(1)
        blt 3,013(1)
        jrst s6_copy_zero_v257

s6_copy_bad_v257:
        seto 1,
        popj 17,
s6_copy_zero_v257:
        setz 1,
        popj 17,
