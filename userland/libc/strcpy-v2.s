; Native 9-bit strcpy, including the terminating NUL.
; AC1 retains the original destination. No stack frame.
        .text
        .globl strcpy
strcpy:
        move 3,1
        add 2,[0110000,,0]
        add 3,[0110000,,0]
strcpy_loop_v2:
        ildb 4,2
        idpb 4,3
        jumpe 4,strcpy_done_v2
        jrst strcpy_loop_v2
strcpy_done_v2:
        popj 17,
