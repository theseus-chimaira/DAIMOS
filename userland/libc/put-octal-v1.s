; AC1 fd, AC2 unsigned 36-bit word, AC3 digit count 1..12.
; Align the first requested digit at the top, then shift once per byte.
; Preserve leading zeroes, low-bit truncation and first-write errors.
        .text
        .globl u_put_octal
u_put_octal:
        cail 3,1
         caile 3,014
          jrst po_error_v1
        push 17,010
        push 17,011
        push 17,012
        move 010,1
        move 012,3
        imuli 3,3
        movei 4,044
        sub 4,3
        lsh 2,(4)
        move 011,2
po_loop_v1:
        ldb 2,[POINT 3,011,2]
        addi 2,060
        move 1,010
        pushj 17,u_putc
        jumpn 1,po_fail_v1
        lsh 011,3
        sojg 012,po_loop_v1
        jrst po_return_v1
po_fail_v1:
        movei 1,1
po_return_v1:
        pop 17,012
        pop 17,011
        pop 17,010
        popj 17,
po_error_v1:
        movei 1,1
        popj 17,
