; Native word-addressed implementation of dsh_heap.c (V298B).
; Live block: full-word length preceding payload. Free block adds
; a next pointer in its first payload word. Address-ordered first fit,
; upper splitting, two disjoint pools (951-word mapped reserve).
; No metadata changes before
; successful BRK extension. All public unsigned bounds retained.
        .abi native71
        .text
        .globl dsh_heap_alloc
        .globl dsh_heap_grow
        .globl dsh_heap_trim
        .globl dsh_heap_free
        .globl dsh_heap_reserve

; AC10 need including header, AC11 requested break. AC3 free link.
dsh_heap_alloc:
        cail 1,1
         cail 1,0777776
          jrst hp_zero
        push 17,10
        push 17,11
        movei 10,1(1)
        skipe dsh_heap_reserve
         jrst hp_scan
        movei 6,01667
        movem 6,dsh_heap_reserve
        setzm dsh_heap_reserve+1
        movei 6,dsh_heap_reserve
        movem 6,dsh_heap_free_list
hp_scan:
        movei 3,dsh_heap_free_list
        skipn 1,dsh_heap_free_list
         jrst hp_extend
hp_fit:
        move 4,(1)
        camge 4,10
         jrst hp_next
        sub 4,10
        caig 4,1
         jrst hp_whole
        movem 4,(1)
        add 1,4
        jrst hp_publish
hp_whole:
        move 4,1(1)
        movem 4,(3)
        jrst hp_payload
hp_next:
        movei 3,1(1)
        skipn 1,(3)
         jrst hp_extend
        jrst hp_fit
hp_extend:
        setz 1,
        pushj 17,dsys_brk
        camn 1,[-1]
         jrst hp_alloc_fail
        movei 4,0777777
        sub 4,1
        camle 10,4
         jrst hp_alloc_fail
        move 11,1
        add 11,10
        move 1,11
        pushj 17,dsys_brk
        came 1,11
         jrst hp_alloc_fail
        sub 1,10
hp_publish:
        movem 10,(1)
hp_payload:
        addi 1,1
        jrst hp_alloc_return
hp_alloc_fail:
        setz 1,
hp_alloc_return:
        pop 17,11
        pop 17,10
        popj 17,

; AC10 block, AC11 need, AC12 span, AC13 adjacent free block or zero,
; AC14 pointer to the incoming free-list link. AC6 end of old block.
dsh_heap_grow:
        jumpe 1,hp_zero
        cail 2,1
         cail 2,0777776
          jrst hp_zero
        addi 2,1
        camg 2,-1(1)
         jrst hp_one
        add 17,[5,,5]
        movei 0,-4(17)
        hrli 0,10
        blt 0,(17)
        movei 10,-1(1)
        move 11,2
        move 12,(10)
        move 6,10
        add 6,12
        movei 14,dsh_heap_free_list
        move 13,(14)
hp_gscan:
        jumpe 13,hp_gspan
        caml 13,6
         jrst hp_gadj
        movei 14,1(13)
        move 13,(14)
        jrst hp_gscan
hp_gadj:
        came 13,6
         jrst hp_gnot
        add 12,(13)
        jrst hp_gspan
hp_gnot:
        setz 13,
hp_gspan:
        caml 12,11
         jrst hp_gmerge
        setz 1,
        pushj 17,dsys_brk
        move 3,10
        add 3,12
        came 1,3
         jrst hp_gfail
        move 3,11
        sub 3,12
        movei 4,0777777
        sub 4,1
        camle 3,4
         jrst hp_gfail
        add 1,3
        move 12,1
        pushj 17,dsys_brk
        came 1,12
         jrst hp_gfail
        move 12,11
hp_gmerge:
        jumpe 13,hp_gpublish
        move 3,12
        sub 3,11
        move 4,1(13)
        caig 3,1
         jrst hp_gunlink
        move 2,10
        add 2,11
        movem 4,1(2)
        movem 3,(2)
        movem 2,(14)
        move 12,11
        jrst hp_gpublish
hp_gunlink:
        movem 4,(14)
hp_gpublish:
        movem 12,(10)
        movei 1,1
        jrst hp_greturn
hp_gfail:
        setz 1,
hp_greturn:
        movei 0,10
        hrli 0,-4(17)
        blt 0,14
        sub 17,[5,,5]
        popj 17,

; Trim a live suffix and return it through the ordinary free path.
dsh_heap_trim:
        jumpe 1,hp_void
        cail 2,1
         cail 2,0777776
          popj 17,
        addi 2,1
        move 3,-1(1)
        sub 3,2
        caig 3,1
         popj 17,
        movem 2,-1(1)
        add 1,2
        movem 3,-1(1)
        jrst dsh_heap_free

; AC10 block, AC11 incoming link. AC2 previous block, AC3 current,
; AC6 incoming link of previous. Coalesce before publishing link.
dsh_heap_free:
        jumpe 1,hp_void
        push 17,10
        push 17,11
        movei 10,-1(1)
        setz 2,
        movei 11,dsh_heap_free_list
        move 3,(11)
hp_fscan:
        jumpe 3,hp_fprev
        caml 3,10
         jrst hp_fprev
        move 2,3
        move 6,11
        movei 11,1(3)
        move 3,(11)
        jrst hp_fscan
hp_fprev:
        jumpe 2,hp_fnext
        move 4,2
        add 4,(2)
        came 4,10
         jrst hp_fnext
        move 4,(10)
        addm 4,(2)
        move 10,2
        move 11,6
hp_fnext:
        jumpe 3,hp_fpublish
        move 4,10
        add 4,(10)
        came 4,3
         jrst hp_fpublish
        move 4,(3)
        addm 4,(10)
        move 3,1(3)
hp_fpublish:
        movem 3,1(10)
        movem 10,(11)
        jumpn 3,hp_freturn
        setz 1,
        pushj 17,dsys_brk
        move 4,10
        add 4,(10)
        came 1,4
         jrst hp_freturn
        move 1,10
        pushj 17,dsys_brk
        camn 1,10
         setzm (11)
hp_freturn:
        pop 17,11
        pop 17,10
hp_void:
        popj 17,
hp_one:
        movei 1,1
        popj 17,
hp_zero:
        setz 1,
        popj 17,

        .bss
dsh_heap_free_list:
        .block 1
; Static native heap reserve, sized in words.
dsh_heap_reserve:
        .block 01667
