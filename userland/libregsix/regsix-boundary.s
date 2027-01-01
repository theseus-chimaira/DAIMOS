; AC1 raw SIXBIT, AC2 position, AC3 length, AC4 RX_BOW or RX_EOW.
; u_s6_digit clobbers AC1..3 only; local word test clobbers AC1 only.
; The two adjacent digits must have opposite word membership.
        .text
        .globl regsix_boundary
regsix_boundary:
        subi 4,013
        move 5,1
        move 6,2
        move 7,3
        setz 1,
        jumpe 6,rx_boundary_before
        move 1,5
        subi 2,1
        pushj 17,u_s6_digit
        pushj 17,rx_word
rx_boundary_before:
        came 1,4
         jrst rx_boundary_miss
        setz 1,
        caml 6,7
         jrst rx_boundary_after
        move 1,5
        move 2,6
        pushj 17,u_s6_digit
        pushj 17,rx_word
rx_boundary_after:
        xor 1,4
        popj 17,
rx_boundary_miss:
        setz 1,
        popj 17,
; Word characters are digits, uppercase letters and underscore.
rx_word:
        cail 1,020
         caile 1,031
          jrst rx_word_alpha
        jrst rx_word_yes
rx_word_alpha:
        cail 1,041
         caile 1,072
          jrst rx_word_last
        jrst rx_word_yes
rx_word_last:
        caie 1,077
         tdza 1,1
rx_word_yes:
        movei 1,1
        popj 17,
