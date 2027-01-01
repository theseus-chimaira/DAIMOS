; Expand a raw replacement through packed SIXBIT byte pointers.
; Native71: AC1 dst, AC2 capacity, AC3 template, AC4 count;
; -1(SP) text, -2(SP) len, -3(SP) match, -4(SP) groups.
; AC2 counts remaining room, AC4 remaining template digits.
; Captures are pairs of signed half-open offsets, -1 means unmatched.
        .text
        .globl regsix_expand
regsix_expand:
        move 5,-1(17)
        move 6,-2(17)
        move 7,-3(17)
        move 0,-4(17)
        jumpe 7,rx_expand_bad
        jumpl 0,rx_expand_bad
        caile 0,011
         jrst rx_expand_bad
        tlne 2,0777777
         jrst rx_expand_bad
        tlne 4,0777777
         jrst rx_expand_bad
        tlne 6,0777777
         jrst rx_expand_bad
        jumpn 1,rx_expand_dst
        jumpn 2,rx_expand_bad
rx_expand_dst:
        jumpn 3,rx_expand_tpl
        jumpn 4,rx_expand_bad
rx_expand_tpl:
        jumpn 5,rx_expand_text
        jumpn 6,rx_expand_bad
rx_expand_text:
        push 17,010
        push 17,011
        push 17,012
        push 17,013
        push 17,014
        move 010,5
        move 011,6
        move 012,7
        move 013,0
        move 014,2
        hrli 1,0440600
        hrli 3,0440600
rx_expand_next:
        jumpe 4,rx_expand_done
        ildb 0,3
        subi 4,1
        caie 0,074
         jrst rx_expand_plain
        jumpe 4,rx_expand_invalid
        ildb 0,3
        subi 4,1
        cail 0,021
         caile 0,031
          jrst rx_expand_literal
        move 5,0
        subi 5,020
        camle 5,013
         jrst rx_expand_invalid
        jrst rx_expand_group
rx_expand_plain:
        caie 0,006
         jrst rx_expand_literal
        setz 5,
rx_expand_group:
        lsh 5,1
        add 5,012
        skipge 6,(5)
         jrst rx_expand_next
        move 7,1(5)
        camge 7,6
         jrst rx_expand_invalid
        camle 7,011
         jrst rx_expand_invalid
        sub 7,6
        camle 7,2
         jrst rx_expand_space
        sub 2,7
        jumpe 7,rx_expand_next
        move 5,7
        ; Construct a local byte pointer just before the first digit.
        idivi 6,6
        add 6,010
        imuli 7,-6
        lsh 7,036
        hrli 6,0440600
        add 6,7
rx_expand_copy:
        ildb 0,6
        idpb 0,1
        sojg 5,rx_expand_copy
        jrst rx_expand_next
rx_expand_literal:
        sojl 2,rx_expand_space
        idpb 0,1
        jrst rx_expand_next
rx_expand_done:
        sub 014,2
        jumpe 014,rx_expand_result
        ; Every written digit replaced its previous value. Clear only
        ; unused low bits of the final word to produce canonical padding.
        ldb 5,[0360600,,1]
        hrrz 6,1
        movn 7,5
        move 0,(6)
        lsh 0,(7)
        lsh 0,(5)
        movem 0,(6)
rx_expand_result:
        move 1,014
        jrst rx_expand_return
rx_expand_invalid:
        seto 1,
        jrst rx_expand_return
rx_expand_space:
        hrroi 1,0777776
rx_expand_return:
        pop 17,014
        pop 17,013
        pop 17,012
        pop 17,011
        pop 17,010
        popj 17,
rx_expand_bad:
        seto 1,
        popj 17,
