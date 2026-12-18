; DTFS v1554: physical RBN0 verification for an already-armed volume.
;
; v1572: live production V2 RW executes this physical check before
; each subsequent write. An A/B omission exposed an actual Type-136
; reverse-write overrun, independently fixed at the driver in v1574.
; This check is retained pending separate physical fault/recovery
; acceptance of a smaller fast path; operator trust alone does not
; authorize removing I/O correctness checks.
;
; AC1=physical DTC unit, AC2=expected nonzero volume ID,
; AC3=independent PINNED 0200-word scratch owned by the caller.
; Return 0 ONLY when a fresh physical RBN0 read validates a complete
; DTVOL/WRITE_INTENT record matching the saved ID.
; On any I/O/validation/identity failure return -1, invalidate BCACHE
; and mark the mounted unit sticky WRITE_UNCERTAIN. Never rewrite RBN0.
;
; The caller holds the serialized DTFS provider lease from verification
; through the corresponding DATA/DIR write, preventing other filesystem
; actors from changing this unit via the provider while it is checked.
; The v1572 operator-trust contract prohibits physical reel exchange
; while the mount is writable. There is no hardware-enforced lock.

        .text
        .globl dtfs_intent_verify
        .globl dtfs_intent_validate
        .globl dtfs_dtc_read_jump
        .globl dtfs_mark_unit_suspect
        .globl bcache_invalidate_all

; Verify the exact physical DIRTY identity with fresh raw I/O; mark the
; unit write-uncertain on read or identity failure.
dtfs_intent_verify:
        push    17,010
        push    17,011
        push    17,013
        move    010,1                   ; physical Type-551 unit
        move    011,2                   ; admitted ID
        move    013,3                   ; independently pinned scratch
        jumpe   011,dtfs_verify_refuse
        jumpe   013,dtfs_verify_refuse

        ; Zero all words before raw I/O to avoid false successes from a
        ; stale former DIRTY header if the raw transfer was incomplete.
        move    2,013
        movei   3,0200
dtfs_verify_clear:
        setzm   (2)
        aoj     2,
        sojg    3,dtfs_verify_clear

        move    1,010
        setz    2,                      ; reserved physical RBN0
        move    3,013
        pushj   17,dtfs_dtc_read_jump  ; never use BCACHE identity
        jumpn   1,dtfs_verify_suspect
        move    1,013
        pushj   17,dtfs_intent_validate
        caie    1,1                     ; exact WRITE_INTENT, NOT CLEAN
        jrst    dtfs_verify_suspect
        move    2,011
        came    2,1(013)
        jrst    dtfs_verify_suspect
        setz    1,                      ; only success path
        jrst    dtfs_verify_done

dtfs_verify_suspect:
        ; A missing or changed DIRTY record after prior successful arming
        ; is not a recoverable identity-only READ_SUSPECT. Do not let an
        ; existing VFS identity-revalidation path clear this condition.
        pushj   17,bcache_invalidate_all
        move    1,010
        movei   2,0400000              ; sticky WRITE_UNCERTAIN
        pushj   17,dtfs_mark_unit_suspect
dtfs_verify_refuse:
        seto    1,
dtfs_verify_done:
        pop     17,013
        pop     17,011
        pop     17,010
        popj    17,
