; Native C ABI: AC1 fd, AC2 counted SIXBIT record.
; Use only RH length (record may carry a type in LH). No payload read
; when length is zero. Preserve null and first-write-error semantics.
        .text
        .globl u_put_s6
u_put_s6:
        jumpn 2,ps6_start_v1
        movei 1,1
        popj 17,
ps6_start_v1:
        push 17,010
        push 17,011
        push 17,012
        move 010,1
        hrrz 011,(2)
        jumpe 011,ps6_done_v1
        movei 012,1(2)
        hrli 012,0440600
ps6_loop_v1:
        ildb 2,012
        addi 2,040
        move 1,010
        pushj 17,u_putc
        jumpn 1,ps6_error_v1
        sojg 011,ps6_loop_v1
ps6_done_v1:
        setz 1,
        jrst ps6_return_v1
ps6_error_v1:
        movei 1,1
ps6_return_v1:
        pop 17,012
        pop 17,011
        pop 17,010
        popj 17,
