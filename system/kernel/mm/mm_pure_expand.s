; Source-linked by the opt-in experimental v1611 PURE MRES only.
; Claim a free PURE prefix beside an inactive raw suffix, without copying it.
; The claim stays typed PACKED_PROCESS for the whole potentially fallible
; VFS read, and therefore cannot be scheduled. A failed read reverses the
; exact MM claim; successful reads atomically retype to PROCESS and
; release the transaction pin. No fallible unpin follows publication.
;
; C ABI: AC1 = suffix base (claim), or original base (release/commit).
;        AC2 = process owner, AC3 = PURE prefix, AC4 = full APR words.
;        AC1 = 0, MM_ERR_INVAL (-4), MM_ERR_BUSY (-5), or
;              MM_ERR_FRAGMENTED (-2) if claim gap is not available.
; Caller holds PROCESS TRANSITION, one pinned extent, and PI-disabled MM
; serialization during each operation (not during the VFS read).
;
; All failure checks happen before descriptor writes. The MM extent array
; stays sorted because both source and destination keep the same high end.
        .text
        .globl mm_pure_claim_prefix
        .globl mm_pure_release_prefix
        .globl mm_pure_commit_prefix
        .globl mm_extents
        .globl mm_extent_count
        .globl mm_arenas
        .globl mm_arena_count
        .globl mm_pure_range
        .globl mm_pure_table

; Expand the sole-pinned RAW suffix descriptor over its free original prefix, retaining PACKED type.
mm_pure_claim_prefix:
        setz    0,                     ; mode 0: suffix -> full PACKED
        jrst    mpure_enter
; Roll a claimed full PACKED descriptor back to the original suffix; keep its pin and data.
mm_pure_release_prefix:
        movei   0,1                    ; mode 1: full -> suffix PACKED
        jrst    mpure_enter
; Retype the fully restored PACKED extent to PROCESS and consume its sole pin atomically.
mm_pure_commit_prefix:
        movei   0,2                    ; mode 2: full PACKED -> PROCESS
mpure_enter:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        push    17,014
        move    014,0                  ; selected operation
        move    5,1                    ; caller's physical extent base
        move    6,2                    ; owner slot
        move    7,3                    ; omitted complete PURE sectors
        move    010,4                  ; full APR process size
        jumpe   5,mpure_bad
        jumpe   6,mpure_bad
        caile   6,0377
        jrst    mpure_bad
        jumpe   7,mpure_bad
        trne    7,0177
        jrst    mpure_bad
        jumpe   010,mpure_bad
        tlne    010,0777777
        jrst    mpure_bad
        trne    010,01777
        jrst    mpure_bad
        caml    7,010
        jrst    mpure_bad
        move    012,010
        sub     012,7                  ; exact retained suffix words
        move    011,5                  ; original APR base
        jumpn   014,mpure_original
        camge   5,7
        jrst    mpure_bad
        sub     011,7
        jrst    mpure_bounds
mpure_original:
        add     5,7                     ; expected suffix physical base
mpure_bounds:
        trne    011,01777               ; original APR alignment
        jrst    mpure_bad
        move    2,011
        add     2,010
        camle   2,[01000000]           ; 18-bit physical address limit
        jrst    mpure_bad

        ; Validate the live table before scanning it. Preserve the
        ; argument registers across the shared range proof.
        push    17,5
        push    17,6
        push    17,7
        pushj   17,mm_pure_table
        pop     17,7
        pop     17,6
        pop     17,5
        jumpn   1,mpure_bad
        ; Scan the existing sorted extent table for the exact base.
        setz    1,
mpure_find:
        caml    1,mm_extent_count
        jrst    mpure_bad
        move    013,1
        lsh     013,1
        hrrz    3,mm_extents(013)
        jumpn   014,mpure_find_original
        camn    3,5                     ; claim: suffix physical base
        jrst    mpure_found
        aoja    1,mpure_find
mpure_find_original:
        camn    3,011                   ; release/commit: full base
        jrst    mpure_found
        aoja    1,mpure_find

mpure_found:
        hlrz    3,mm_extents(013)
        jumpn   014,mpure_check_full
        came    3,012                   ; claim: exact raw suffix size
        jrst    mpure_bad
        jrst    mpure_check_meta
mpure_check_full:
        came    3,010                   ; full raw reserved span
        jrst    mpure_bad
mpure_check_meta:
        move    4,mm_extents+1(013)
        hlrz    3,4
        andi    3,7
        caie    3,4                     ; MM_TYPE_PACKED_PROCESS
        jrst    mpure_bad
        hrrz    3,4
        came    3,6
        jrst    mpure_bad
        move    3,4
        and     3,[03770000000]        ; exactly one MM pin
        came    3,[010000000]
        jrst    mpure_busy

        jumpn   014,mpure_release_or_commit
        ; Claim only if the preceding descriptor ends at/before the
        ; original aligned base. A live neighbor must never be overwritten.
        jumpe   013,mpure_check_arena
        move    0,013
        subi    0,2
        hrrz    1,mm_extents(0)
        hlrz    2,mm_extents(0)
        add     1,2
        camle   1,011
        jrst    mpure_fragmented

mpure_check_arena:
        ; A valid live RAW suffix can have an unavailable original
        ; prefix. Distinguish that from malformed arena geometry.
        move    1,011
        move    2,010
        pushj   17,mm_pure_range
        came    1,[-2]
        jrst    mpure_arena_reply
        jrst    mpure_fragmented
mpure_arena_reply:
        jumpn   1,mpure_bad

mpure_claim:
        hrlz    2,010                  ; full size,,original base
        hrr     2,011
        movem   2,mm_extents(013)
        jrst    mpure_success

mpure_release_or_commit:
        caie    014,2
        jrst    mpure_release
        ; Owner, geometry, and exactly one pin were checked above.
        ; Retype and release that pin in one infallible metadata store.
        andcm   4,[07000000]           ; remove type without losing owner/pin
        ior     4,[01000000]           ; MM_TYPE_PROCESS
        sub     4,[010000000]          ; consume exactly one verified pin
        movem   4,mm_extents+1(013)
        jrst    mpure_success
mpure_release:
        hrlz    2,012                  ; retained suffix words
        hrr     2,5                     ; suffix = full base + prefix
        movem   2,mm_extents(013)
mpure_success:
        setz    1,
        jrst    mpure_return
mpure_fragmented:
        movni   1,2
        jrst    mpure_return
mpure_busy:
        movni   1,5
        jrst    mpure_return
mpure_bad:
        movni   1,4
mpure_return:
        pop     17,014
        pop     17,013
        pop     17,012
        pop     17,011
        pop     17,010
        popj    17,
