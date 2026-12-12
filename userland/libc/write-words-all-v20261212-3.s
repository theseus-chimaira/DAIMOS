; Compact native implementation of u_write_words_all in u.c.
; AC1 fd, AC2 word pointer, AC3 unsigned count. Short positive writes
; advance both pointer and count; zero/error/overreported writes fail.
; A negative descriptor or nonempty null buffer is invalid.
        .text
        .globl u_write_words_all
u_write_words_all:
        jumpl 1,write_all_bad_v3
        jumpe 3,write_all_empty_v3
        jumpe 2,write_all_bad_v3
        push 17,010
        push 17,011
        push 17,012
        move 010,1
        move 011,2
        move 012,3
write_all_loop_v3:
        move 1,010
        move 2,011
        move 3,012
        pushj 17,dsys_write_words
        jumple 1,write_all_error_v3
        jumpl 012,write_all_advance_v3
        camle 1,012
         jrst write_all_error_v3
write_all_advance_v3:
        add 011,1
        sub 012,1
        jumpn 012,write_all_loop_v3
        setz 1,
        jrst write_all_return_v3
write_all_error_v3:
        seto 1,
write_all_return_v3:
        pop 17,012
        pop 17,011
        pop 17,010
        popj 17,
write_all_bad_v3:
        seto 1,
        popj 17,
write_all_empty_v3:
        setz 1,
        popj 17,
