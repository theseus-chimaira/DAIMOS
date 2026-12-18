; v1553: authenticated DTFS per-mount first-write intent state transition.
;
; v1572: production V2 RW is explicitly an OPERATOR-TRUST volume
; contract. No reel replacement may occur until checked unmount.
; This central DATA/DIR gate uses the exact retained VFS MM aux[slot]
; as scratch; all callers hold fs_provider_reg_call's provider lease.
;
; AC1 = zero-based published VFS DTFS mount slot (NOT raw DTC unit).
; AC2 = pointer to the provider's retained one-word MM scratch base.
; Caller holds the exclusive provider lease across the entire call.
; Returns AC1=0 only when the physical DTVOL DIRTY marker has been
; verified (fresh CLEAN->DIRTY arm, or already-DIRTY raw readback)
; and the temporary MM ownership has been released successfully.
; Returns AC1=-1 otherwise. No state changes on a failed arm; the v1552
; helper preserves any MM extent whose cleanup was refused in *AC2.
;
; The physically verified marker survives process crash, discard and boot.
; The ARMED bit is only an in-RAM transaction state: every subsequent
; write revalidates the physical RBN0 and original identity (v1554).
; v1572 A/B exposed an unrelated Type-136 reverse WRITE overrun,
; repaired in tape_io.s v1574. Repeated physical v1554 verification
; remains ENABLED in this release; eliminating it requires a separate
; source-matched failure/recovery acceptance, not operator trust alone.

        .text
        .globl dtfs_intent_first_write
        .globl dtfs_intent_owned_arm
        .globl dtfs_intent_owned_verify
        .globl vfs_mount_limit
        .globl vfs_mount_root_base
        .globl dtfs_media_base
        .globl tsfs_file_shape_base

        .equ DTFS_DURABLE_FLAG,0100000
        .equ DTFS_ARMED_FLAG,0040000
        .equ DTFS_IO_SUSPECT_FLAGS,0600000

; Authenticate the mounted owner, arm or reverify its physical DIRTY
; marker, and require scratch lease cleanup before data writes.
dtfs_intent_first_write:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        push    17,014
        push    17,015
        move    010,1                   ; exact zero-based mount slot
        move    011,2                   ; retained scratch MM basep
        jumpl   010,dtfs_first_refuse
        caml    010,vfs_mount_limit
        jrst    dtfs_first_refuse
        jumpe   011,dtfs_first_refuse

        ; Authenticate the still-published vnode provider and mount ID.
        ; A slot with only a leftover media word is NOT a valid mount.
        skipn   1,vfs_mount_root_base
        jrst    dtfs_first_refuse
        add     1,010
        skipn   3,(1)
        jrst    dtfs_first_refuse
        ldb     4,[POINT 6,3,5]
        caie    4,5                     ; DTFS provider, not TSFS/D6FS
        jrst    dtfs_first_refuse
        ldb     4,[POINT 6,3,11]
        movei   5,1(010)
        came    4,5                     ; exact mounted VFS slot
        jrst    dtfs_first_refuse

        skipn   012,dtfs_media_base
        jrst    dtfs_first_refuse
        add     012,010
        move    013,(012)
        trne    013,030                 ; native only, no TENEX/ITS
        jrst    dtfs_first_refuse
        trnn    013,DTFS_DURABLE_FLAG
        jrst    dtfs_first_refuse
        trne    013,DTFS_IO_SUSPECT_FLAGS
        jrst    dtfs_first_refuse
        move    014,013
        andi    014,7                   ; actual physical DTC unit

        ; The saved 36-bit ID is the physically admitted mount identity.
        ; Zero is invalid.
        skipn   1,tsfs_file_shape_base
        jrst    dtfs_first_refuse
        add     1,010
        move    015,(1)
        jumpe   015,dtfs_first_refuse

        ; Never overwrite a caller-retained leaked MM extent. A failed
        ; unpin/free from v1552 must remain visible to the provider.
        skipn   (011)
        jrst    dtfs_first_check_armed
        jrst    dtfs_first_refuse
dtfs_first_check_armed:
        trne    013,DTFS_ARMED_FLAG
        jrst    dtfs_first_verify_armed

        ; First write: actual v1552 MM alloc/pin + v1551 physical mark.
        ; Only confirmed on-media DIRTY plus complete scratch release
        ; may set the per-mount ARMED bit. A failed attempt never does.
        move    1,014
        move    2,015
        move    3,011
        pushj   17,dtfs_intent_owned_arm
        jumpn   1,dtfs_first_refuse

        ; The serialized provider lease excludes a second DTFS caller.
        ; Still require exactly the same authenticated media word.
        pushj   17,dtfs_first_post_io_check
        jumpn   1,dtfs_first_refuse
        movei   1,DTFS_ARMED_FLAG
        iorm    1,(012)
        jrst    dtfs_first_allowed

dtfs_first_verify_armed:
        ; Never authorize a second write from a volatile ARMED bit alone.
        ; This raw Type-551 read must verify a DTVOL/DIRTY RBN0 with
        ; the exact original volume ID, even after reinsertion.
        move    1,014
        move    2,015
        move    3,011
        pushj   17,dtfs_intent_owned_verify
        jumpn   1,dtfs_first_refuse
        pushj   17,dtfs_first_post_io_check
        jumpn   1,dtfs_first_refuse
        jrst    dtfs_first_allowed

dtfs_first_post_io_check:
        ; Physical transfers sleep. Check the persistent saved ID,
        ; the original media word, and the retained MM cleanup handle
        ; AFTER the final readback but BEFORE authorizing a DATA WRITE.
        skipn   (011)
        jrst    dtfs_first_post_owner_ok
        seto    1,
        popj    17,
dtfs_first_post_owner_ok:
        move    1,(012)
        came    1,013
        jrst    dtfs_first_post_refuse
        move    1,tsfs_file_shape_base
        jumpe   1,dtfs_first_post_refuse
        add     1,010
        move    2,(1)
        came    2,015
        jrst    dtfs_first_post_refuse
        setz    1,
        popj    17,
dtfs_first_post_refuse:
        seto    1,
        popj    17,
dtfs_first_allowed:
        setz    1,
        jrst    dtfs_first_done
dtfs_first_refuse:
        seto    1,
dtfs_first_done:
        pop     17,015
        pop     17,014
        pop     17,013
        pop     17,012
        pop     17,011
        pop     17,010
        popj    17,
