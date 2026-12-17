; Native compact NAME=VALUE encoder. Same ABI as dsh_append_env_record:
; AC1 block, AC2 capacity, AC3 used pointer, AC4 one-word variable.
; No writes on invalid length/overflow; count-only when capacity is short.
; Variable payload consists of canonical zero-padded name/value words.
; AC10..15 preserved. AC6 is the positive value shift, AC7 carry.
        .text
        .globl dsh_append_env_record
; Encode one canonical NAME=VALUE record or count its words, validating
; lengths and capacity.
dsh_append_env_record:
        push 17,010
        push 17,011
        push 17,012
        push 17,013
        push 17,014
        push 17,015
        move 010,1
        move 011,2
        move 012,3
        move 4,(4)
        hrrz 013,4
        jumpe 013,env_bad
        ldb 5,[POINT 7,4,17]
        ldb 6,[POINT 7,4,10]
        caile 5,0100
         jrst env_bad
        caile 6,0100
         jrst env_bad
        movei 015,1(5)
        add 015,6
        caile 015,0146
         jrst env_bad
        movei 1,5(015)
        idivi 1,6
        addi 1,1
        move 3,(012)
        add 1,3
        caile 1,0300
         jrst env_bad
        movem 1,(012)
        camle 1,011
         jrst env_ok
        movei 011,(010)
        add 011,1             ; exclusive output end
        movei 014,(010)
        add 014,3
        movem 015,(014)
        addi 014,1
        ; Value words; then divide name length once.
        movei 3,5(6)
        idivi 3,6
        idivi 5,6
        jumpe 5,env_name_tail
env_name:
        move 0,(013)
        movem 0,(014)
        addi 013,1
        addi 014,1
        sojg 5,env_name
env_name_tail:
        setz 7,
        jumpe 6,env_equal
        move 7,(013)
        addi 013,1
env_equal:
        imuli 6,6
        movei 1,036
        sub 1,6
        movei 0,035           ; SIXBIT '='
        lsh 0,(1)
        ior 7,0
        addi 6,6
        movn 1,6
        movei 2,044
        sub 2,6
        jumpe 3,env_tail
env_value:
        move 0,(013)
        lsh 0,(1)
        ior 7,0
        movem 7,(014)
        addi 014,1
        move 7,(013)
        lsh 7,(2)
        addi 013,1
        sojg 3,env_value
env_tail:
        camge 014,011
         movem 7,(014)
env_ok:
        setz 1,
        jrst env_return
env_bad:
        seto 1,
env_return:
        pop 17,015
        pop 17,014
        pop 17,013
        pop 17,012
        pop 17,011
        pop 17,010
        popj 17,
