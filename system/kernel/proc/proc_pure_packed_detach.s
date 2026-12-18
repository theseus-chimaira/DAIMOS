; PDP-6 terminal RAW PURE owner release.
; AC1=slot, AC2=process descriptor, AC3=resident executable backing.
; Return AC1=0 only after exact MM owner free and PACKED -> RESIDENT.
; v1920: reconcile uncertain FULL/DROP/PREFIX in the idle service
; BEFORE terminal cleanup. Never discover a speculative scratch owner.
; Validate the sorted MM table, the sole RAW extent and its alignment.
; Escrow the original RAW base across PREVM retries; prove complete
; physical absence after any free reply under PI-off.
; No executable vnode or mounted provider is needed on the EXIT path.

        .text
        .globl pdp6_pure_detach
        .globl mm_extents
        .globl mm_extent_count
        .globl mm_extent_capacity
        .globl mm_free
        .globl mm_pure_range
        .globl mm_pure_table
        .globl proc_storage_publish
        .globl proc_swap_storage_invariant
        .equ PPURE_TYPE_PACKED,4
        .equ PPURE_META_TRANSITION,0200000
        .equ PPURE_META_UAREA,0400000
        .equ PPURE_TERM_WORD,067
        .equ PPURE_TERM_TAG,020000
        .equ PPURE_TERM_MASK,023777

; Release an exact terminal RAW owner under PI exclusion; prove physical absence before publishing RESIDENT.
pdp6_pure_detach:
        add     17,[010,,010]
        movei   0,-7(17)
        hrli    0,010
        blt     0,-1(17)               ; AC10..AC16
        move    010,1                   ; slot
        move    011,2                   ; descriptor
        move    012,3                   ; saved immutable backing
        jumpe   010,ppure_detach_bad_early
        jumpe   011,ppure_detach_bad_early
        jumpe   012,ppure_detach_bad_early
        ; This leaf is now installed only as the PURE terminal MRES
        ; export. Never free RAW MM ownership when mode != PACKED.
        move    1,010
        movei   2,2
        pushj   17,proc_storage_expect
        jumpn   1,ppure_detach_bad_early
        move    4,(011)
        trnn    4,PPURE_META_TRANSITION
        jrst    ppure_detach_bad_early
        trnn    4,PPURE_META_UAREA
        jrst    ppure_detach_bad_early
        hlrz    5,4                     ; stable u-area
        jumpe   5,ppure_detach_bad_early
        move    6,PROC_SWAP_BACKING_OFFSET(5)
        came    6,012
        jrst    ppure_detach_bad_early
        ; A live transaction's escrow is not a terminal retry marker.
        ; Ordinary FINALIZE+PREVM uses the same bit32 for its timer.
        move    6,PPURE_TERM_WORD(5)
        tlne    6,014000               ; DROP/PREFIX kind bits
        jrst    ppure_detach_bad_early
        tlne    6,0400000              ; FINALIZE
        jrst    ppure_detach_marker_ok
        tlne    6,040000               ; nonterminal retry/escrow
        jrst    ppure_detach_bad_early
ppure_detach_marker_ok:
        hrrz    6,1(011)                ; VM base must remain absent
        jumpn   6,ppure_detach_bad_early
        hlrz    013,1(011)              ; original APR words
        jumpe   013,ppure_detach_bad_early
        trne    013,01777               ; full APR alignment
        jrst    ppure_detach_bad_early
        move    014,012
        lsh     014,-PROC_SWAP_TEXT_SHIFT
        andi    014,PROC_SWAP_TEXT_MASK
        jumpe   014,ppure_detach_bad_early
        addi    014,EXEC_USER_ORIGIN
        .ifdef DAIMOS_PURE_ZERO_TAIL
        ; Zero retained words still require a valid exact TEXT span.
        camg    014,013
        jrst    ppure_detach_text_ok
        jrst    ppure_detach_bad_early
ppure_detach_text_ok:
        hlrz    5,(011)
        move    6,066(5)
        tlne    6,020000
        jrst    ppure_detach_empty
        .endif
        andi    014,0777600             ; omitted complete 0200 sectors
        jumpe   014,ppure_detach_bad_early
        camge   014,013
        jrst    ppure_detach_span
        jrst    ppure_detach_bad_early
ppure_detach_span:
        sub     013,014                 ; required writable suffix size
        ; Keep validation, free and result proof in one PI window.
        coni    0004,1
        push    17,1
        cono    0004,000400
        hlrz    5,(011)
        hlrz    016,PPURE_TERM_WORD(5)
        move    0,016
        andi    016,03777
        trnn    0,PPURE_TERM_TAG
        jrst    ppure_detach_discover
        ; An earlier terminal attempt already established the source.
        lsh     016,7
        move    4,016
        sub     4,014
        jumple  4,ppure_detach_bad
        trne    4,01777
        jrst    ppure_detach_bad
        move    4,016
        add     4,013
        camle   4,[01000000]
        jrst    ppure_detach_bad
        movei   0,1                    ; exact retry, not discovery
        pushj   17,ppure_detach_scan
        jumpn   1,ppure_detach_bad
        jumpe   2,ppure_detach_publish ; original range is absent
        jrst    ppure_detach_free
ppure_detach_discover:
        jumpn   016,ppure_detach_bad ; stray identity without tag
        setz    0,
        pushj   17,ppure_detach_scan
        jumpn   1,ppure_detach_bad
        jumpe   2,ppure_detach_bad
        ; Record the sector identity BEFORE the first fallible free.
        hlrz    5,(011)
        move    4,016
        lsh     4,-7
        iori    4,PPURE_TERM_TAG
        movs    4,4
        iorm    4,PPURE_TERM_WORD(5)
ppure_detach_free:
        ; Even a pinned exact owner must have been escrowed. Do not
        ; adopt a replacement on a later PREVM retry after pin refusal.
        caie    2,1
        jrst    ppure_detach_bad
        move    1,016
        movei   2,PPURE_TYPE_PACKED
        move    3,010
        pushj   17,mm_free
        ; A return code is not proof of deletion. The same scanner
        ; checks all geometry and absence of the original full range.
        movei   0,2
        pushj   17,ppure_detach_scan
        jumpn   1,ppure_detach_bad
        jrst    ppure_detach_publish

; AC0 mode: 0 discover, 1 exact retry (may be absent), 2 prove absence.
; AC16 holds the exact source; AC2=0 absent, 1 unpinned, 2 pinned.
; AC12 is reused for previous extent end; AC15 is the index.
; No new frame or static state. Caller holds PI disabled.
ppure_detach_scan:
        push    17,0                   ; scan mode across shared proof
        pushj   17,mm_pure_table
        pop     17,0
        jumpn   1,ppure_detach_scan_bad
        jumpe   0,ppure_detach_table_ok
        push    17,0
        move    1,016
        move    2,013
        pushj   17,mm_pure_range
        pop     17,0
        jumpn   1,ppure_detach_scan_bad
ppure_detach_table_ok:
        setz    015,
        setz    2,                     ; matching owner seen
ppure_detach_scan_loop:
        caml    015,mm_extent_count
        jrst    ppure_detach_scan_done
        move    4,015
        lsh     4,1
        move    5,mm_extents(4)
        move    6,mm_extents+1(4)
        hrrz    7,5                     ; base
        hlrz    4,5                     ; span (shared table proof)
        move    012,7
        add     012,4                   ; exclusive physical end
        hrrz    4,6
        came    4,010
        jrst    ppure_detach_foreign
        hlrz    4,6
        andi    4,7
        caie    4,2                     ; independent MODULE namespace
        cain    4,3                     ; independent KERNEL_DYNAMIC
        jrst    ppure_detach_foreign
        caie    0,2
        jumpe   2,ppure_detach_single
        jrst    ppure_detach_scan_bad ; extra user owner
ppure_detach_single:
        caie    4,PPURE_TYPE_PACKED
        jrst    ppure_detach_scan_bad
        hlrz    4,5
        came    4,013
        jrst    ppure_detach_scan_bad
        move    4,7
        sub     4,014                   ; original full APR base
        jumple  4,ppure_detach_scan_bad
        trne    4,01777
        jrst    ppure_detach_scan_bad
        jumpe   0,ppure_detach_record
        came    7,016                   ; never adopt a replacement
        jrst    ppure_detach_scan_bad
ppure_detach_record:
        move    016,7
        movei   2,1
        tlne    6,03770                 ; record exact owner, refuse pins
        movei   2,2
        jrst    ppure_detach_next
ppure_detach_foreign:
        jumpe   0,ppure_detach_next
        ; Exact retry/absence: reject any foreign intersection with
        ; the escrowed source, even a claim starting inside it.
        move    4,016
        add     4,013
        caml    7,4
        jrst    ppure_detach_next
        camle   012,016
        jrst    ppure_detach_scan_bad
ppure_detach_next:
        aoja    015,ppure_detach_scan_loop
ppure_detach_scan_done:
        setz    1,
        popj    17,
ppure_detach_scan_bad:
        seto    1,
        popj    17,
        .ifdef DAIMOS_PURE_ZERO_TAIL
        .globl proc_pure_no_user_owner
ppure_detach_empty:
        move    6,2(011)
        tlne    6,0700000              ; process state must not be FREE
        jrst    ppure_detach_empty_live
        jrst    ppure_detach_bad_early
ppure_detach_empty_live:
        ; Same exclusion and owner proof as FULL restore/recovery.
        coni    0004,1
        push    17,1
        cono    0004,000400
        move    1,010
        pushj   17,proc_pure_no_user_owner
        jumpn   1,ppure_detach_bad
        hlrz    5,(011)
        movsi   4,020000
        andcam  4,066(5)
        .endif
ppure_detach_publish:
        move    1,010
        movei   2,2                     ; PACKED
        setz    3,                      ; RESIDENT
        pushj   17,proc_storage_publish
        jumpn   1,proc_swap_storage_invariant
        hlrz    5,(011)
        movsi   4,PPURE_TERM_MASK
        andcam  4,PPURE_TERM_WORD(5)
        setz    1,
        jrst    ppure_detach_unlock
ppure_detach_bad:
        seto    1,
ppure_detach_unlock:
        push    17,1                   ; original terminal typed result
        move    1,-1(17)               ; original prior global PI state
        trne    1,000200               ; was global PI enabled?
        cono    0004,000200             ; restore only the global gate
        pop     17,1
        sub     17,[1,,1]              ; discard saved PI snapshot
        jrst    ppure_detach_return
ppure_detach_bad_early:
        seto    1,
ppure_detach_return:
        movei   0,010
        hrli    0,-7(17)
        blt     0,016
        sub     17,[010,,010]
        popj    17,
