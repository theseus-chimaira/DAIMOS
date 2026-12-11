; Experimental native71 SIXBIT option scanner V297.
; C reference: libc/s6_getopt-v1.c. Public ABI unchanged.
; AC10=spec, AC11=word, AC12=next, AC13=result, AC14=offset,
; AC15=spec index, AC16=sign-biased spec length.
; AC7=word length (later sign-biased), AC6=result kind.
; Keep full unsigned 36-bit comparisons; do not assume 18-bit lengths.
        .abi native71
        .text
        .globl s6_getopt_v1
s6_getopt_v1:
        add 17,[7,,7]
        movei 0,-6(17)
        hrli 0,10
        blt 0,(17)
        move 10,1
        move 11,2
        move 12,3
        move 13,4
        move 14,(13)
        setzm 1(13)
        movei 1,077
        movem 1,2(13)
        setzm 3(13)
        setzm 4(13)
        setzm 5(13)
        setzm 6(13)
        skipn 1(10)
         jrst s6o_validate_v297
        move 1,10
        movei 2,0
        pushj 17,s6o_char_v297
        cain 1,072
         aos 3(13)
s6o_validate_v297:
        move 15,3(13)
        move 16,1(10)
        tlc 16,0400000
; Validate the complete descriptor even if options have ended.
s6o_vloop_v297:
        move 6,15
        tlc 6,0400000
        caml 6,16
         jrst s6o_valid_v297
        move 1,10
        move 2,15
        pushj 17,s6o_char_v297
        cail 1,0101
         caile 1,0132
          jrst s6o_digit_v297
        jrst s6o_vnext_v297
s6o_digit_v297:
        cail 1,060
         caile 1,071
          jrst s6o_bad_v297
s6o_vnext_v297:
        addi 15,1
        move 6,15
        tlc 6,0400000
        caml 6,16
         jrst s6o_valid_v297
        move 1,10
        move 2,15
        pushj 17,s6o_char_v297
        cain 1,072
         addi 15,1
        jrst s6o_vloop_v297
s6o_valid_v297:
        cain 14,0777777
         jrst s6o_end_v297
        jumpe 11,s6o_end_v297
        move 7,1(11)
        jumpl 7,s6o_word_v297
        caige 7,2
         jrst s6o_end_v297
s6o_word_v297:
        move 1,11
        movei 2,0
        pushj 17,s6o_char_v297
        caie 1,055
         jrst s6o_end_v297
        jumpn 14,s6o_offset_v297
        caie 7,2
         jrst s6o_start_v297
        move 1,11
        movei 2,1
        pushj 17,s6o_char_v297
        caie 1,055
         jrst s6o_start_v297
        aos 1(13)
        jrst s6o_end_v297
s6o_start_v297:
        movei 14,1
s6o_offset_v297:
        tlc 7,0400000
        move 6,14
        tlc 6,0400000
        caml 6,7
         jrst s6o_bad_v297
        move 1,11
        move 2,14
        pushj 17,s6o_char_v297
        addi 14,1
        movem 1,2(13)
        cain 1,072
         jrst s6o_unknown_v297
        move 15,3(13)
; First match wins, including duplicate option letters.
s6o_find_v297:
        move 6,15
        tlc 6,0400000
        caml 6,16
         jrst s6o_unknown_v297
        move 1,10
        move 2,15
        pushj 17,s6o_char_v297
        camn 1,2(13)
         jrst s6o_match_v297
        addi 15,1
        jrst s6o_find_v297
s6o_match_v297:
        movei 6,1
        addi 15,1
        move 2,15
        tlc 2,0400000
        caml 2,16
         jrst s6o_finish_v297
        move 1,10
        move 2,15
        pushj 17,s6o_char_v297
        caie 1,072
         jrst s6o_finish_v297
; Option argument: borrow payload and record the first character.
        move 2,14
        tlc 2,0400000
        caml 2,7
         jrst s6o_next_v297
        move 2,(11)
        movem 2,4(13)
        move 2,1(11)
        sub 2,14
        movem 2,5(13)
        movem 14,6(13)
        jrst s6o_consume_v297
s6o_next_v297:
        jumpe 12,s6o_missing_v297
        move 2,(12)
        move 3,1(12)
        movem 2,4(13)
        movem 3,5(13)
        aos 1(13)
        jrst s6o_consume_v297
s6o_missing_v297:
        movei 6,3
s6o_consume_v297:
        move 14,1(11)
s6o_finish_v297:
        came 14,1(11)
         jrst s6o_publish_v297
        aos 1(13)
        movei 14,0
s6o_publish_v297:
        movem 14,(13)
        move 1,6
        jrst s6o_return_v297
s6o_unknown_v297:
        movei 6,2
        jrst s6o_finish_v297
s6o_end_v297:
        movei 1,0777777
        movem 1,(13)
        setz 1,
        jrst s6o_return_v297
s6o_bad_v297:
        seto 1,
s6o_return_v297:
        movei 0,10
        hrli 0,-6(17)
        blt 0,16
        sub 17,[7,,7]
        popj 17,
; Full unsigned index / 6, as in the compiler's native71 lowering.
; AC1=view, AC2=index. Clobbers AC1,AC4,AC5 only.
; The 71-bit dividend holds the unsigned 36-bit input (no truncation).
s6o_char_v297:
        move 4,2
        move 5,2
        lsh 4,-43
        tlz 5,0400000
        divi 4,6
        add 4,(1)
        imuli 5,6
        move 1,(4)
        lsh 1,-036(5)
        andi 1,077
        addi 1,040
        popj 17,
