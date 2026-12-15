; Disk-swap MRES only. Paired mode publication, unchanged semantics.
        .text
        .globl proc_storage_exchange_modes
; int proc_storage_exchange_modes(a_slot,b_slot)
; Change RESIDENT A (0) to DISK (1), and DISK B (1) to RESIDENT (0).
; Caller holds both PROC_TRANSITION locks and must have published both
; VM and backing records. AC10/AC11 preserve the slot IDs across calls.
; Both expected modes are validated before either bit pair changes.
proc_storage_exchange_modes:
        jumpe   1,proc_storage_exchange_invalid
        jumpe   2,proc_storage_exchange_invalid
        camn    1,2
        jrst    proc_storage_exchange_invalid
        push    17,010
        push    17,011
        move    010,1
        move    011,2
        move    1,010
        setz    2,
        pushj   17,proc_storage_expect
        jumpn   1,proc_storage_exchange_fail
        move    1,011
        movei   2,1
        pushj   17,proc_storage_expect
        jumpn   1,proc_storage_exchange_fail
        move    1,010
        movei   2,0
        movei   3,1
        pushj   17,proc_storage_publish
        jumpn   1,proc_storage_exchange_invariant
        move    1,011
        movei   2,1
        setz    3,
        pushj   17,proc_storage_publish
        jumpn   1,proc_storage_exchange_invariant
        setz    1,
        jrst    proc_storage_exchange_return
proc_storage_exchange_invariant:
        ; Unexpected mutation under lifecycle exclusion: do not resume.
        halt    .
proc_storage_exchange_fail:
        seto    1,
proc_storage_exchange_return:
        pop     17,011
        pop     17,010
        popj    17,
proc_storage_exchange_invalid:
        seto    1,
        popj    17,
