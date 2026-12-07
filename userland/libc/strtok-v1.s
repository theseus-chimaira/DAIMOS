; Stateful C tokenizer, one native word of private state.
; Skip delimiter runs until the first token byte; the same set
; scan then detects the token end. Delimiters may change per call.
        .bss
strtok_next_v1:
        .blkw 1
        .text
        .globl strtok
strtok:
        move 3,1
        jumpn 3,strtok_start_v1
        move 3,strtok_next_v1
        jumpe 3,strtok_done_v1
strtok_start_v1:
        setz 1,
strtok_scan_v1:
        ldb 5,3
        jumpe 5,strtok_eof_v1
        move 4,2
strtok_set_v1:
        ldb 6,4
        jumpe 6,strtok_accept_v1
        came 5,6
         jrst strtok_set_next_v1
        jumpe 1,strtok_advance_v1
        setz 0,
        dpb 0,3
        ibp 3
        movem 3,strtok_next_v1
        popj 17,
strtok_set_next_v1:
        ibp 4
        jrst strtok_set_v1
strtok_accept_v1:
        jumpe 1,strtok_mark_v1
        jrst strtok_advance_v1
strtok_mark_v1:
        move 1,3
strtok_advance_v1:
        ibp 3
        jrst strtok_scan_v1
strtok_eof_v1:
        setzm strtok_next_v1
strtok_done_v1:
        popj 17,
