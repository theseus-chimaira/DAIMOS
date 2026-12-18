; Shared unsigned decimal formatter and counted SIXBIT output.
; AC1 fd, AC2 full unsigned 36-bit value. Three local record words.
        .text
        .globl u_put_uint
; Format and write an unsigned 36-bit value in decimal.
u_put_uint:
        push 17,010
        add 17,[3,,3]
        move 010,1
        movei 1,-2(17)
        pushj 17,u_uint_s6
        move 1,010
        movei 2,-2(17)
        pushj 17,u_put_s6
        sub 17,[3,,3]
        pop 17,010
        popj 17,
