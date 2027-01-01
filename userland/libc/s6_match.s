; Compare a bounded raw SIXBIT pattern at source positions 0..last.
; AC1 source, AC2 last, AC3 pattern, AC4 first; count at -1(SP).
; The caller admits both ranges. No source read for zero count.
; Only volatile accumulators; no private stack or scratch storage.
        .text
        .globl u_s6_match
u_s6_match:
        skipn 7,-1(17)
         jrst s6match_hit
        ; Build preincrement byte pointers, including unaligned patterns.
        idivi 4,6
        add 3,4
        imuli 5,6
        movn 5,5
        addi 5,044
        lsh 5,014
        iori 5,0600
        hrl 3,5
        hrli 1,0440600
s6match_outer:
        ; Preserve both origins while trying one candidate position.
        move 5,1
        move 6,3
        move 7,-1(17)
s6match_loop:
        ildb 0,5
        ildb 4,6
        camn 0,4
         sojg 7,s6match_loop
        ; A mismatch leaves the remaining count positive.
        jumpe 7,s6match_hit
        ibp 1
        sojge 2,s6match_outer
        tdza 1,1
s6match_hit:
        movei 1,1
        popj 17,
