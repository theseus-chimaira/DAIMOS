; Native C ABI: AC1 fd, AC2 9-bit local byte pointer.
; Preserve the public null-pointer and first-write-error contract.
        .text
        .globl u_puts
; Write the native NUL-terminated character string to the specified descriptor.
u_puts:
        jumpn 2,puts_start
        movei 1,1
        popj 17,
puts_start:
        push 17,010
        push 17,011
        move 010,1
        move 011,2
puts_loop:
        ldb 2,011
        jumpe 2,puts_done
        move 1,010
        pushj 17,u_putc
        jumpn 1,puts_error
        ibp 011
        jrst puts_loop
puts_error:
        movei 1,1
        jrst puts_return
puts_done:
        setz 1,
puts_return:
        pop 17,011
        pop 17,010
        popj 17,
