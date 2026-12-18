; AC1 = first stream, AC2 = second, AC3 = nonnegative count.
; Return first unequal index or count, using volatile registers only.
        .text
        .globl u_word_equal_prefix
; Return the number of matching words at the start of two bounded word spans.
u_word_equal_prefix:
        move 4,3
        jumple 3,word_prefix_done
word_prefix_loop:
        move 5,(1)
        came 5,(2)
         jrst word_prefix_done
        addi 1,1
        addi 2,1
        sojg 3,word_prefix_loop
word_prefix_done:
        move 1,4
        sub 1,3
        popj 17,
