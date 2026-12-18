; LOGSTORE-owned LOGCTL operations, after fixed privilege and op checks.
; AC2=operation, AC3=argument, AC4=user buffer.
        .text
        .globl logstore_sys_ops
; Marshal LOGCTL WAIT or a mapped 128-word buffer; release mapping after
; I/O.
logstore_sys_ops:
        caie    2,7
        jrst    logstore_sys_buffer
        move    1,3                    ; WAIT producer sequence
        movei   5,5
        jrst    logstore_mres_dispatch
logstore_sys_buffer:
        move    7,3                    ; relative block
        move    1,4
        movei   5,0200
        pushj   17,native_sys_map_span
        jumpe   1,kret_neg1
        caie    2,010
        jrst    logstore_sys_io
        movei   5,4                    ; APPEND
        jrst    logstore_sys_call
logstore_sys_io:
        movei   5,1(2)                 ; READ=2, WRITE=3
        move    2,1                    ; mapped block
        move    1,7
logstore_sys_call:
        pushj   17,logstore_mres_dispatch
        jrst    vm_user_mapping_release
