        .abi native71
        .text
        .globl regsix_glob
; AC1=text, AC2=len, AC3=pattern, AC4=quote, stack first,last.
; AC5/6=pattern position/end, AC7=text position, AC10=star retry.
; AC11=pattern digit, AC12/13=divide pair. All input lengths and
; offsets are nonnegative halfwords before entering the loop.
regsix_glob:
        move 5,-1(17)
        move 6,-2(17)
        move 0,2
        ior 0,5
        ior 0,6
        tlne 0,0777777
         jrst glob_invalid
        camle 5,6
         jrst glob_invalid
        jumpn 1,glob_text_ok
        jumpn 2,glob_invalid
glob_text_ok:
        jumpn 3,glob_pattern_ok
        jumpn 6,glob_invalid
glob_pattern_ok:
        add 17,[4,,4]
        movei 0,-3(17)
        hrli 0,10
        blt 0,(17)
        setzb 7,10
glob_next:
        caml 5,6
         jrst glob_end
        move 12,5
        idivi 12,6
        add 12,3
        imuli 13,6
        move 11,(12)
        lsh 11,-036(13)
        andi 11,077
        caie 11,012
         cain 11,037
          jrst glob_wild
glob_literal:
        caml 7,2
         jrst glob_no
        move 12,7
        idivi 12,6
        add 12,1
        imuli 13,6
        move 12,(12)
        lsh 12,-036(13)
        andi 12,077
        came 11,12
         jrst glob_retry
glob_advance:
        aoj 5,
        aoja 7,glob_next
glob_wild:
        jumpe 4,glob_unquoted
        move 12,5
        lsh 12,-5
        add 12,4
        move 13,(12)
        move 12,5
        andi 12,037
        movn 12,12
        lsh 13,(12)
        trne 13,1
         jrst glob_literal
glob_unquoted:
        cain 11,012
         jrst glob_star
        caml 7,2
         jrst glob_no
        jrst glob_advance
glob_star:
        aoj 5,
        move 10,7
        hrli 10,(5)
        jrst glob_next
glob_end:
        camn 7,2
         jrst glob_yes
        jumpe 10,glob_no
        hlrz 12,10
        camn 12,6
         jrst glob_yes
glob_retry:
        jumpe 10,glob_no
        hrrz 12,10
        caml 12,2
         jrst glob_no
        aoj 10,
        hlrz 5,10
        hrrz 7,10
        jrst glob_next
glob_no:
        tdza 1,1
glob_yes:
        movei 1,1
        movei 0,10
        hrli 0,-3(17)
        blt 0,13
        sub 17,[4,,4]
        popj 17,
glob_invalid:
        setz 1,
        popj 17,
