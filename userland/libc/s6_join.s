; Join two length-bounded SIXBIT strings with one SIXBIT digit.
; Left tail is zero-padded; ignore unused right tail bits.
; u_s6_join(dst,left,left_len,separator,right,right_len)
; All lengths in characters, destination capacity supplied by caller.
; Native C ABI: AC1..4, right at -1(SP), right_len at -2(SP).
; Return number of payload words. Sources must not overlap destination.
; No counted header, RUN knowledge or DSH variable layout.
        .text
        .globl u_s6_join
; Join disjoint packed payloads with the requested separator and return the number of payload words.
u_s6_join:
        move 5,-1(17)
        move 6,-2(17)
        push 17,010
        push 17,011
        push 17,012
        push 17,013
        move 010,1             ; original destination
        move 011,5             ; right source
        move 012,6             ; right length
        move 7,4               ; separator digit
        idivi 3,6              ; complete left words, remainder
        jumpe 3,s6join_left_tail
s6join_left:
        move 0,(2)
        movem 0,(1)
        addi 2,1
        addi 1,1
        sojg 3,s6join_left
s6join_left_tail:
        setz 5,                ; pending output word
        jumpe 4,s6join_sep
        move 5,(2)
s6join_sep:
        imuli 4,6
        movei 6,036
        sub 6,4
        lsh 7,(6)
        ior 5,7
        addi 4,6               ; bits occupied in pending word
        movei 6,044
        sub 6,4                ; unused bits
        movn 4,4               ; right shift count
        idivi 012,6            ; complete right words, remainder
        jumpe 012,s6join_right_tail
s6join_right:
        move 0,(011)
        lsh 0,(4)
        ior 5,0
        movem 5,(1)
        addi 1,1
        move 5,(011)
        lsh 5,(6)
        addi 011,1
        sojg 012,s6join_right
s6join_right_tail:
        jumpe 013,s6join_store
        move 0,(011)
        imuli 013,6
        movei 7,044
        sub 7,013             ; unused bits in partial right word
        movn 2,7
        lsh 0,(2)
        lsh 0,(7)
        move 2,0
        lsh 0,(4)
        ior 5,0
        camg 013,6             ; partial right fits pending word?
         jrst s6join_store
        movem 5,(1)
        addi 1,1
        move 5,2
        lsh 5,(6)
s6join_store:
        movem 5,(1)
        addi 1,1
        sub 1,010
        pop 17,013
        pop 17,012
        pop 17,011
        pop 17,010
        popj 17,
