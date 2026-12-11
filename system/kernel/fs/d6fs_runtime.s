; d6fs_runtime.s -- compact resident D6FS packed-format primitives.
;
; These routines replace C shift/divide machinery on the PDP-6/PDP-10 hot
; paths.  They implement the on-disk D6FS V2 bit layout directly; policy and
; crash-ordering remain in C.
        .text
        .globl  kret_zero
        .globl  kret_one
        .globl  kret_neg1

; FCB decode/validation is implemented in d6fs.c.

        .globl  d6fs_dirent_decode_valid
; int d6fs_dirent_decode_valid(ent, fcb_count, info)
d6fs_dirent_decode_valid:
        jumpe   1,kret_zero
        jumpe   2,kret_zero
        jumpe   3,kret_zero
        move    4,5(1)
        trne    4,0777777                ; low half must be zero
        jrst    kret_zero
        move    5,3
        hrl     5,1
        blt     5,3(3)                   ; copy four packed name words
        move    5,4(1)
        ldb     6,[POINT 24,5,23]         ; hash24
        movem   6,4(3)
        ldb     6,[POINT 3,5,26]          ; type bits 9..11
        movem   6,5(3)
        move    7,5
        andi    7,0777
        movem   7,6(3)
        hlrz    4,4
        movem   4,7(3)                  ; child_fcb
        jumpn   4,d6fs_dirent_used
        move    6,(1)
        ior     6,1(1)
        ior     6,2(1)
        ior     6,3(1)
        ior     6,5                      ; raw word 4 must also be zero
        jumpe   6,d6fs_dirent_valid
        jrst    kret_zero

d6fs_dirent_used:
        caml    4,2                      ; child_fcb >= fcb_count
        jrst    kret_zero
        jumpe   6,kret_zero    ; FREE type forbidden
        caile   6,4
        jrst    kret_zero
        move    4,(1)
        ior     4,1(1)
        ior     4,2(1)
        ior     4,3(1)
        jumpe   4,kret_zero

d6fs_dirent_valid:
        jrst    kret_one

        .globl  d6fs_extent_decode
; int d6fs_extent_decode(run, high, startp, blocksp)
d6fs_extent_decode:
        jumpe   3,kret_neg1
        jumpe   4,kret_neg1
        tdne    2,[-040]                 ; high must fit five bits
        jrst    kret_neg1
        ldb     5,[POINT 24,1,23]
        movem   5,(3)
        lsh     2,014
        andi    1,07777
        ior     2,1
        addi    2,1
        movem   2,(4)
        jrst    kret_zero

        .globl  d6fs_extent_high_get
; unsigned int d6fs_extent_high_get(word, extent)
d6fs_extent_high_get:
        caile   2,6
        jrst    kret_zero
        move    3,2
        lsh     3,2
        add     3,2                      ; shift = extent * 5
        movn    3,3
        lsh     1,0(3)
        andi    1,037
        popj    17,

; kword_t d6fs_file_block(fcb, file_block)
;
; Return the logical block directly; D6FS_CACHE_INVALID (-1) means that the
; requested file block is outside all extents.  Logical D6FS block numbers are
; only 24 bits, so the sentinel cannot collide with valid media.
        .globl  d6fs_file_block
d6fs_file_block:
        jumpe   1,kret_neg1
        ldb     3,[POINT 4,(1),31]       ; extent_count
        jumpe   3,kret_neg1
        move    4,5(1)                   ; packed length-high fields
        movei   5,6(1)                   ; current extent run

d6fs_file_block_loop:
        move    6,(5)
        move    7,6
        andi    7,07777                  ; low 12 length bits
        move    0,4
        andi    0,037                    ; current high five bits
        lsh     0,014
        ior     7,0
        addi    7,1                      ; blocks in this extent
        caml    2,7
        jrst    d6fs_file_block_next
        ldb     1,[POINT 24,6,23]         ; 24-bit start
        add     1,2
        popj    17,

d6fs_file_block_next:
        sub     2,7
        lsh     4,-5                     ; next length-high field
        addi    5,1
        sojg    3,d6fs_file_block_loop
        jrst    kret_neg1                ; file block lies past final extent

        .globl  d6fs_name_hash24
; kword_t d6fs_name_hash24(words, chars)
;
; Hash packed SIXBIT directly with ILDB; this avoids C division/modulo and
; per-character word shifting.  SIXBIT bytes are converted to ASCII by +040.
d6fs_name_hash24:
        jumpe   1,kret_zero
        jumpe   2,kret_zero
        caile   2,030                    ; maximum 24 characters
        jrst    kret_zero
        move    3,[POINT 6,0]
        hrr     3,1
        setz    4,                       ; h

d6fs_hash_loop:
        ildb    5,3
        addi    5,040
        move    6,4
        lsh     6,5
        move    7,4
        lsh     7,-023                   ; h >> 19 decimal
        xor     6,7
        xor     6,5
        and     6,[077777777]
        move    4,6
        sojg    2,d6fs_hash_loop
        move    1,4
        popj    17,


        .globl  fs_block_workspace
        .globl  bcache_fetch
        .globl  bcache_store
        .globl  bcache_reclaim
        .globl  bcache_workspace_invalidate
        .globl  d6fs_reader_get_block
; const kword_t *d6fs_reader_get_block(reader, logical)
;
; A successful load always exposes reader->cache, so return that address
; directly instead of forcing every caller to allocate a pointer temporary.
d6fs_reader_get_block:
        jumpe   1,kret_zero
        caml    2,3(1)                   ; logical >= total_blocks
        jrst    kret_zero
        ; fs_block_workspace is shared by all filesystem providers.  The
        ; reader-local tag therefore cannot prove that the workspace still
        ; contains this D6FS block: DTFS/TSFS/MEMFS or boot code may have
        ; reused it since the last D6FS access.  Always validate/copy through
        ; the shared BCACHE tag instead of trusting the stale local tag.
        push    17,010
        push    17,011
        push    17,012
        move    010,1
        move    011,2
        move    012,1(010)               ; low six bits are VFS mount id
        andi    012,077
        iori    012,01000                ; BCACHE_SOURCE_D6FS
        lsh     012,030                  ; SOURCE12,,BLOCK24
        ior     012,011
        move    1,012
        movei   2,fs_block_workspace
        pushj   17,bcache_fetch
        jumpn   1,d6fs_get_block_cache_hit
        movei   1,013(010)               ; embedded struct fs_backing
        move    2,011
        movei   3,fs_block_workspace     ; shared transfer block
        pushj   17,fs_backing_read
        jumpn   1,d6fs_get_block_io_error_v1538
        move    1,012
        movei   2,fs_block_workspace
        pushj   17,bcache_store          ; miss becomes a clean cache entry
        movei   1,fs_block_workspace
        jrst    d6fs_get_block_read_done
d6fs_get_block_cache_hit:
        movei   1,fs_block_workspace
        jrst    d6fs_get_block_read_done
d6fs_get_block_io_error_v1538:
        ; AC10 is the reader that actually issued the failed block read.
        ; Its low six state bits hold the public VFS mount ID. A secondary
        ; D6FS must remain recoverable even when a D6FS root is mounted.
        move    1,010
        movei   2,1                     ; READ_SUSPECT
        pushj   17,d6fs_note_failure_v1929
        movei   1,6                     ; D6FS provider
        move    2,1(010)
        andi    2,077
        pushj   17,kcore_root_fs_io_failure_v1538
        ; Only non-root / unpublished-root errors can return here.
d6fs_get_block_read_fail:
        setz    1,
d6fs_get_block_read_done:
        jrst    d6fs_restore3

        .globl  d6fs_reader_fcb
; int d6fs_reader_fcb(reader, index, fcb, info)
;
; FCBs are fixed 16-word records and 128-word blocks therefore contain exactly
; eight aligned FCBs.  Use shifts/masks and BLT instead of compiler division
; and a sixteen-iteration copy loop.
d6fs_reader_fcb:
        jumpe   1,kret_neg1
        jumpe   4,kret_neg1
        caml    2,6(1)                   ; index >= fcb_count
        jrst    kret_neg1
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        move    010,1                    ; reader
        move    011,3                    ; destination FCB
        move    012,4                    ; decoded info
        move    013,2                    ; index
        move    5,2
        lsh     5,-3                     ; index / 8
        add     5,5(010)                 ; fcb_start + block index
        move    2,5
        move    1,010
        pushj   17,d6fs_reader_get_block
        jumpe   1,d6fs_reader_fcb_fail
        move    6,013
        andi    6,7
        lsh     6,4                      ; (index % 8) * 16
        add     1,6                      ; source FCB in cache
        jumpe   011,d6fs_reader_fcb_decode_cache
        move    5,011                    ; BLT source,,destination
        hrl     5,1
        blt     5,017(011)
        move    1,011
d6fs_reader_fcb_decode_cache:
        move    2,3(010)                 ; total_blocks
        move    3,6(010)                 ; fcb_count
        move    4,012
        pushj   17,d6fs_fcb_decode_valid
        jumpe   1,d6fs_reader_fcb_fail
        setz    1,
        jrst    d6fs_reader_fcb_done
d6fs_reader_fcb_fail:
        seto    1,
d6fs_reader_fcb_done:
        jrst    d6fs_restore4

        .globl  d6fs_reader_put_fcb
; int d6fs_reader_put_fcb(reader, index, fcb)
d6fs_reader_put_fcb:
        jumpe   1,kret_neg1
        jumpe   3,kret_neg1
        caml    2,6(1)
        jrst    kret_neg1
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        move    010,1                    ; reader
        move    011,3                    ; source FCB
        move    012,2                    ; index
        move    013,2
        lsh     013,-3
        add     013,5(010)               ; logical FCB block
        move    1,010
        move    2,013
        pushj   17,d6fs_reader_get_block
        jumpe   1,d6fs_reader_put_fcb_fail
        move    6,012
        andi    6,7
        lsh     6,4
        add     1,6                      ; destination in shared cache
        move    5,1
        hrl     5,011                    ; source,,destination
        blt     5,017(1)
        move    1,010
        move    2,013
        pushj   17,d6fs_reader_commit_cache
        jrst    d6fs_reader_put_fcb_done
d6fs_reader_put_fcb_fail:
        seto    1,
d6fs_reader_put_fcb_done:
        jrst    d6fs_restore4

; Return quotient map-block in AC1, word index in AC2, bit index in AC3.
; Input index is in AC1.  D6FS map blocks contain 128*36 = 011000 bits.
d6fs_bitmap_pos:
        move    4,1
        idivi   4,011000
        move    1,4
        move    4,5
        idivi   4,044
        move    2,4
        move    3,5
        popj    17,

; Return the MSB-first 36-bit bit mask for bit index AC1 (0..35).
d6fs_bitmap_mask:
        movei   4,043
        sub     4,1
        movei   1,1
        lsh     1,0(4)
        popj    17,

        .globl  d6fs_freemap_state
; int d6fs_freemap_state(reader, logical)
; Return 0 free, 1 allocated, -1 on I/O/range error.
d6fs_freemap_state:
        jumpe   1,kret_neg1
        caml    2,3(1)
        jrst    kret_neg1
        push    17,010
        push    17,011
        push    17,012
        move    010,1                     ; reader
        move    1,2
        pushj   17,d6fs_bitmap_pos
        caml    1,010(010)                ; map block >= freemap_blocks
        jrst    d6fs_freemap_state_fail
        move    011,2                     ; word index
        move    012,3                     ; bit index
        add     1,7(010)                  ; freemap_start + mbi
        move    2,1
        move    1,010
        pushj   17,d6fs_reader_get_block
        jumpe   1,d6fs_freemap_state_fail
        add     1,011
        move    2,(1)
        move    1,012
        pushj   17,d6fs_bitmap_mask
        move    3,1                      ; preserve mask while normalizing result
        setz    1,
        tdne    2,3                      ; clear bit skips the one result
        movei   1,1
        jrst    d6fs_freemap_state_done
d6fs_freemap_state_fail:
        seto    1,
d6fs_freemap_state_done:
        jrst    d6fs_restore3

        .globl  d6fs_free_run
; int d6fs_free_run(reader, start, blocks)
; Clear one contiguous allocation run.  Keep this with the bitmap primitives so
; callers do not pay a compiler-generated loop around d6fs_freemap_set().
d6fs_free_run:
        jumpe   1,kret_neg1
        jumpe   3,kret_neg1
        caml    2,3(1)                   ; start >= total_blocks
        jrst    kret_neg1
        move    4,3(1)
        sub     4,2                      ; blocks available from start
        camle   3,4
        jrst    kret_neg1
        push    17,010
        push    17,011
        push    17,012
        move    010,1                    ; reader
        move    011,2                    ; current logical block
        move    012,3                    ; blocks remaining
d6fs_free_run_loop:
        move    1,010
        move    2,011
        setz    3,                       ; mark free
        pushj   17,d6fs_freemap_set
        jumpn   1,d6fs_free_run_fail
        aoj     011,
        sojg    012,d6fs_free_run_loop
        setz    1,
        jrst    d6fs_free_run_done
d6fs_free_run_fail:
        seto    1,
d6fs_free_run_done:
        jrst    d6fs_restore3

        .globl  d6fs_provider_alloc_run
; int d6fs_provider_alloc_run(max_blocks, startp, blocksp)
;
; Select the first adequate run in cursor order, otherwise the largest
; contiguous run. Never join across the physical end of the volume.
; STARTP/BLOCKSP hold the best completed run; AC15/16 hold the current
; length/start. A run crossing the initial cursor is finished after the
; first scan, so a split at that cursor cannot hide an adequate run.
; Selection is read-only and uses two additional saved ACs, no static RAM.
d6fs_provider_alloc_run:
        jumple  1,kret_neg1
        jumpe   2,kret_neg1
        jumpe   3,kret_neg1
        add     17,kconst_7_7
        movei   0,-6(17)
        hrli    0,010
        blt     0,(17)
        move    011,1                    ; requested length
        move    012,2                    ; best startp
        move    013,3                    ; best blocksp
        move    4,d6fs_active_reader
        jumpe   4,d6fs_provider_alloc_run_fail
        move    014,(4)                  ; physical cursor
        move    010,3(4)                 ; blocks left in first scan
        caml    014,010
        jrst    d6fs_provider_alloc_run_fail
        setz    015,                     ; current run length
        setzm   (013)                    ; no best run yet

d6fs_provider_alloc_run_loop:
        jumpg   010,d6fs_provider_alloc_run_scan
        jumpe   015,d6fs_provider_alloc_run_end
        ; Only finish an active run after crossing the starting cursor.
d6fs_provider_alloc_run_scan:
        move    2,014
        move    1,d6fs_active_reader
        pushj   17,d6fs_freemap_state
        jumpl   1,d6fs_provider_alloc_run_fail
        jumpn   1,d6fs_provider_alloc_run_used
        skipn   015
        move    016,014                  ; start of new run
        aoj     015,
        caml    015,011
        jrst    d6fs_provider_alloc_run_full
        jrst    d6fs_provider_alloc_run_advance

d6fs_provider_alloc_run_used:
        jumpe   015,d6fs_provider_alloc_run_advance
        pushj   17,d6fs_provider_alloc_run_remember

d6fs_provider_alloc_run_advance:
        soj     010,
        aoj     014,
        move    4,d6fs_active_reader
        camge   014,3(4)
        jrst    d6fs_provider_alloc_run_loop
        ; Physical wrap ends the run even if block zero is free.
        pushj   17,d6fs_provider_alloc_run_remember
        setz    014,
        jrst    d6fs_provider_alloc_run_loop

d6fs_provider_alloc_run_remember:
        camg    015,(013)                ; retain earlier run on ties
        jrst    d6fs_provider_alloc_run_clear
        movem   016,(012)
        movem   015,(013)
d6fs_provider_alloc_run_clear:
        setz    015,
        popj    17,

d6fs_provider_alloc_run_full:
        movem   016,(012)
        movem   015,(013)
d6fs_provider_alloc_run_end:
        skipn   (013)
        jrst    d6fs_provider_alloc_run_fail
        setz    1,
        jrst    d6fs_restore7
d6fs_provider_alloc_run_fail:
        seto    1,
        jrst    d6fs_restore7

; Internal: return 1 if map block has a free valid bit, 0 if full, -1 error.
; Scan whole 36-bit words instead of testing as many as 4608 individual bits.
d6fs_map_block_has_free_i:
        jumpe   1,kret_neg1
        caml    2,010(1)
        jrst    kret_neg1
        move    010,1
        move    011,2
        move    3,2
        imuli   3,011000                  ; first logical block represented
        move    012,3(1)
        sub     012,3                     ; valid bits remaining
        camle   012,[011000]
        movei   012,011000
        add     2,7(1)
        pushj   17,d6fs_reader_get_block
        jumpe   1,kret_neg1
        move    2,012
        idivi   2,044                     ; AC2 full words, AC3 remainder
        move    4,1                       ; current bitmap word
        move    5,2
        jumpe   5,d6fs_map_scan_partial

d6fs_map_scan_words:
        move    6,(4)
        came    6,[-1]
        jrst    kret_one
        addi    4,1
        sojg    5,d6fs_map_scan_words

d6fs_map_scan_partial:
        jumpe   3,kret_zero
        movei   5,044
        sub     5,3                       ; 36 - remainder
        seto    6,
        lsh     6,0(5)                    ; mask valid MSB-first bits
        move    7,(4)
        and     7,6
        camn    7,6
        jrst    kret_zero
        jrst    kret_one

; Internal summary bit setter: reader AC1, map index AC2, boolean AC3.
d6fs_summary_set_i:
        ; Internal tail helper for d6fs_freemap_set.  The caller has already
        ; saved AC10-AC14 and does not use their working values afterwards.
        move    010,1
        move    014,3
        move    1,2
        pushj   17,d6fs_bitmap_pos
        jumpn   1,kret_neg1          ; V2 summary always fits one block
        move    011,1(010)                 ; packed runtime state
        lsh     011,-014                   ; summary_start in upper 24 bits
        move    012,2                      ; word index
        move    013,3                      ; bit index
        move    1,011
        move    2,1
        move    1,010
        pushj   17,d6fs_reader_get_block
        jumpe   1,kret_neg1
        add     1,012
        move    012,1                     ; address of bitmap word
        move    1,013
        pushj   17,d6fs_bitmap_mask
        jumpe   014,d6fs_summary_clear
        iorm    1,(012)
        jrst    d6fs_summary_commit
d6fs_summary_clear:
        andcam  1,(012)
d6fs_summary_commit:
        move    2,011
        move    1,010
        jrst    d6fs_reader_commit_cache

        .globl  d6fs_freemap_set
; int d6fs_freemap_set(reader, logical, allocated)
d6fs_freemap_set:
        jumpe   1,kret_neg1
        caml    2,3(1)
        jrst    kret_neg1
        add     17,kconst_5_5
        movei   0,-4(17)
        hrli    0,010
        blt     0,(17)
        move    010,1
        move    011,2
        move    014,3
        move    1,2
        pushj   17,d6fs_bitmap_pos
        caml    1,010(010)
        jrst    d6fs_freemap_set_fail
        move    011,1                     ; map block index
        move    012,2                     ; word index
        move    013,3                     ; bit index
        add     1,7(010)
        move    2,1
        move    1,010
        pushj   17,d6fs_reader_get_block
        jumpe   1,d6fs_freemap_set_fail
        add     1,012
        move    012,1
        move    1,013
        pushj   17,d6fs_bitmap_mask
        jumpe   014,d6fs_freemap_clear
        iorm    1,(012)
        jrst    d6fs_freemap_commit
d6fs_freemap_clear:
        andcam  1,(012)
d6fs_freemap_commit:
        move    2,011
        add     2,7(010)
        move    1,010
        pushj   17,d6fs_reader_commit_cache
        jumpn   1,d6fs_freemap_set_fail
        movei   1,1
        jumpe   014,d6fs_freemap_have_summary
        move    1,010
        move    2,011
        pushj   17,d6fs_map_block_has_free_i
        jumpl   1,d6fs_freemap_set_fail
d6fs_freemap_have_summary:
        move    3,1
        move    1,010
        move    2,011
        pushj   17,d6fs_summary_set_i
        jrst    d6fs_freemap_set_done
d6fs_freemap_set_fail:
        seto    1,
d6fs_freemap_set_done:
        jrst    d6fs_restore5


        .globl  fs_copy_words
        .globl  fs_backing_read
        .globl  fs_backing_write

        .globl  fs_zero_block_workspace
        .globl  fs_mres_vector_dispatch
        .globl  d6fs_mres_dispatch
        .globl  d6fs_provider_lookup
        .globl  d6fs_provider_readdir
        .globl  d6fs_provider_stat
        .globl  d6fs_provider_parent
        .globl  d6fs_provider_parent_name
        .globl  d6fs_provider_create_object
        .globl  d6fs_provider_unlink
        .globl  d6fs_provider_rename
        .globl  d6fs_provider_truncate
        .globl  d6fs_provider_chmod
        .globl  d6fs_provider_read_words
        .globl  d6fs_provider_write_words
        .globl  d6fs_provider_sync
        .globl  d6fs_provider_prepare_unmount

; D6FS provider dispatch.  CREATE, MKDIR and SYMLINK share one compact
; object creator.  The wrappers only reshape the generic request ABI.
d6fs_mres_dispatch:
d6fs_mres_reg_dispatch:
        cain    6,022                    ; FS_MRES_OP_MOUNT_UNIT (18)
        jrst    d6fs_mount_validated
        ldb     7,[POINT 6,1,11]        ; public mount id 1..capacity
        sojl    7,kret_neg1             ; zero-based MM reader slot
        caml    7,vfs_mount_limit
        jrst    kret_neg1
        skipn   d6fs_reader_slots_base
        jrst    kret_neg1
        add     7,d6fs_reader_slots_base
        move    7,(7)
        jumpe   7,kret_neg1
        movem   7,d6fs_active_reader
        ; Ordinary requests must not use a replacement volume after a
        ; known transfer failure. Reuse the serialized physical proof.
        ; AC1..6 are the provider ABI; only AC7 is scratch on entry.
        skipn   7,dtfs_media_base
        jrst    kret_neg1
        push    17,2
        ldb     2,[POINT 6,1,11]
        addi    7,-1(2)
        pop     17,2
        move    7,(7)
        cain    6,033                   ; explicit administrative discard
        jrst    d6fs_discard_v1939
        trne    7,0020000               ; exclusive VFS retirement
        jrst    d6fs_dispatch_unmount_v1931
        cain    6,020                   ; PREPARE needs held barrier
        jrst    kret_neg1
        cain    6,030
        jrst    d6fs_pure_media_v1927
        cain    6,026
        jrst    d6fs_provider_recovery_read
        cain    6,024                   ; REMOUNT needs selected header
        jrst    d6fs_dispatch_proof_v1931
        jumpe   7,d6fs_dispatch_ready_v1930
        caie    7,1                     ; only READ_SUSPECT is recoverable
        jrst    kret_neg1
        jrst    d6fs_dispatch_proof_v1931
d6fs_dispatch_unmount_v1931:
        caie    6,020
        jrst    kret_neg1
        ; Even a healthy mount needs a fresh identity proof before
        ; CLEAN or retirement. The proof preserves the held barrier.
d6fs_dispatch_proof_v1931:
        ; Preserve the complete request across the sleeping raw proof.
        add     17,[6,,6]
        movei   7,-5(17)
        hrli    7,1
        blt     7,(17)
        pushj   17,d6fs_pure_media_v1927
        jumpn   1,d6fs_dispatch_fail_v1930
        movei   7,1
        hrli    7,-5(17)
        blt     7,6
        sub     17,[6,,6]
d6fs_dispatch_ready_v1930:
        cain    6,024                    ; FS_MRES_OP_D6FS_REMOUNT (20)
        jrst    d6fs_provider_toggle_state
        cain    6,025                    ; FS_MRES_OP_SPACE (21)
        jrst    d6fs_provider_space
        move    7,[d6fs_mres_vector]
        jrst    fs_mres_vector_dispatch
d6fs_dispatch_fail_v1930:
        sub     17,[6,,6]
        jrst    kret_neg1

; AC1=actual failed reader, AC2=READ_SUSPECT (1) or WRITE_UNCERTAIN (2).
; Serialized provider call: record the fault only for the exact published
; reader, never a boot probe or a reused mount slot. Invalidate the
; overwritten workspace and the failed source's private cache tag only;
; an independent mounted filesystem remains a valid clean cache hit.
; No I/O or allocation.
        .globl d6fs_note_failure_v1929
        .globl bcache_state
d6fs_note_failure_v1929:
        pushj   17,bcache_workspace_invalidate
        ldb     3,[POINT 6,1(1),35]
        hrrz    4,bcache_state
        jumpe   4,d6fs_note_slot_v1929
        move    5,(4)
        lsh     5,-030
        move    6,3
        iori    6,01000                  ; BCACHE_SOURCE_D6FS | mount ID
        camn    5,6
        setom   (4)
d6fs_note_slot_v1929:
        sojl    3,d6fs_note_done_v1929
        caml    3,vfs_mount_limit
        jrst    d6fs_note_done_v1929
        skipn   4,d6fs_reader_slots_base
        jrst    d6fs_note_done_v1929
        add     4,3
        came    1,(4)
        jrst    d6fs_note_done_v1929
        skipn   4,dtfs_media_base
        jrst    d6fs_note_done_v1929
        add     4,3
        iorm    2,(4)
d6fs_note_done_v1929:
        popj    17,

; AC1=reader; physically read the selected A/B superblock, never BCACHE.
; Return 0 and UUID in AC2/AC3 only if the selected header matches the
; reader's admitted geometry, sequence and writable state. A RO recovery
; root may be DIRTY; an unpublished secondary must be CLEAN. This is an
; identity proof, not a second full structural filesystem scan.
        .globl  d6fs_media_header_v1927
        .globl  bcache_invalidate_all
        .globl  dtfs_media_base
        .globl  tsfs_file_shape_base
        .globl  tsfs_extent_media_base
d6fs_media_header_v1927:
        push    17,010
        move    010,1
        pushj   17,bcache_invalidate_all
        ; Poison the complete header before I/O. A falsely successful
        ; zero/short transfer must not reuse a cached valid superblock.
        setzm   fs_block_workspace
        move    4,[fs_block_workspace,,fs_block_workspace+1]
        blt     4,fs_block_workspace+0177
        move    2,011(010)
        move    4,1(010)
        trne    4,0200                  ; selected copy B
        move    2,012(010)
        movei   1,013(010)
        movei   3,fs_block_workspace
        pushj   17,fs_backing_read
        jumpn   1,d6fs_media_bad_v1927
        move    2,fs_block_workspace
        came    2,[044066263602]        ; D6FSV2 magic/version
        jrst    d6fs_media_bad_v1927
        move    2,fs_block_workspace+1
        came    2,2(010)                ; exact selected generation
        jrst    d6fs_media_bad_v1927
        move    2,fs_block_workspace+2
        move    3,1(010)
        trne    3,0100                  ; mounted writable -> DIRTY
        jrst    d6fs_media_dirty_v1927
        jumpe   2,d6fs_media_geom_v1927
        andi    3,077
        caie    3,1                     ; only RO recovery root can be DIRTY
        jrst    d6fs_media_bad_v1927
d6fs_media_dirty_v1927:
        caie    2,1
        jrst    d6fs_media_bad_v1927
d6fs_media_geom_v1927:
        ; Reader words 3..010 correspond exactly to SB words 7..014.
        movei   4,3(010)
        movei   5,fs_block_workspace+7
        movei   6,6
d6fs_media_geom_loop_v1927:
        move    2,(4)
        came    2,(5)
        jrst    d6fs_media_bad_v1927
        aoj     4,
        aoj     5,
        sojg    6,d6fs_media_geom_loop_v1927
        move    2,1(010)
        lsh     2,-014
        came    2,fs_block_workspace+015
        jrst    d6fs_media_bad_v1927
        move    2,fs_block_workspace+016
        caie    2,1
        jrst    d6fs_media_bad_v1927
        move    2,fs_block_workspace+3
        move    3,fs_block_workspace+4
        setz    1,
        jrst    d6fs_media_done_v1927
d6fs_media_bad_v1927:
        seto    1,
d6fs_media_done_v1927:
        pop     17,010
        popj    17,

; Serialized private PURE operation. Keep the mounted UUID immutable;
; a refused physical proof marks this mount unavailable for later DROP.
; A successful retry clears only this mount's identity-proof failure.
        .globl  d6fs_pure_media_v1927
d6fs_pure_media_v1927:
        ldb     2,[POINT 6,1,11]
        move    1,d6fs_active_reader
        jumpe   1,kret_neg1
        ldb     3,[POINT 6,1(1),35]
        came    2,3
        jrst    kret_neg1
        sojl    2,kret_neg1
        caml    2,vfs_mount_limit
        jrst    kret_neg1
        skipn   dtfs_media_base
        jrst    kret_neg1
        skipn   tsfs_file_shape_base
        jrst    kret_neg1
        skipn   tsfs_extent_media_base
        jrst    kret_neg1
        push    17,011
        move    011,2
        move    4,dtfs_media_base
        add     4,011
        move    6,(4)
        ; Identity alone cannot prove that a failed write was atomic.
        ; Keep write uncertainty sticky for this mount lifetime.
        trz     6,0020000               ; internal PREPARE proof only
        caile   6,1
        jrst    d6fs_pure_media_bad_v1927
        jumpl   6,d6fs_pure_media_bad_v1927
        movei   6,1
        iorm    6,(4)                   ; read proof unavailable until success
        move    4,tsfs_file_shape_base
        add     4,011
        move    5,tsfs_extent_media_base
        add     5,011
        move    6,(4)
        ior     6,(5)
        jumpe   6,d6fs_pure_media_bad_v1927 ; all-zero UUID is not identity
        pushj   17,d6fs_media_header_v1927
        jumpn   1,d6fs_pure_media_done_v1927
        move    4,tsfs_file_shape_base
        add     4,011
        came    2,(4)
        jrst    d6fs_pure_media_bad_v1927
        move    4,tsfs_extent_media_base
        add     4,011
        came    3,(4)
        jrst    d6fs_pure_media_bad_v1927
        move    4,dtfs_media_base
        add     4,011
        movei   6,1
        andcam  6,(4)
        jrst    d6fs_pure_media_done_v1927
d6fs_pure_media_bad_v1927:
        seto    1,
d6fs_pure_media_done_v1927:
        pop     17,011
        popj    17,

; Recovery inspection, serialized by fs_provider_reg_call.
; AC2=logical D6FS block, AC3=physical mapped user buffer.
; The syscall checks privileges and read-only policy before reaching here.
d6fs_provider_recovery_read:
        jumpe   3,kret_neg1
        move    1,d6fs_active_reader
        jumpe   1,kret_neg1
        move    4,1                      ; backing descriptor starts at word 013
        addi    4,013
        move    1,4
        jrst    fs_backing_read

; Return exact filesystem capacity and allocated words.  Scan the freemap a
; word at a time; counting set bits with x &= x-1 makes cost proportional to
; map words plus allocated blocks rather than to total filesystem blocks.
d6fs_provider_space:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        move    010,d6fs_active_reader
        move    011,3(010)              ; valid bits remaining
        setz    012,                    ; map block index
        setz    013,                    ; allocated blocks
d6fs_provider_space_map:
        jumpe   011,d6fs_provider_space_done
        caml    012,010(010)            ; freemap_blocks
        jrst    d6fs_provider_space_fail
        move    2,7(010)                ; freemap_start
        add     2,012
        move    1,010
        pushj   17,d6fs_reader_get_block
        jumpe   1,d6fs_provider_space_fail
        move    4,1                     ; current map word
        move    5,011                   ; valid bits in this map block
        camle   5,[011000]
        movei   5,011000
        move    6,5
        idivi   6,044                   ; AC6 full words, AC7 remainder
d6fs_provider_space_words:
        jumpe   6,d6fs_provider_space_partial
        move    1,(4)
d6fs_provider_space_bits:
        jumpe   1,d6fs_provider_space_word_done
        move    2,1
        subi    2,1
        and     1,2
        aoj     013,
        jrst    d6fs_provider_space_bits
d6fs_provider_space_word_done:
        aoj     4,
        sojg    6,d6fs_provider_space_words
        jumpe   7,d6fs_provider_space_next_map
d6fs_provider_space_partial:
        movei   2,044
        sub     2,7                     ; 36 - valid tail bits
        seto    3,
        lsh     3,0(2)                  ; valid bits are MSB-first
        move    1,(4)
        and     1,3
        setz    7,                      ; tail consumed on this pass
        movei   6,1                    ; reuse common popcount completion
        jrst    d6fs_provider_space_bits
d6fs_provider_space_next_map:
        sub     011,5
        aoja    012,d6fs_provider_space_map
d6fs_provider_space_done:
        move    1,3(010)
        lsh     1,7                     ; 128 words/block
        move    2,013
        lsh     2,7
        jrst    d6fs_restore4
d6fs_provider_space_fail:
        seto    1,
        jrst    d6fs_restore4



        .globl  vfs_mount_prevalidated
        .globl  mm_alloc
        .globl  mm_free
        .globl  proc_swap_storage_invariant_v30
; Provider-private runtime mount entry.
; AC1=validated 14-word handoff, AC2=target vnode, AC3=flags.
; Secondary mounts are read-only until the later remount/recovery phase defines
; the complete writable transition protocol.
d6fs_mount_validated:
        jumpe   1,kret_neg1
        caie    3,1                      ; VFS_MOUNT_RDONLY
        jrst    kret_neg1
        move    5,013(1)                 ; versioned handoff marker
        came    5,[044066263602]
        jrst    kret_neg1

        ; The transient scanner owns full filesystem validation.  Resident
        ; code checks only fields needed to keep provider/backing dispatch safe.
        move    5,015(1)                 ; backing.blocks / total capacity
        jumpe   5,kret_neg1
        came    5,3(1)                   ; total_blocks must agree
        jrst    kret_neg1
        push    17,1                     ; handoff
        push    17,2                     ; target vnode
        push    17,[0]                   ; allocated reader base
        movei   5,(17)                   ; mm_alloc basep -> local stack word
        push    17,5                     ; fifth mm_alloc arg
        movei   1,016                    ; struct d6fs_reader
        movei   2,3                      ; MM_TYPE_KERNEL_DYNAMIC
        movei   3,010                    ; D6FS_READER_MM_OWNER
        setz    4,                       ; no alignment requirement
        pushj   17,mm_alloc
        sub     17,kconst_1_1
        jumpn   1,d6fs_mount_bad

        move    5,(17)                   ; new mount-owned reader
        move    4,5                      ; BLT handoff into dynamic reader
        hrl     4,-2(17)
        blt     4,015(5)

        ; Capture physical identity before publishing the public mount.
        ; The legacy validated handoff has no UUID words. Keep the same
        ; ABI and require its selected superblock to match its geometry.
        move    4,[fs_backing_direct_read,,fs_backing_direct_write]
        movem   4,013(5)
        skipn   dtfs_media_base
        jrst    d6fs_mount_free
        skipn   tsfs_file_shape_base
        jrst    d6fs_mount_free
        skipn   tsfs_extent_media_base
        jrst    d6fs_mount_free
        move    1,5
        pushj   17,d6fs_media_header_v1927
        jumpn   1,d6fs_mount_free
        ; vfs_mount_prevalidated does not sleep or touch the workspace.
        move    5,(17)
        movei   6,013(5)                 ; temporary root-vnode scratch
        push    17,6                     ; sixth arg: rootp
        push    17,[1]                   ; fifth arg: VFS_MOUNT_RDONLY
        move    1,-3(17)                 ; target vnode
        movei   2,6                      ; D6FS_PROVIDER
        movei   3,1                      ; D6FS_KIND_NODE
        move    4,4(5)                   ; root_fcb
        pushj   17,vfs_mount_prevalidated
        sub     17,kconst_2_2
        jumpn   1,d6fs_mount_free

        move    5,(17)
        move    6,d6fs_reader_slots_base
        add     6,7
        movem   5,(6)
        movem   5,d6fs_active_reader
        move    4,dtfs_media_base
        add     4,7
        setzm   (4)
        move    4,tsfs_file_shape_base
        add     4,7
        move    6,fs_block_workspace+3
        movem   6,(4)
        move    4,tsfs_extent_media_base
        add     4,7
        move    6,fs_block_workspace+4
        movem   6,(4)
        move    6,1(5)                   ; prepacked summary/copy state
        move    4,7                      ; mount helper leaves zero-based slot AC7
        addi    4,1                      ; public mount id
        ior     6,4
        movem   6,1(5)
        move    4,[fs_backing_direct_read,,fs_backing_direct_write]
        movem   4,013(5)                 ; replace root scratch with trusted ops
        setz    1,
        jrst    d6fs_mount_done

d6fs_mount_free:
        move    1,(17)                   ; new reader was never installed
        movei   2,3
        movei   3,010
        pushj   17,mm_free
        ; Unpublished reader has no durable mount owner on rollback.
        ; Never discard its stack-local address after a refused free.
        jumpn   1,proc_swap_storage_invariant_v30
        seto    1,
        jrst    d6fs_mount_done

d6fs_mount_bad:
        seto    1,
d6fs_mount_done:
        sub     17,kconst_3_3
        popj    17,

d6fs_mres_create:
        movei   5,1                     ; regular file type
        trnn    3,010000                ; private VFS CREATE-as-FIFO marker
        jrst    d6fs_mres_create_common
        andi    3,07777                 ; leave only persistent mode bits
        movei   5,4                     ; FIFO type
        jrst    d6fs_mres_create_common

d6fs_mres_mkdir:
        movei   5,2                     ; directory type
d6fs_mres_create_common:
        move    6,4                     ; nodep
        move    4,3                     ; mode => value
        setz    3,                      ; no payload
        jrst    d6fs_mres_create_call

d6fs_mres_symlink:
        move    6,4                     ; nodep
        setz    4,                      ; symlink mode/value unused
        movei   5,3                     ; symlink type
d6fs_mres_create_call:
        add     17,kconst_2_2
        movem   5,(17)                  ; C arg 5: type
        movem   6,-1(17)                ; C arg 6: nodep
        pushj   17,d6fs_provider_create_object
        sub     17,kconst_2_2
        popj    17,

        .data
d6fs_mres_vector:
        .word   d6fs_provider_lookup,,d6fs_provider_readdir
        .word   d6fs_provider_stat,,d6fs_provider_parent
        .word   d6fs_provider_parent_name,,d6fs_mres_create
        .word   d6fs_mres_mkdir,,d6fs_mres_symlink
        .word   d6fs_provider_unlink,,d6fs_provider_rename
        .word   d6fs_provider_truncate,,d6fs_provider_chmod
        .word   d6fs_provider_read_words,,d6fs_provider_write_words
        .word   d6fs_provider_sync,,d6fs_provider_prepare_unmount
        .text

; int d6fs_reader_read_words(reader, fcb, off, buf, nwords)
; int d6fs_reader_write_words(reader, fcb, off, buf, nwords)
;
; Both operations share block mapping and transfer-size calculation.  A saved
; tail address selects read copying or write copying/commit after each mapped
; block, avoiding a per-block read/write mode test.
        .globl  d6fs_reader_read_words
d6fs_reader_read_words:
        jumpe   1,kret_neg1
        jumpe   2,kret_neg1
        jumpe   4,kret_neg1
        move    5,2(2)                   ; file size in words
        caml    3,5                      ; off >= size
        jrst    kret_zero
        movei   0,d6fs_reader_read_transfer
        jrst    d6fs_reader_rw_save

        .globl  d6fs_reader_write_words
d6fs_reader_write_words:
        jumpe   1,kret_neg1
        jumpe   2,kret_neg1
        jumpe   4,kret_neg1
        movei   0,d6fs_reader_write_transfer

; Save the common loop state plus one transfer-tail address.  The original
; fifth C argument is therefore nine words below the resulting stack top.
d6fs_reader_rw_save:
        add     17,kconst_7_7
        movei   7,-6(17)
        hrli    7,010
        blt     7,(17)
        push    17,0                     ; transfer tail
        move    010,1                    ; reader
        move    011,2                    ; fcb
        move    012,3                    ; base file offset
        move    013,4                    ; source/destination buffer
        move    014,-011(17)             ; original fifth arg: nwords
        setz    015,                     ; done
        caie    0,d6fs_reader_read_transfer
        jrst    d6fs_reader_rw_loop
        sub     5,012                    ; read available = size - off
        camle   014,5
        move    014,5                    ; nwords = min(nwords, available)

d6fs_reader_rw_loop:
        caml    015,014                  ; continue while done < nwords
        jrst    d6fs_reader_rw_done
        move    016,012
        add     016,015                  ; pos = off + done
        move    2,016
        lsh     2,-7                     ; file block
        move    1,011
        pushj   17,d6fs_file_block
        jumpl   1,d6fs_reader_rw_fail  ; only negative value is invalid
        move    016,1                    ; logical block (needed by write)
        move    2,1
        move    1,010
        pushj   17,d6fs_reader_get_block
        jumpe   1,d6fs_reader_rw_fail
        move    7,012
        add     7,015                    ; recompute pos after helper call
        andi    7,0177                   ; offset within block
        movei   5,0200
        sub     5,7                      ; max words in this block
        move    4,014
        sub     4,015                    ; words remaining
        camle   5,4
        move    5,4                      ; take
        jrst    @(17)                   ; operation-specific transfer tail

d6fs_reader_read_transfer:
        add     1,7                      ; source in cached block
        move    2,013
        add     2,015                    ; destination address
        move    3,5
        pushj   17,fs_copy_words
        add     015,5
        jrst    d6fs_reader_rw_loop

d6fs_reader_write_transfer:
        move    1,013
        add     1,015                    ; source address
        movei   2,fs_block_workspace(7)  ; destination in cached block
        move    3,5
        pushj   17,fs_copy_words
        add     015,5                    ; consume take before commit clobbers AC5
        move    1,010
        move    2,016
        pushj   17,d6fs_reader_commit_cache
        jumpn   1,d6fs_reader_rw_fail
        jrst    d6fs_reader_rw_loop

d6fs_reader_rw_done:
        move    1,015
        jrst    d6fs_reader_rw_exit
d6fs_reader_rw_fail:
        seto    1,
d6fs_reader_rw_exit:
        pop     17,0

d6fs_restore7:
        pop     17,016
d6fs_restore6:
        pop     17,015
d6fs_restore5:
        pop     17,014
d6fs_restore4:
        pop     17,013
d6fs_restore3:
        pop     17,012
d6fs_restore2:
        pop     17,011
d6fs_restore1:
        pop     17,010
        popj    17,

        .globl  d6fs_reader_commit_cache
; int d6fs_reader_commit_cache(reader, logical)
d6fs_reader_commit_cache:
        jumpe   1,d6fs_reader_commit_bad
        move    4,1(1)                   ; packed mount state
        trnn    4,0100                    ; D6FS_PROVIDER_MOUNT_WRITABLE
        jrst    d6fs_reader_commit_invalidate
        caml    2,3(1)                   ; logical >= total_blocks
        jrst    d6fs_reader_commit_invalidate
        ; The caller may have edited the shared workspace after a cache hit.
        ; It must stop being a clean slot before write-through begins; only a
        ; successful backing write below re-tags the new contents.
        pushj   17,bcache_workspace_invalidate
        push    17,010
        push    17,011
        push    17,012
        move    010,1
        move    011,2
        move    012,1(010)
        andi    012,077
        iori    012,01000                ; BCACHE_SOURCE_D6FS
        lsh     012,030
        ior     012,011
        movei   1,013(010)               ; embedded struct fs_backing
        move    2,011
        movei   3,fs_block_workspace
        pushj   17,fs_backing_write
        jumpn   1,d6fs_reader_commit_io_error_v1538
        move    1,012
        movei   2,fs_block_workspace
        pushj   17,bcache_store          ; refresh only after write-through
        setz    1,
        jrst    d6fs_reader_commit_done
d6fs_reader_commit_io_error_v1538:
        move    1,010
        movei   2,2                     ; WRITE_UNCERTAIN
        pushj   17,d6fs_note_failure_v1929
        movei   1,6                     ; D6FS provider
        move    2,1(010)                ; actual writing reader's mount ID
        andi    2,077
        pushj   17,kcore_root_fs_io_failure_v1538
d6fs_reader_commit_fail_saved:
        seto    1,
d6fs_reader_commit_done:
        jrst    d6fs_restore3
d6fs_reader_commit_invalidate:
d6fs_reader_commit_bad:
        jrst    kret_neg1

        .globl  d6fs_reader_write_block
; int d6fs_reader_write_block(reader, logical, block)
d6fs_reader_write_block:
        jumpe   1,kret_neg1
        jumpe   3,kret_neg1
        caml    2,3(1)
        jrst    kret_neg1
        camn    3,[fs_block_workspace]
        jrst    d6fs_reader_write_block_commit
        movei   4,fs_block_workspace
        hrl     4,3
        blt     4,fs_block_workspace+0177
d6fs_reader_write_block_commit:
        jrst    d6fs_reader_commit_cache

        .globl  d6fs_reader_zero_block
; int d6fs_reader_zero_block(reader, logical)
d6fs_reader_zero_block:
        jumpe   1,kret_neg1
        caml    2,3(1)
        jrst    kret_neg1
        push    17,2                     ; zero helper clobbers AC2 to 0177
        pushj   17,fs_zero_block_workspace
        pop     17,2                     ; restore requested logical block
        jrst    d6fs_reader_commit_cache

; Compact D6FS provider metadata/growth helpers.  These are leaf-sized
; representation operations shared by the larger C policy paths.
        .globl  d6fs_provider_set_extent
; void d6fs_provider_set_extent(fcb, index, start, blocks)
; Internal helper: callers pass validated index/start/block values.
d6fs_provider_set_extent:
        subi    4,1                     ; encoded length is blocks - 1
        move    5,3
        lsh     5,014
        move    6,4
        andi    6,07777
        ior     5,6
        move    6,1
        addi    6,6
        add     6,2
        movem   5,(6)
        move    5,2
        lsh     5,2
        add     5,2                     ; shift = index * 5
        movei   6,037
        lsh     6,0(5)
        andca   6,5(1)                  ; clear prior high-length field
        ldb     4,[POINT 5,4,027]
        lsh     4,0(5)
        ior     6,4
        movem   6,5(1)
        popj    17,

        .globl  d6fs_provider_clear_extent
; void d6fs_provider_clear_extent(fcb, index)
; Internal helper: callers pass an index in [0,D6FS_EXTENTS).
d6fs_provider_clear_extent:
        move    3,1
        addi    3,6
        add     3,2
        setzm   (3)
        move    3,2
        lsh     3,2
        add     3,2
        movei   4,037
        lsh     4,0(3)
        andcam  4,5(1)
        popj    17,

        .globl  d6fs_provider_free_file_tail
; int d6fs_provider_free_file_tail(fcb, first_file_block)
d6fs_provider_free_file_tail:
        push    17,010
        push    17,011
        move    010,1
        move    011,2
d6fs_provider_free_tail_loop:
        move    1,010
        move    2,011
        pushj   17,d6fs_file_block
        camn    1,[-1]
        jrst    d6fs_provider_free_tail_ok
        move    2,1
        move    1,d6fs_active_reader
        setz    3,
        pushj   17,d6fs_freemap_set
        jumpn   1,d6fs_provider_free_tail_done
        aoja    011,d6fs_provider_free_tail_loop
d6fs_provider_free_tail_ok:
        setz    1,
d6fs_provider_free_tail_done:
        jrst    d6fs_restore2

; int d6fs_provider_dirent(vnode_t dir, unsigned int slot,
;     struct d6fs_dirent_info *di)
; Keep only fixed scratch objects and the two live input values on the stack.
; This avoids GCC's five-register save area on this heavily shared helper.
        .globl  d6fs_provider_dirent
d6fs_provider_dirent:
        jumpe   3,kret_neg1
        add     17,[043,,043]            ; FCB + info + raw + slot/di + arg5
        movem   2,-2(17)                 ; slot
        movem   3,-1(17)                 ; decoded dirent output
        movei   2,-042(17)               ; 020-word FCB scratch
        movei   3,-022(17)               ; 012-word decoded FCB info
        pushj   17,d6fs_provider_fcb
        jumpn   1,d6fs_provider_dirent_fail
        move    1,-022(17)               ; info.type
        caie    1,2                      ; D6FS_TYPE_DIR
        jrst    d6fs_provider_dirent_fail
        move    3,-2(17)                 ; off = slot * 6
        imuli   3,6
        move    5,-013(17)               ; validated positive info.size_words
        caml    3,5                      ; off < size_words?
        jrst    d6fs_provider_dirent_eof
        sub     5,3
        caige   5,6                      ; malformed short final dirent?
        jrst    d6fs_provider_dirent_fail
        move    1,d6fs_active_reader
        movei   2,-042(17)
        movei   4,-010(17)               ; 6-word raw dirent scratch
        movei   5,6
        movem   5,(17)                   ; fifth argument: nwords
        pushj   17,d6fs_reader_read_words
        caie    1,6
        jrst    d6fs_provider_dirent_fail
        movei   1,-010(17)
        move    2,d6fs_active_reader
        move    2,6(2)                   ; fcb_count
        move    3,-1(17)
        pushj   17,d6fs_dirent_decode_valid
        jumpe   1,d6fs_provider_dirent_fail
        movei   1,1
        jrst    d6fs_provider_dirent_done
d6fs_provider_dirent_eof:
        setz    1,
        jrst    d6fs_provider_dirent_done
d6fs_provider_dirent_fail:
        seto    1,
d6fs_provider_dirent_done:
        sub     17,[043,,043]
        popj    17,

; Private provider helpers use the same 0/-1 convention as reader helpers.
; Keeping these in assembly avoids compiler result normalization and allows
; successful FCB validation to tail-call d6fs_reader_fcb directly.
        .globl  d6fs_provider_fcb
d6fs_provider_fcb:
        move    6,2
        move    7,3
        hrrz    2,1
        move    1,d6fs_active_reader
        move    3,6
        move    4,7
        jrst    d6fs_reader_fcb

; unsigned int d6fs_provider_vtype(unsigned int type)
; D6FS types reaching this helper are validated REG/DIR/SYMLINK/FIFO 1..4.
; XCT keeps the translation smaller than a branch chain/table.
        .globl  d6fs_provider_vtype
d6fs_provider_vtype:
        xct     d6fs_provider_vtype_ops-1(1)
        popj    17,
d6fs_provider_vtype_ops:
        movei   1,2                     ; REG -> VFS_TYPE_REG
        movei   1,1                     ; DIR -> VFS_TYPE_DIR
        movei   1,6                     ; SYMLINK -> VFS_TYPE_SYMLINK
        movei   1,7                     ; FIFO -> VFS_TYPE_FIFO

; int d6fs_provider_stat(vnode_t node, struct vfs_stat *st)
        .globl  d6fs_provider_stat
d6fs_provider_stat:
        jumpe   2,kret_neg1
        add     17,kconst_13_13            ; info + st pointer
        movem   2,-012(17)
        movei   2,0
        movei   3,-011(17)
        pushj   17,d6fs_provider_fcb
        jumpn   1,d6fs_provider_stat_fail
        skipn   1,-011(17)
        jrst    d6fs_provider_stat_fail
        pushj   17,d6fs_provider_vtype
        move    2,-012(17)
        movem   1,(2)                    ; st->type
        move    1,-7(17)
        movem   1,1(2)                   ; st->mode
        setzm   2(2)                     ; reserved
        move    1,-2(17)
        movem   1,3(2)                   ; st->size_words
        move    1,-4(17)
        movem   1,4(2)                   ; st->uid
        move    1,-3(17)
        movem   1,5(2)                   ; st->gid
        move    1,-1(17)
        movem   1,6(2)                   ; st->mtime
        setz    1,
        jrst    d6fs_provider_stat_done
d6fs_provider_stat_fail:
        seto    1,
d6fs_provider_stat_done:
        sub     17,kconst_13_13
        popj    17,

; int d6fs_provider_read_words(vnode_t node, unsigned int off,
;     kword_t *buf, unsigned int nwords)
; Validate into one compact FCB/info frame and leave nwords in the outgoing
; fifth-argument slot for d6fs_reader_read_words.
        .globl  d6fs_provider_read_words
d6fs_provider_read_words:
        jumpe   3,kret_neg1
        add     17,[035,,035]            ; FCB + info + off/buf/nwords
        movem   2,-2(17)                 ; off
        movem   3,-1(17)                 ; buf
        movem   4,(17)                   ; outgoing arg 5: nwords
        movei   2,-034(17)               ; 020-word FCB scratch
        movei   3,-014(17)               ; 012-word decoded info
        pushj   17,d6fs_provider_fcb
        jumpn   1,d6fs_provider_read_words_fail
        move    1,-014(17)               ; info.type
        cain    1,1                      ; D6FS_TYPE_REG
        jrst    d6fs_provider_read_words_ok
        caie    1,3                      ; D6FS_TYPE_SYMLINK
        jrst    d6fs_provider_read_words_fail
d6fs_provider_read_words_ok:
        move    1,d6fs_active_reader
        movei   2,-034(17)
        move    3,-2(17)
        move    4,-1(17)
        pushj   17,d6fs_reader_read_words
        jrst    d6fs_provider_read_words_done
d6fs_provider_read_words_fail:
        seto    1,
d6fs_provider_read_words_done:
        sub     17,[035,,035]
        popj    17,

; int d6fs_provider_sync(vnode_t node)
        .globl  d6fs_provider_sync
d6fs_provider_sync:
        jrst    kret_zero

; Publish the opposite A/B superblock using the verified selected
; header still in the shared workspace. Both REMOUNT and PREPARE have
; proved it under the provider lease. Never copy the stale alternate.
; This private state transition may write even from RO; ordinary file
; writes still require the reader's writable bit.
d6fs_provider_toggle_state:
        move    5,d6fs_active_reader
        move    4,1(5)
        move    2,012(5)                 ; current A -> publish B
        trne    4,0200                    ; current B -> publish A
        move    2,011(5)
        move    4,2(5)
        addi    4,1
        movem   4,fs_block_workspace+1   ; sequence
        ldb     4,[POINT 1,1(5),29]      ; current writable bit
        xori    4,1                      ; media state: RW->CLEAN, RO->DIRTY
        movem   4,fs_block_workspace+2
        movei   1,013(5)
        movei   3,fs_block_workspace
        pushj   17,fs_backing_write
        jumpn   1,d6fs_toggle_fail_v1931
        move    5,d6fs_active_reader
        aos     2(5)
        movei   4,0300                   ; WRITABLE | COPY
        xorm    4,1(5)
        ldb     4,[POINT 6,1(5),35]      ; mount id
        movei   6,1
        lsh     6,-1(4)
        xorm    6,vfs_mount_policy       ; toggle RO bit after publication
        jrst    kret_zero
d6fs_toggle_fail_v1931:
        move    1,d6fs_active_reader
        movei   2,2                     ; incomplete superblock write
        pushj   17,d6fs_note_failure_v1929
        movei   1,6
        move    2,d6fs_active_reader
        ldb     2,[POINT 6,1(2),35]
        pushj   17,kcore_root_fs_io_failure_v1538
        jrst    kret_neg1

; int d6fs_provider_prepare_unmount(vnode_t root)
        .globl  d6fs_provider_prepare_unmount
        .globl vfs_unmount_owner_check_v1523
        .globl vfs_dtfs_poisoned_slot_v1531
; Called with the physical lease and VFS barrier. No media proof or
; publication is permitted for an explicitly abandoned poisoned disk.
; Revalidate the exact published root and reader's public mount ID.
d6fs_discard_v1939:
        trnn    7,0020000
        jrst    kret_neg1
        push    17,1
        ldb     1,[POINT 6,1,11]
        subi    1,1
        pushj   17,vfs_dtfs_poisoned_slot_v1531
        pop     17,2
        jumpn   1,kret_neg1
        caie    7,6
        jrst    kret_neg1
        came    2,6
        jrst    kret_neg1
        move    5,d6fs_active_reader
        ldb     3,[POINT 6,1(5),35]
        ldb     4,[POINT 6,6,11]
        came    3,4
        jrst    kret_neg1
        jrst    d6fs_provider_unmount_done

d6fs_provider_prepare_unmount:
        ; Entered only via the serialized, quiescing dispatcher.
        move    5,d6fs_active_reader
        move    4,1(5)
        trnn    4,0100                    ; D6FS_PROVIDER_MOUNT_WRITABLE
        jrst    d6fs_provider_unmount_done
        pushj   17,d6fs_provider_toggle_state
        jumpn   1,kret_neg1
d6fs_provider_unmount_done:
        setz    1,
        pushj   17,bcache_reclaim        ; source id may be reused after unmount
        move    5,d6fs_active_reader
        ldb     1,[POINT 6,1(5),35]
        ; CLEAN and the lease wait may have slept. Check all owners
        ; after the last possible yield and before deleting the reader.
        pushj   17,vfs_unmount_owner_check_v1523
        jumpn   1,kret_neg1
        move    5,d6fs_active_reader
        ldb     4,[POINT 6,1(5),35]      ; mount id
        subi    4,1                      ; public mount ID -> MM slot
        push    17,4                     ; mm_free may clobber argument ACs
        move    1,5
        movei   2,3                      ; MM_TYPE_KERNEL_DYNAMIC
        movei   3,010                    ; D6FS_READER_MM_OWNER
        pushj   17,mm_free
        jumpn   1,d6fs_provider_unmount_free_fail
        pop     17,4
        move    5,d6fs_reader_slots_base
        add     5,4
        setzm   (5)
        ; VFS clears the barrier only after the root is unpublished.
        move    5,tsfs_file_shape_base
        add     5,4
        setzm   (5)
        move    5,tsfs_extent_media_base
        add     5,4
        setzm   (5)
        setzm   d6fs_active_reader
        jrst    kret_zero
d6fs_provider_unmount_free_fail:
        pop     17,4
        jrst    kret_neg1

        .globl  wall_time36

; int d6fs_provider_chmod(vnode_t node, unsigned int mode)
; The VFS also uses this provider slot as a private compact setattr channel:
;   AC2 0100000, AC3 UID9,,GID9 -> CHOWN
;   AC2 0100001, AC3 TIME36    -> UTIME
; Ordinary chmod keeps AC2 <= 07777.  One implementation avoids extra MRES
; vector entries while keeping the external VFS operations distinct.
        .globl  d6fs_provider_chmod
d6fs_provider_chmod:
        add     17,[035,,035]            ; FCB + info + node/cmd/value
        movem   1,-2(17)                 ; node
        movem   2,-1(17)                 ; mode or private command
        movem   3,(17)                   ; private value
        movei   2,-034(17)               ; 020-word FCB scratch
        movei   3,-014(17)               ; 012-word decoded info
        pushj   17,d6fs_provider_fcb
        jumpn   1,d6fs_provider_chmod_fail
        skipn   -014(17)                 ; FREE FCB
        jrst    d6fs_provider_chmod_fail
        move    4,-013(17)               ; info.flags
        trne    4,020                     ; D6FS_FLAG_IMMUTABLE
        jrst    d6fs_provider_chmod_fail
        move    5,-1(17)
        cain    5,0100000
        jrst    d6fs_provider_chown_store
        cain    5,0100001
        jrst    d6fs_provider_utime_store
        caile   5,07777
        jrst    d6fs_provider_chmod_fail
        move    4,-034(17)               ; FCB META
        dpb     5,[POINT 12,4,23]        ; replace mode bits 12..23
        movem   4,-034(17)
        jrst    d6fs_provider_attr_commit
d6fs_provider_chown_store:
        move    4,(17)                    ; compact UID9,,GID9
        move    5,4
        lsh     5,-011
        lsh     5,022                     ; UID -> FCB OWNER LH
        andi    4,0777                    ; GID -> FCB OWNER RH
        ior     4,5
        movem   4,-033(17)                ; preserve D6FS V2 on-media layout
        jrst    d6fs_provider_attr_commit
d6fs_provider_utime_store:
        move    4,(17)
        movem   4,-031(17)               ; FCB MTIME (word 3)
d6fs_provider_attr_commit:
        move    1,d6fs_active_reader
        hrrz    2,-2(17)
        movei   3,-034(17)
        pushj   17,d6fs_reader_put_fcb
        jrst    d6fs_provider_chmod_done
d6fs_provider_chmod_fail:
        seto    1,
d6fs_provider_chmod_done:
        sub     17,[035,,035]
        popj    17,

; int d6fs_provider_truncate(vnode_t node, unsigned int words)
        .globl  d6fs_provider_resize_fcb
        .globl  d6fs_provider_truncate
d6fs_provider_truncate:
        add     17,[035,,035]
        movem   1,-2(17)                 ; node
        movem   2,-1(17)                 ; words
        movei   2,-034(17)
        movei   3,-014(17)
        pushj   17,d6fs_provider_fcb
        jumpn   1,d6fs_provider_truncate_fail
        move    1,-014(17)
        caie    1,1                      ; regular files only
        jrst    d6fs_provider_truncate_fail
        move    4,-013(17)
        trne    4,021                    ; APPEND | IMMUTABLE
        jrst    d6fs_provider_truncate_fail
        move    1,-2(17)
        movei   2,-034(17)
        movei   3,-014(17)
        move    4,-1(17)
        pushj   17,d6fs_provider_resize_fcb
        jumpn   1,d6fs_provider_truncate_fail
        .globl  clkbind_dfr0
clkbind_dfr0:
        pushj   17,wall_time36
        movem   1,-031(17)
        ; CHMOD/CHOWN/UTIME use the identical FCB commit and 035-word frame.
        jrst    d6fs_provider_attr_commit
d6fs_provider_truncate_fail:
        jrst    d6fs_provider_chmod_fail

; int d6fs_provider_lookup(vnode_t dir, const struct vfs_name *name,
;     vnode_t *nodep)
; Keep only the output pointer and directory vnode across the directory scan.
; The 010-word scratch area is one decoded d6fs_dirent_info.
        .globl  d6fs_provider_scan_slot
        .globl  d6fs_provider_lookup
d6fs_provider_lookup:
        jumpe   3,kret_neg1
        add     17,[012,,012]
        movem   3,(17)                   ; output pointer
        movei   3,-1(17)                 ; matched slot scratch
        movei   4,-011(17)               ; decoded dirent scratch
        pushj   17,d6fs_provider_scan_slot
        jumpn   1,d6fs_provider_lookup_fail
        hrrz    1,-2(17)                 ; di.child_fcb
        tlo     1,060001                 ; provider 6, local NODE kind
        move    2,(17)
        movem   1,(2)
        setz    1,
        jrst    d6fs_provider_lookup_done
d6fs_provider_lookup_fail:
        seto    1,
d6fs_provider_lookup_done:
        sub     17,[012,,012]
        popj    17,

; int d6fs_provider_parent(vnode_t node, vnode_t *parentp)
; Keep the vnode and destination beside one decoded FCB-info scratch area.
        .globl  d6fs_provider_parent
d6fs_provider_parent:
        jumpe   2,kret_neg1
        add     17,kconst_14_14
        movem   1,-1(17)                 ; node
        movem   2,(17)                   ; parentp
        movei   2,0
        movei   3,-013(17)               ; 012-word decoded FCB info
        pushj   17,d6fs_provider_fcb
        jumpn   1,d6fs_provider_parent_fail
        hrrz    4,-1(17)                ; node index
        move    5,d6fs_active_reader
        camn    4,4(5)                   ; root_fcb: root is its own parent
        jrst    d6fs_provider_parent_build
        move    4,-2(17)                 ; fi.parent_fcb
        caml    4,6(5)                   ; reject parent outside FCB table
        jrst    d6fs_provider_parent_fail
d6fs_provider_parent_build:
        move    1,4
        tlo     1,060001                 ; provider 6, local NODE kind
d6fs_provider_parent_store:
        move    2,(17)
        movem   1,(2)
        setz    1,
        jrst    d6fs_provider_parent_done
d6fs_provider_parent_fail:
        seto    1,
d6fs_provider_parent_done:
        sub     17,kconst_14_14
        popj    17,

; int d6fs_provider_write_words(vnode_t node, unsigned int off,
;     const kword_t *buf, unsigned int nwords)
        .globl  d6fs_provider_write_words
        .globl  d6fs_reader_write_words
d6fs_provider_write_words:
        jumpe   3,kret_neg1
        add     17,[040,,040]
        movem   1,-4(17)                 ; node
        movem   2,-3(17)                 ; off
        movem   3,-2(17)                 ; buf
        hlrz    5,4
        movem   5,-037(17)               ; record mode, zero for ordinary write
        jumpe   5,d6fs_record_count_v172
        caie    5,2
        jrst    d6fs_provider_write_words_fail
        camn    2,[-1]                  ; only provider-resolved EOF
        jrst    d6fs_record_flagged_v172
        jrst    d6fs_provider_write_words_fail
d6fs_record_flagged_v172:
        hrrz    4,4
        jumpe   4,d6fs_provider_write_words_fail
        caile   4,037
        jrst    d6fs_provider_write_words_fail
d6fs_record_count_v172:
        movem   4,-1(17)                 ; nwords
        movei   2,-036(17)
        movei   3,-016(17)
        pushj   17,d6fs_provider_fcb
        jumpn   1,d6fs_provider_write_words_fail
        move    1,-016(17)
        caie    1,1                      ; regular files only
        jrst    d6fs_provider_write_words_fail
        move    4,-015(17)
        trne    4,020                    ; D6FS_FLAG_IMMUTABLE
        jrst    d6fs_provider_write_words_fail
        ; Atomic descriptor O_APPEND: the VFS passes offset -1.  This
        ; provider executes under fs_provider_serialized, so the freshly
        ; loaded FCB size is authoritative until the write completes.
        move    5,-3(17)
        camn    5,[-1]
        jrst    d6fs_provider_write_words_at_eof
        jrst    d6fs_provider_write_words_append_flag
d6fs_provider_write_words_at_eof:
        move    5,-7(17)                ; current FCB size_words
        movem   5,-3(17)
d6fs_provider_write_words_append_flag:
        trnn    4,1                      ; D6FS_FLAG_APPEND
        jrst    d6fs_provider_write_words_append_ok
        move    5,-3(17)
        came    5,-7(17)                 ; append requires off == old size
        jrst    d6fs_provider_write_words_fail
d6fs_provider_write_words_append_ok:
        move    5,-3(17)
        add     5,-1(17)                 ; need = off + nwords
        camle   5,-7(17)                 ; need <= old size: overwrite only
        jrst    d6fs_provider_write_words_resize
        jrst    d6fs_provider_write_words_store
d6fs_provider_write_words_resize:
        move    1,-4(17)
        movei   2,-036(17)
        movei   3,-016(17)
        move    4,5
        tlo     4,400000                ; stage extents; do not publish EOF
        pushj   17,d6fs_provider_resize_fcb
        jumpn   1,d6fs_provider_write_words_fail
        move    5,-3(17)
        tlo     5,400000                ; private marker: growth staged
        movem   5,-3(17)
d6fs_provider_write_words_store:
        move    5,-1(17)
        movem   5,(17)                   ; fifth arg: nwords
        move    1,d6fs_active_reader
        movei   2,-036(17)
        move    3,-3(17)
        tlz     3,400000                ; remove private staged marker
        move    4,-2(17)
        pushj   17,d6fs_reader_write_words
        jumpl   1,d6fs_provider_write_words_store_fail
        came    1,-1(17)                ; never publish short payload
        jrst    d6fs_provider_write_words_store_fail
        movem   1,(17)
        .globl  clkbind_dfr1
clkbind_dfr1:
        pushj   17,wall_time36
        movem   1,-033(17)
        move    1,d6fs_active_reader
        hrrz    2,-4(17)
        movei   3,-036(17)
        pushj   17,d6fs_reader_put_fcb
        jumpn   1,d6fs_record_publish_failed_v172
        move    1,(17)
        jrst    d6fs_provider_write_words_done
d6fs_provider_write_words_store_fail:
        skipge  -3(17)                  ; only staged growth needs rollback
        jrst    d6fs_provider_write_words_abort_stage
        jrst    d6fs_provider_write_words_fail
d6fs_provider_write_words_abort_stage:
        move    1,-4(17)
        movei   2,-036(17)
        movei   3,-016(17)
        pushj   17,d6fs_provider_abort_staged_growth
        ; If rollback itself fails, d6fsck must recover leaked blocks.
        ; Do not claim a successful write or publish the extended FCB.
        jrst    d6fs_provider_write_words_fail
d6fs_record_publish_failed_v172:
        skipn   -037(17)
        jrst    d6fs_provider_write_words_fail
        movni   1,2                     ; publication may have reached media
        jrst    d6fs_provider_write_words_done
d6fs_provider_write_words_fail:
        seto    1,
d6fs_provider_write_words_done:
        sub     17,[040,,040]
        popj    17,

; int d6fs_provider_readdir(vnode_t dir, unsigned int off,
;     struct vfs_dirent *ent)
; Keep scan state in a compact stack frame and reuse provider_dirent's decoded
; entry directly.  AC1-AC7 are call-clobbered, so no register save block is
; required around the helper calls.
        .globl  d6fs_provider_readdir
d6fs_provider_readdir:
        jumpe   3,kret_neg1
        add     17,kconst_15_15            ; di[8] + dir/off/ent/slot/seen
        movem   1,-4(17)
        movem   2,-3(17)
        movem   3,-2(17)
        setzm   -1(17)                   ; slot
        setzm   (17)                     ; seen
d6fs_provider_readdir_loop:
        move    1,-4(17)
        move    2,-1(17)
        movei   3,-014(17)               ; struct d6fs_dirent_info
        pushj   17,d6fs_provider_dirent
        jumpe   1,d6fs_provider_readdir_eof
        jumpl   1,d6fs_provider_readdir_fail
        skipn   -5(17)                   ; di.child_fcb
        jrst    d6fs_provider_readdir_next
        move    4,(17)
        aos     (17)
        came    4,-3(17)
        jrst    d6fs_provider_readdir_next
        movei   1,-014(17)               ; di.name
        move    2,-2(17)                 ; ent->name
        pushj   17,vfs_name_from_words
        move    1,-7(17)                 ; di.type
        pushj   17,d6fs_provider_vtype
        move    2,-2(17)
        movem   1,5(2)                   ; ent->type
        movei   1,1
        jrst    d6fs_provider_readdir_done
d6fs_provider_readdir_next:
        aos     -1(17)
        jrst    d6fs_provider_readdir_loop
d6fs_provider_readdir_eof:
        setz    1,
        jrst    d6fs_provider_readdir_done
d6fs_provider_readdir_fail:
        seto    1,
d6fs_provider_readdir_done:
        sub     17,kconst_15_15
        popj    17,

; int d6fs_provider_parent_name(vnode_t node, vnode_t *parentp,
;     struct vfs_name *namep)
        .globl  d6fs_provider_parent_name
d6fs_provider_parent_name:
        jumpe   2,kret_neg1
        jumpe   3,kret_neg1
        add     17,kconst_15_15            ; di[8] + node/parentp/namep/slot/parent
        movem   1,-4(17)
        movem   2,-3(17)
        movem   3,-2(17)
        movei   2,(17)                   ; parent scratch
        pushj   17,d6fs_provider_parent
        jumpn   1,d6fs_provider_parent_name_fail
        hrrz    4,(17)
        hrrz    5,-4(17)
        camn    4,5                      ; root/self has no parent name
        jrst    d6fs_provider_parent_name_fail
        setzm   -1(17)                   ; slot
d6fs_provider_parent_name_loop:
        move    1,(17)
        move    2,-1(17)
        movei   3,-014(17)               ; struct d6fs_dirent_info
        pushj   17,d6fs_provider_dirent
        jumple  1,d6fs_provider_parent_name_fail
        move    4,-5(17)                 ; di.child_fcb
        hrrz    5,-4(17)                 ; VFS_INDEX(node)
        came    4,5
        jrst    d6fs_provider_parent_name_next
        movei   1,-014(17)               ; di.name
        move    2,-2(17)                 ; namep
        pushj   17,vfs_name_from_words
        move    1,(17)
        move    2,-3(17)
        movem   1,(2)
        setz    1,
        jrst    d6fs_provider_parent_name_done
d6fs_provider_parent_name_next:
        aos     -1(17)
        jrst    d6fs_provider_parent_name_loop
d6fs_provider_parent_name_fail:
        seto    1,
d6fs_provider_parent_name_done:
        sub     17,kconst_15_15
        popj    17,

        .text
        .globl  file_check_root
        .globl  native_sys_map_span_v20261210_7
        .globl  native_sys_lookup_user_path
        .globl  vm_user_mapping_release
        .globl  fs_provider_reg_call
        .globl  vfs_namespace_root
        .globl  vfs_readonly
        .globl  vfs_stat
; Read a logical block of the mounted root D6FS through the existing
; BLOCKSET mapper. This is intentionally read-only: metadata repair needs
; a separate exclusive, checked transition and cannot use this syscall.
; AC2=logical block, AC3=user destination (128 words).
        .globl  d6fs_sys_rawread_v20261210_16
d6fs_sys_rawread_v20261210_16:
        pushj   17,file_check_root      ; raw metadata is privileged
        jumpn   1,kret_neg1
        move    5,vfs_namespace_root
        jumpe   5,kret_neg1
        ldb     4,[POINT 6,5,5]         ; vnode provider
        caie    4,6                     ; D6FS only
        jrst    kret_neg1
        move    1,5
        push    17,2                    ; save logical address
        push    17,3                    ; preserve user buffer across VFS query
        pushj   17,vfs_readonly
        jumpe   1,native_sys_d6fs_read_unmapped ; reject mounted RW data
        move    1,(17)                  ; user buffer
        movei   5,0200
        pushj   17,native_sys_map_span_v20261210_7
        jumpe   1,native_sys_d6fs_read_unmapped
        move    3,1                     ; mapped user destination
        move    2,-1(17)                ; logical D6FS block
        move    1,vfs_namespace_root
        movei   6,026                   ; D6FS private raw RO read
        movei   7,6                     ; D6FS provider
        pushj   17,fs_provider_reg_call
native_sys_d6fs_read_done:
        sub     17,kconst_2_2
        jrst    vm_user_mapping_release
native_sys_d6fs_read_unmapped:
        sub     17,kconst_2_2
        jrst    kret_neg1

; D6FS-only userspace mount handoff. AC2=user handoff, AC3=target
; pathname, AC4=flags. Validate the target before taking the provider
; lease. The fixed span helper owns mapping failure/release semantics.
        .globl  d6fs_sys_mount_v20261210_16
d6fs_sys_mount_v20261210_16:
        pushj   17,file_check_root      ; preserves AC2..4
        jumpn   1,kret_neg1
        push    17,2                    ; user handoff
        push    17,4                    ; flags
        move    1,3
        pushj   17,native_sys_lookup_user_path
        jumpe   1,d6fs_sys_mount_path_bad_v20261210_16
        push    17,1                    ; exact target vnode
        add     17,kconst_7_7            ; seven-word stat
        movei   2,-6(17)
        pushj   17,vfs_stat
        move    0,-6(17)
        sub     17,kconst_7_7
        jumpn   1,d6fs_sys_mount_bad_v20261210_16
        caie    0,1                    ; VFS_TYPE_DIR
        jrst    d6fs_sys_mount_bad_v20261210_16
        move    1,-2(17)
        movei   5,016                  ; D6FS_MOUNT_WORDS
        pushj   17,native_sys_map_span_v20261210_7
        jumpe   1,d6fs_sys_mount_bad_v20261210_16
        move    2,(17)
        move    3,-1(17)
        movei   7,6                    ; D6FS_PROVIDER
        movei   6,022                  ; FS_MRES_OP_MOUNT_UNIT
        push    17,0                   ; returned root scratch
        movei   4,(17)
        pushj   17,fs_provider_reg_call
        sub     17,kconst_1_1
        pushj   17,vm_user_mapping_release
        sub     17,kconst_3_3
        popj    17,
d6fs_sys_mount_bad_v20261210_16:
        pop     17,0
d6fs_sys_mount_path_bad_v20261210_16:
        sub     17,kconst_2_2
        jrst    kret_neg1
