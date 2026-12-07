; Find the first matching unsigned 9-bit character, including NUL.
        .text
        .globl strchr
strchr:
        andi 2,777
strchr_loop_v1:
        ldb 3,1
        camn 3,2
         popj 17,
        jumpe 3,strchr_miss_v1
        ibp 1
        jrst strchr_loop_v1
strchr_miss_v1:
        setz 1,
        popj 17,
