; Staged common DXR image inspection/loading engine (not yet KCORE linked).
; Both initial EXEC and swapless PURE-prefix restoration are to use these
; leaves. Path lookup, privilege/RT checks, VM MM and scheduler publication
; remain the caller's responsibility.
;
; Shared compact four-word parsed image descriptor:
;   0: entry (LH18), initialized words (RH18)
;   1: DXR flags (LH18), BSS words (RH18)
;   2: PURE text words (LH18), header words (RH18, 2 or 3)
;   3: relocation map words (LH18), compressed payload words (RH18)
; No permanent storage is allocated. Caller owns descriptor lifetime.
;
; exec_image_inspect(vnode, file_words, descriptor):
;   Returns AC1=0 on a strictly valid DXR (plain or compressed),
;   AC1=-1 on invalid bounds, header shape, short read, or corrupt metadata.
;   Does not write descriptor until all validations succeed.
;
; exec_image_apply(vnode, physical_image_destination,
;                        descriptor, prefix)
;   prefix=0: FULL uncompressed image, including initialized DATA.
;   prefix>0: PURE_PREFIX, in logical user words including origin 020.
;             Only [dest,dest+(prefix-020)) may be written.
;   AC1=0 success, -1 invalid/read error, -2 compressed PREFIX unsupported.
;   FULL compressed uses the bounded block LZ/RLE decoder semantics.
;   The prefix is already MM-reserved and immutable source protected.
;   There is no implicit relocation pass in the original EXEC loader.
        .text
        .globl exec_image_inspect
        .globl exec_image_apply
        .globl exec_image_prefix_backing
        .globl exec_image_full_bounded
        .globl vfs_read_words
        .globl vfs_stat
        .globl d6codec_decode_vfs
        .globl proc_swap_unpack_backing
        .globl fs_provider_reg_call

        .equ EI_DXR_MAGIC,0447062
        .equ EI_MAX_IMAGE,0300000
        .equ EI_PURE,0200000
        .equ EI_COMP,0100000
        .equ EI_ORIGIN,020

; Validate the three-word DXR header and file geometry; publish the parsed four-word descriptor only on success.
exec_image_inspect:
        ; Seven contiguous callee-saved ACs plus three DXR scratch words.
        ; A single BLT costs less resident text than seven PUSHes.
        add     17,[012,,012]
        movei   0,-011(17)
        hrli    0,010
        blt     0,-003(17)
        move    010,1                   ; vnode
        move    011,2                   ; file size, in words
        move    012,3                   ; caller descriptor
        jumpe   010,ei_bad
        jumpe   012,ei_bad
        caige   011,3
        jrst    ei_bad
        move    1,010
        setz    2,
        movei   3,-2(17)
        movei   4,3
        pushj   17,vfs_read_words
        caie    1,3
        jrst    ei_bad
        hlrz    1,-2(17)
        caie    1,EI_DXR_MAGIC
        jrst    ei_bad
        hrrz    014,-2(17)             ; executable entry offset
        hlrz    013,-1(17)             ; uncompressed image words
        hrrz    015,-1(17)             ; flags + BSS
        move    016,015
        andi    015,0700000             ; compressed/pure/RT-required
        andi    016,0077777             ; BSS (15 bits)
        jumpe   013,ei_bad
        caile   013,EI_MAX_IMAGE
        jrst    ei_bad
        caml    014,013
        jrst    ei_bad
        move    5,013
        addi    5,043
        idivi   5,044                   ; ceil(image words / 36)
        ; Scratch header[0] now reused: relmap in LH, compressed in RH.
        hrlz    6,5
        movem   6,-2(17)
        hrrz    1,(17)                 ; runtime stack words
        jumpe   1,ei_bad
        caile   1,02000
        jrst    ei_bad
        hlrz    6,(17)                 ; TEXT count
        camle   6,013
        jrst    ei_bad
        move    5,011
        hlrz    7,-2(17)
        sub     5,7
        subi    5,3
        jumple  5,ei_bad
        trne    015,EI_COMP
        jrst    ei_compressed
        came    5,013
        jrst    ei_bad
        jrst    ei_pack
ei_compressed:
        hrrm    5,-2(17)
ei_pack:
        hrlz    1,014
        hrr     1,013
        movem   1,(012)
        hrlz    1,015
        hrr     1,016
        movem   1,1(012)
        hrlz    1,6
        hrri    1,3
        movem   1,2(012)
        move    1,-2(17)
        movem   1,3(012)
        setz    1,
        jrst    ei_inspect_return
ei_bad:
        seto    1,
ei_inspect_return:
        ; Reverse the BLT from stack save words into AC10..AC16.
        movei   0,-011(17)
        hrl     0,0
        hrri    0,010
        blt     0,016
        sub     17,[012,,012]
        popj    17,

; Load a validated full DXR image or exactly its recoverable PURE prefix into the supplied physical extent.
exec_image_apply:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        move    010,1                   ; vnode
        move    011,2                   ; physical image destination
        move    012,3                   ; parsed descriptor
        move    013,4                   ; zero FULL, else PURE prefix
        jumpe   010,ei_apply_bad
        jumpe   011,ei_apply_bad
        jumpe   012,ei_apply_bad
        jumpe   013,ei_apply_full

        ; No RAW destination suffix, executable DATA, or saved user ACs
        ; may be overwritten. Match the exact complete 0200-word prefix.
        caig    013,EI_ORIGIN
        jrst    ei_apply_bad
        trne    013,0177
        jrst    ei_apply_bad
        hlrz    6,2(012)
        jumpe   6,ei_apply_bad
        move    5,6
        addi    5,EI_ORIGIN
        andi    5,0777600
        came    5,013
        jrst    ei_apply_bad
        hlrz    5,1(012)               ; DXR flags
        trnn    5,EI_PURE
        jrst    ei_apply_bad
        trne    5,EI_COMP
        jrst    ei_apply_unsupported
        subi    013,EI_ORIGIN    ; exact plain prefix output words
        move    1,010
        movei   2,3                     ; DXR plain payload file offset
        move    3,011
        move    4,013
        pushj   17,vfs_read_words
        jrst    ei_apply_check

ei_apply_full:
        hlrz    5,1(012)
        trne    5,EI_COMP
        jrst    ei_apply_compressed
        move    1,010
        hrrz    2,2(012)               ; header words
        move    3,011
        hrrz    013,(012)              ; initialized image words
        move    4,013
        pushj   17,vfs_read_words
ei_apply_check:
        came    1,013
        jrst    ei_apply_bad
        setz    1,
        jrst    ei_apply_return
ei_apply_compressed:
        move    1,010
        hrrz    2,2(012)
        hrrz    3,3(012)               ; compressed payload words
        hrrz    4,(012)                ; unpacked initialized words
        hrl     4,4
        hrr     4,011
        pushj   17,d6codec_decode_vfs
        jrst    ei_apply_return
ei_apply_unsupported:
        movni   1,2
        jrst    ei_apply_return
ei_apply_bad:
        seto    1,
ei_apply_return:
        pop     17,013
        pop     17,012
        pop     17,011
        pop     17,010
        popj    17,

; Shared adapter for both swapless prefix and FULL restoration.
; The previous unbounded three-argument FULL entry was removed:
; no caller may restore an image without its physical capacity.
;
; The only permitted FULL backing entry accepts the *allocated* physical
; APR extent length from the MM transaction, NOT a DXR-derived length.
; (AC1 backing, AC2 physical APR base, AC3 stable u-area, AC4 APR words.)
; Reject all oversized image headers before any payload read/decoder.
exec_image_full_bounded:
        move    0,4                   ; save caller's trusted MM capacity
        setz    4,
        jrst    ei_bridge_enter

; PURE restoration callback adapter for proc_pure_restore.
; (saved backing, physical APR base, stable u-area, omitted prefix).
; Decode the canonical mount/provider vnode with existing backing rules.
; Obtain the actual immutable executable size from VFS, call the SAME DXR
; inspector as EXEC, verify the bound text count, then apply PURE_PREFIX.
; The adapter never owns MM or publishes any process state. In particular,
; an unsupported compressed-prefix decode returns -2 without touching RAM.
exec_image_prefix_backing:
        setz    0,                     ; bounded by the MM prefix claim
ei_bridge_enter:
        ; Seven AC saves and 11 scratch words in one 022-octal frame.
        ; AC0 holds the allocated APR capacity only at this entry.
        ; BLT requires AC0 as its pointer, so save capacity in unused
        ; frame scratch BEFORE setting up the BLT (not after it).
        add     17,[022,,022]
        movem   0,-012(17)
        movei   0,-021(17)
        hrli    0,010
        blt     0,-013(17)
        move    010,1                  ; immutable backing record
        move    011,2                  ; physical APR base
        move    012,3                  ; stable u-area
        move    013,4                  ; dropped sector prefix
        move    016,-012(17)           ; FULL APR capacity, 0 for prefix
        jumpe   010,ei_bridge_bad
        jumpe   011,ei_bridge_bad
        jumpe   012,ei_bridge_bad
        ; A zero prefix selects the FULL image for the raw-swap caller.
        ; Nonzero means a bounded in-place PURE prefix. Both paths
        ; enforce original immutable backing identity and DXR header.
        move    1,010
        move    2,012
        pushj   17,proc_swap_unpack_backing
        move    014,1                  ; canonical vnode
        move    015,2                  ; expected PURE text words
        jumpe   014,ei_bridge_bad
        jumpe   015,ei_bridge_bad
        movem   5,-012(17)             ; capacity now lives in AC16
        pushj   17,ei_bridge_media
        jumpn   1,ei_bridge_bad

        move    1,014
        movei   2,-010(17)             ; 7-word vfs_stat scratch
        pushj   17,vfs_stat
        jumpn   1,ei_bridge_bad
        move    2,-010(17)             ; vnode type
        caie    2,2                     ; VFS_TYPE_REG
        jrst    ei_bridge_bad
        move    1,014
        move    2,-005(17)             ; vfs_stat size_words, index 5
        movei   3,-003(17)             ; compact 4-word DXR meta
        pushj   17,exec_image_inspect
        jumpn   1,ei_bridge_bad
        hlrz    5,-1(17)              ; DXR text_words
        came    5,015
        jrst    ei_bridge_bad
        hlrz    5,-002(17)             ; flags
        trnn    5,EI_PURE
        jrst    ei_bridge_bad
        pushj   17,ei_bridge_identity
        jumpn   1,ei_bridge_bad
        jumpn   013,ei_bridge_apply
        ; FULL: trust only the allocation length passed by MM. An
        ; initialized image shorter than this is valid (saved suffix
        ; supplies later writable words), but one word beyond is not.
        jumpe   016,ei_bridge_bad
        tlne    016,0777777
        jrst    ei_bridge_bad
        trne    016,01777              ; exact allocated APR extent
        jrst    ei_bridge_bad
        trne    011,01777              ; aligned source APR base
        jrst    ei_bridge_bad
        move    5,011
        add     5,016
        camg    5,[01000000]           ; outside physical 18-bit core?
        jrst    ei_bridge_capacity
        jrst    ei_bridge_bad
ei_bridge_capacity:
        hrrz    5,-3(17)              ; initialized words from DXR
        addi    5,EI_ORIGIN
        camg    5,016                 ; needed > allocated => reject
        jrst    ei_bridge_apply
        jrst    ei_bridge_bad
ei_bridge_apply:
        move    1,014
        move    2,011
        addi    2,EI_ORIGIN
        movei   3,-003(17)
        move    4,013
        pushj   17,exec_image_apply
        jumpn   1,ei_bridge_return
        ; A successful provider read is not sufficient if its mount
        ; binding changed while the provider was blocked. Caller still
        ; owns the pinned destination; failure rolls back safely.
        pushj   17,ei_bridge_media
        jumpn   1,ei_bridge_return
        pushj   17,ei_bridge_identity
        jrst    ei_bridge_return

; Use the existing serialized provider lease and physical ID metadata.
; Other providers retain their current media contract. The complete
; mount root is checked separately before payload and after this I/O.
ei_bridge_media:
        move    1,014
        ldb     7,[POINT 6,1,5]
        caie    7,4                     ; MEMFS needs no physical proof
        jrst    ei_bridge_dtfs
        setz    1,
        popj    17,
ei_bridge_dtfs:
        movei   6,030                   ; private PURE_MEDIA (DTFS/D6FS/TSFS)
        jrst    fs_provider_reg_call

; Called inside the existing bridge frame (one extra return word).
; Keep the original vnode, text and complete mount-root word stable.
ei_bridge_identity:
        move    1,010
        move    2,012
        pushj   17,proc_swap_unpack_backing
        came    1,014
        jrst    ei_bridge_identity_bad
        came    2,015
        jrst    ei_bridge_identity_bad
        came    5,-013(17)
        jrst    ei_bridge_identity_bad
        setz    1,
        popj    17,
ei_bridge_identity_bad:
        seto    1,
        popj    17,
ei_bridge_bad:
        seto    1,
ei_bridge_return:
        movei   0,-021(17)
        hrl     0,0
        hrri    0,010
        blt     0,016
        sub     17,[022,,022]
        popj    17,
