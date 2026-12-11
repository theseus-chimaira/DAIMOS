; Packed-only native71 text reader. Portable reference: text.c.
; AC10 reader (zero for shared FD), AC11 fd, AC12 destination,
; AC13 capacity minus payload, AC14 words remaining, AC15 length.
; Keep exact syscall request counts and buffered cursor semantics.
        .abi native71
        .text
        .globl u_text_open_fd
        .globl u_text_getpacked
        .globl u_text_getpacked_fd
        .globl u_text_gets6
u_text_open_fd:
        jumpe 1,tx_bad_open_v298b
        jumpl 2,tx_bad_open_v298b
        movem 2,(1)
        setzm 1(1)
        setzb 1,2(1)
        popj 17,
tx_bad_open_v298b:
        seto 1,
        popj 17,

u_text_getpacked_fd:
        move 4,3
        move 3,2
        move 2,1
        setz 1,
        jrst tx_packed_v298b
u_text_getpacked:
        jumpe 1,tx_error_v298b
        move 4,3
        move 3,2
        move 2,(1)
tx_packed_v298b:
        jumpl 2,tx_error_v298b
        jumpe 3,tx_error_v298b
        jumpe 4,tx_error_v298b
        add 17,[7,,7]
        movei 0,-6(17)
        hrli 0,10
        blt 0,-1(17)
        move 10,1
        move 11,2
        move 12,3
        move 13,4
        movei 2,(17)
        movei 3,1
        pushj 17,tx_read_v298b
        jumpe 1,tx_eof_v298b
        caie 1,1
         jrst tx_fail_v298b
        move 15,(17)
        move 1,15
        lsh 1,-036
        caie 1,1
         jrst tx_fail_v298b
        tlz 15,0777700
        move 4,15
        addi 4,5
        ; IDIV requires a quotient/remainder pair: use scratch AC4/5.
        idivi 4,6
        move 14,4
        ; Payload is nonnegative. Capacity is a full unsigned word.
        jumpl 13,tx_fit_v298b
        camge 13,14
         jrst tx_drain_v298b
tx_fit_v298b:
        sub 13,14
        jumpe 14,tx_pad_v298b
tx_payload_v298b:
        move 2,12
        move 3,14
        pushj 17,tx_read_v298b
        jumple 1,tx_fail_v298b
        camle 1,14
         jrst tx_fail_v298b
        add 12,1
        sub 14,1
        jumpg 14,tx_payload_v298b
tx_pad_v298b:
        jumpe 13,tx_success_v298b
tx_zero_v298b:
        setzm (12)
        addi 12,1
        sojn 13,tx_zero_v298b
tx_success_v298b:
        move 1,15
        jrst tx_return_v298b
; An oversized record drains one word per request; never touches dst.
tx_drain_v298b:
        movei 2,(17)
        movei 3,1
        pushj 17,tx_read_v298b
        caie 1,1
         jrst tx_fail_v298b
        sojg 14,tx_drain_v298b
tx_fail_v298b:
        hrroi 1,0777776
        jrst tx_return_v298b
tx_eof_v298b:
        seto 1,
tx_return_v298b:
        movei 0,10
        hrli 0,-6(17)
        blt 0,15
        sub 17,[7,,7]
        popj 17,
tx_error_v298b:
        hrroi 1,0777776
        popj 17,
; Private read: AC2 dst, AC3 requested words; buffered mode reads one
; word from the cursor, refilling exactly 16 words only when exhausted.
; AC10/11 are inherited from tx_packed and survive the syscall.
tx_read_v298b:
        jumpn 10,tx_buffered_v298b
        move 1,11
        jrst dsys_read_words
tx_buffered_v298b:
        move 4,1(10)
        came 4,2(10)
         jrst tx_one_v298b
        push 17,2
        move 1,(10)
        movei 2,3(10)
        movei 3,020
        pushj 17,dsys_read_words
        pop 17,2
        jumple 1,tx_read_done_v298b
        movem 1,2(10)
        setzb 4,1(10)
tx_one_v298b:
        add 4,10
        move 1,3(4)
        movem 1,(2)
        aos 1(10)
        movei 1,1
tx_read_done_v298b:
        popj 17,

u_text_gets6:
        jumpe 2,tx_error_v298b
        jumpl 3,tx_counted_v298b
        caige 3,2
         jrst tx_error_v298b
tx_counted_v298b:
        push 17,10
        move 10,2
        addi 2,1
        subi 3,1
        pushj 17,u_text_getpacked
        jumpl 1,tx_counted_done_v298b
        movem 1,(10)
tx_counted_done_v298b:
        pop 17,10
        popj 17,
