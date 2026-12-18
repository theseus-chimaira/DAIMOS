; Search raw packed SIXBIT characters with one byte pointer.
; AC1 source, AC2 length, AC3 start, AC4 digit (0..63).
; Returns absolute character index or -1. Length <= 0777777.
; No read at or beyond length, including empty/null input.
        .text
        .globl u_s6_find
; Search the raw SIXBIT payload within its explicit length; return the absolute match index or -1.
u_s6_find:
        caml 3,2
         jrst s6find_miss
        move 7,4
        move 5,3
        sub 2,3
        idivi 3,6
        add 1,3
        imuli 4,6
        movn 4,4
        addi 4,044
        lsh 4,014
        iori 4,0600
        hrl 1,4
s6find_loop:
        ildb 0,1
        camn 0,7
         jrst s6find_hit
        addi 5,1
        sojg 2,s6find_loop
s6find_miss:
        seto 1,
        popj 17,
s6find_hit:
        move 1,5
        popj 17,
