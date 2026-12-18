; Compact native implementation of u_write_words_all in u.c.
; AC1 fd, AC2 word pointer, AC3 unsigned count. Short positive writes
; advance both pointer and count; zero/error/overreported writes fail.
; A negative descriptor or nonempty null buffer is invalid.
        .text
        .globl u_write_words_all
; Retry positive short writes until the entire span is consumed; reject no progress or invalid counts.
u_write_words_all:
        jumpl 1,write_all_bad
        jumpe 3,write_all_empty
        jumpe 2,write_all_bad
        push 17,010
        push 17,011
        push 17,012
        move 010,1
        move 011,2
        move 012,3
write_all_loop:
        move 1,010
        move 2,011
        move 3,012
        pushj 17,dsys_write_words
        jumple 1,write_all_error
        jumpl 012,write_all_advance
        camle 1,012
         jrst write_all_error
write_all_advance:
        add 011,1
        sub 012,1
        jumpn 012,write_all_loop
        setz 1,
        jrst write_all_return
write_all_error:
        seto 1,
write_all_return:
        pop 17,012
        pop 17,011
        pop 17,010
        popj 17,
write_all_bad:
        seto 1,
        popj 17,
write_all_empty:
        setz 1,
        popj 17,
