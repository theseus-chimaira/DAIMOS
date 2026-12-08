; Native C ABI: AC1 fd, AC2 9-bit local byte pointer.
; Preserve the public null-pointer and first-write-error contract.
        .text
        .globl u_puts
u_puts:
        jumpn 2,puts_start_v1
        movei 1,1
        popj 17,
puts_start_v1:
        push 17,010
        push 17,011
        move 010,1
        move 011,2
puts_loop_v1:
        ldb 2,011
        jumpe 2,puts_done_v1
        move 1,010
        pushj 17,u_putc
        jumpn 1,puts_error_v1
        ibp 011
        jrst puts_loop_v1
puts_error_v1:
        movei 1,1
        jrst puts_return_v1
puts_done_v1:
        setz 1,
puts_return_v1:
        pop 17,011
        pop 17,010
        popj 17,
