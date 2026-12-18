; Native C ABI: AC1 fd, AC2 counted SIXBIT record.
; Use only RH length (record may carry a type in LH). No payload read
; when length is zero. Preserve null and first-write-error semantics.
        .text
        .globl u_put_s6
; Write the characters of a counted SIXBIT string using its masked character count.
u_put_s6:
        jumpn 2,ps6_start
        movei 1,1
        popj 17,
ps6_start:
        push 17,010
        push 17,011
        push 17,012
        move 010,1
        hrrz 011,(2)
        jumpe 011,ps6_done
        movei 012,1(2)
        hrli 012,0440600
ps6_loop:
        ildb 2,012
        addi 2,040
        move 1,010
        pushj 17,u_putc
        jumpn 1,ps6_error
        sojg 011,ps6_loop
ps6_done:
        setz 1,
        jrst ps6_return
ps6_error:
        movei 1,1
ps6_return:
        pop 17,012
        pop 17,011
        pop 17,010
        popj 17,
