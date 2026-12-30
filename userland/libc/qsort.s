; In-place heapsort over native 9-bit C character arrays.
; AC1 base byte pointer, AC2 count, AC3 element size, AC4 comparator.
; The seven preserved ACs hold all live heap coordinates across calls:
; 10 base, 11 stride, 12 comparator, 13 last, 14 build cursor,
; 15 parent, 16 selected child. Coordinates are absolute character
; positions (word address * 4 + byte index), not raw byte pointers.
; Valid arrays fit the local address space; doubling a coordinate fits
; a signed 36-bit word. No auxiliary storage or recursive heap calls.
        .text
        .globl qsort
qsort:
        jumpe 1,qsort_return
        caig 2,1
         popj 17,
        jumple 3,qsort_return
        jumpe 4,qsort_return
        add 17,[7,,7]
        movei 0,0777772(17)
        hrli 0,10
        blt 0,(17)
        move 11,3
        move 12,4
        ; Canonical local POINT 9: byte 0 has P=33 (octal), byte 3 P=0.
        hrrz 10,1
        lsh 10,2
        ; Decimal P=27,18,9,0 has low two bits 3,2,1,0.
        ldb 5,[POINT 2,1,5]
        xori 5,3
        add 10,5
        move 13,2
        subi 13,1
        imul 13,11
        add 13,10
        lsh 2,-1
        imul 2,11
        move 14,10
        add 14,2
qsort_next:
        camn 14,10
         jrst qsort_extract
        sub 14,11
        move 15,14
        jrst qsort_sift
qsort_extract:
        camn 13,10
         jrst qsort_done
        move 15,10
        move 16,13
        pushj 17,qsort_exchange
        sub 13,11
qsort_sift:
        move 16,15
        lsh 16,1
        sub 16,10
        add 16,11
        camle 16,13
         jrst qsort_next
        caml 16,13
         jrst qsort_parent
        move 1,16
        move 2,16
        add 2,11
        move 4,12
        pushj 17,qsort_pointers
        jumpge 1,qsort_parent
        add 16,11
qsort_parent:
        move 1,15
        move 2,16
        move 4,12
        pushj 17,qsort_pointers
        jumpge 1,qsort_next
        pushj 17,qsort_exchange
        move 15,16
        jrst qsort_sift
qsort_done:
        movei 0,10
        hrli 0,0777772(17)
        blt 0,16
        sub 17,[7,,7]
qsort_return:
        popj 17,

; Form canonical pointers and tail-dispatch to the selected action.
; AC4 is the comparator or the local exchange continuation.
qsort_exchange:
        move 1,15
        move 2,16
        movei 4,qsort_swap
qsort_pointers:
        move 3,1
        andi 3,3
        lsh 1,-2
        hll 1,qsort_positions(3)
        move 3,2
        andi 3,3
        lsh 2,-2
        hll 2,qsort_positions(3)
        jrst (4)

; Both heap positions remain live in their preserved ACs.
qsort_swap:
        move 3,11
qsort_swap_loop:
        ldb 4,1
        ldb 5,2
        dpb 5,1
        dpb 4,2
        ibp 1
        ibp 2
        sojg 3,qsort_swap_loop
        popj 17,

; Top halves of the four canonical local 9-bit byte pointers.
qsort_positions:
        .word 0331100000000
        .word 0221100000000
        .word 0111100000000
        .word 0001100000000
