; dtfs_runtime.s -- DTFS runtime and boot-patched DTC veneers.
        .text

	.globl kret_neg2
        .globl  fs_mres_vector_dispatch
        .globl  dtfs_mres_dispatch
        .globl  dtfs_lookup
        .globl  dtfs_readdir
        .globl  dtfs_stat
        .globl  dtfs_parent
        .globl  dtfs_create
        .globl  dtfs_unlink
        .globl  proc_swap_backing_busy
        .globl  dtfs_rename
        .globl  dtfs_truncate
        .globl  dtfs_chmod
        .globl  dtfs_read_words
        .globl  dtfs_write_words
        .globl  dtfs_sync
        .globl  dtfs_mount_unit
        .globl  vfs_dtfs_owner_admit
        .globl  dtfs_intent_mount_seal

; Route private DTFS operations and admitted vnode requests to the register
; dispatch vector.
dtfs_mres_dispatch:
dtfs_mres_reg_dispatch:
        cain    6,026                   ; DTFS private DISCARD_DRAIN
        jrst    dtfs_discard_drain
        ; Only the resident VFS final-unmount path requests this private
        ; operation. It MUST bypass generic vnode admission because
        ; successful v1562 quiescence intentionally denies ordinary
        ; provider operations. The seal leaf independently authenticates
        ; the exact published owner, RW policy, armed V2 and held bit.
        cain    6,027                   ; PRIVATE_SEAL_CLEAN
        jrst    dtfs_intent_mount_seal
        ; v1562: a V2 final-unmount barrier blocks provider operations
        ; which could resume after the first owner check. The internal
        ; SYNC is deliberately permitted while VFS holds this barrier.
        ; MOUNT_UNIT receives a raw physical unit, not a mounted vnode.
        cain    6,022                   ; FS_MRES_OP_MOUNT_UNIT
        jrst    dtfs_mres_dispatch_ready
        cain    6,017                   ; FS_MRES_OP_SYNC
        jrst    dtfs_mres_dispatch_ready
        push    17,1
        pushj   17,vfs_dtfs_owner_admit
        jumpn   1,dtfs_mres_dispatch_refuse
        pop     17,1
dtfs_mres_dispatch_ready:
        cain    6,030                   ; DTFS private DTFS_PURE_MEDIA
        jrst    dtfs_pure_media
        cain    6,025                   ; FS_MRES_OP_SPACE
        jrst    dtfs_space
        move    7,[dtfs_mres_vector]
        jrst    fs_mres_vector_dispatch
dtfs_mres_dispatch_refuse:
        pop     17,1
        jrst    kret_neg1

; Return total/used physical words for the native allocation map.
dtfs_space:
        ; A returned/replaced physical tape must never expose stale cached
        ; allocation figures through FSINFO before identity validation.
        push    17,1
        pushj   17,dtfs_load
        jumpn   1,dtfs_space_failed_revalidate
        pop     17,1
        ldb     4,[POINT 6,1,11]        ; public mount id
        sojl    4,dtfs_space_fail
        caml    4,vfs_mount_limit       ; MM media table is boot-sized
        jrst    dtfs_space_fail
        setz    7,                      ; allocation map base
        movei   4,1                     ; first physical block
        movei   0,01101                 ; native block count
        move    5,0                     ; map entries remaining
        setz    6,                      ; used blocks
dtfs_space_loop:
        move    1,7
        move    2,4
        pushj   17,dtfs_owner
        jumpe   1,dtfs_space_next
        aoj     6,
dtfs_space_next:
        aoj     4,
        sojg    5,dtfs_space_loop
dtfs_space_done:
        move    1,0
        lsh     1,7                     ; 128 words/block
        move    2,6
        lsh     2,7
        popj    17,
dtfs_space_fail:
        seto    1,
        popj    17,
dtfs_space_failed_revalidate:
        pop     17,2
        jrst    dtfs_space_fail

; v1575 trusted-operator poisoned-owner discard drain. The provider
; call serializes with any in-flight DTFS operation before VFS
; makes its FINAL owner/poison/aux recheck. No physical media
; access is allowed here: an independent MOUNT later verifies
; the newly selected reel and refuses DTVOL/DIRTY. The old
; WRITE_UNCERTAIN state is never cleared by this operation.
; AC1=zero-based poisoned DTFS slot; VFS authenticates it.
        .globl  dtfs_discard_drain
dtfs_discard_drain:
        setzm   dtfs_cache_mount
        pushj   17,bcache_invalidate_all
        jrst    kret_zero

        .data
dtfs_mres_vector:
        .word   dtfs_lookup,,dtfs_readdir
        .word   dtfs_stat,,dtfs_parent
        .word   0,,dtfs_create
        .word   kret_neg2,,0
        .word   dtfs_unlink,,dtfs_rename
        .word   dtfs_truncate,,dtfs_chmod
        .word   dtfs_read_words,,dtfs_write_words
        .word   dtfs_sync,,0
        .text

; DTFS is deliberately flat.  Preserve a distinct error through the syscall
; boundary so usr can report that MKDIR is unsupported rather than an
; undifferentiated filesystem failure.

; Compact five-bit allocation-map accessors.  All DTFS map indices are small
; non-negative values, so IDIVI avoids GCC's 72-bit unsigned DIV setup.
        .globl  dtfs_owner
dtfs_owner:
        idivi   2,7                     ; AC2 word index, AC3 remainder
        add     1,2                     ; AC1 map base + word index
        move    2,3
        lsh     2,2
        add     2,3                     ; remainder * 5
        add     1,dtfs_dir              ; dynamic directory-cache base
        move    1,(1)
        lsh     1,-037(2)               ; right by 31 - remainder * 5
        andi    1,037
        popj    17,

        .globl  dtfs_set_owner
; Replace the selected five-bit allocation-map owner field in the directory
; cache.
dtfs_set_owner:
        move    4,3                     ; preserve new owner
        idivi   2,7                     ; AC2 word index, AC3 remainder
        add     1,2
        move    2,3
        lsh     2,2
        add     2,3                     ; remainder * 5
        movei   5,037
        sub     5,2                     ; left shift = 31 - remainder * 5
        movei   3,037
        lsh     3,0(5)
        add     1,dtfs_dir              ; dynamic directory-cache base
        andca   3,(1)
        lsh     4,0(5)
        ior     3,4
        movem   3,(1)
        popj    17,

; Compact native-directory field mutations shared by create/unlink/resize.
; All use only caller-scratch AC1..AC5 and the dynamic dtfs_dir base.
        .globl  dtfs_clear_slot
dtfs_clear_slot:
        move    2,1
        lsh     2,1
        addi    2,0123                  ; DTFS_NAME_BASE
        add     2,dtfs_dir
        setzm   (2)
        setzm   1(2)
        move    2,1
        add     2,dtfs_dir
        movni   3,2                     ; all ones except low bit
        andm    3,(2)                   ; executable bit
        andm    3,026(2)                ; high count bit at 22+slot
        popj    17,

        .globl  dtfs_set_last_words
; Store the seven-bit final-block word count across the two native
; directory fields.
dtfs_set_last_words:
        move    5,2                     ; preserve count bit 6
        lsh     5,-6
        andi    5,1
        move    3,1
        lsh     3,1
        addi    3,0124                  ; second name word
        add     3,dtfs_dir
        move    4,(3)
        trz     4,077
        andi    2,077
        ior     4,2
        movem   4,(3)
        move    3,1
        add     3,dtfs_dir
        move    4,026(3)
        trz     4,1
        ior     4,5
        movem   4,026(3)
        popj    17,

        .globl  dtfs_set_exec
; Replace the directory slot's executable bit using a caller-supplied zero
; or one.
dtfs_set_exec:
        move    3,1
        add     3,dtfs_dir
        move    4,(3)
        trz     4,1
        ior     4,2                     ; callers pass exactly 0/1
        movem   4,(3)
        popj    17,

dtfs_restore4:
        pop     17,013
dtfs_restore3:
        pop     17,012
dtfs_restore2:
        pop     17,011
dtfs_restore1:
        pop     17,010
        popj    17,

; Compact vnode predicates.  The vnode encoding is provider:6, kind/mount:12,
; index:18.  Mask provider plus local kind in one operation; mount-id and file
; index remain independent tests.

        .globl  dtfs_is_root
dtfs_is_root:
        move    2,1
        and     2,[770077000000]
        came    2,[050001000000]       ; DTFS provider, root local kind
        jrst    kret_zero
        move    2,1
        and     2,[007700000000]       ; non-zero mount id required
        jumpe   2,kret_zero
        jrst    kret_one

        .globl  dtfs_is_file
; Test DTFS file vnode kind, nonzero mount ID and native slot range.
dtfs_is_file:
        move    2,1
        and     2,[770077000000]
        came    2,[050002000000]       ; DTFS provider, file local kind
        jrst    kret_zero
        move    2,1
        and     2,[007700000000]
        jumpe   2,kret_zero
        move    2,1
        andi    2,0777777
        cail    2,026                  ; 22 native file slots
        jrst    kret_zero
        jrst    kret_one

; Flat DTFS parent and sync operations need only vnode classification.  The
; local predicates touch AC1/AC2 only, so AC4/AC5 can retain the original
; arguments without a compiler-generated stack frame.
        .globl  dtfs_parent
dtfs_parent:
        move    4,1                     ; original file vnode
        move    5,2                     ; vnode_t *parentp
        jumpe   5,kret_neg1
        pushj   17,dtfs_is_file
        jumpe   1,kret_neg1
        movsi   4,050001                 ; provider 5, local ROOT kind
        movem   4,(5)
        jrst    kret_zero
        .globl  dtfs_sync
; Validate root or file vnode class and revalidate the mounted medium
; through dtfs_load.
dtfs_sync:
        move    4,1
        pushj   17,dtfs_is_root
        jumpn   1,dtfs_sync_ok
        move    1,4
        pushj   17,dtfs_is_file
        jumpe   1,kret_neg1
dtfs_sync_ok:
        ; Read-only/clean sync still cannot claim success for an unverified
        ; or write-uncertain volume. This also protects VFS unmount ordering.
        move    1,4
        jrst    dtfs_load
; Shared clean DTC block-cache veneers.  The key identifies the physical
; UNIT/BLOCK, so native DTFS and
; TSFS can reuse the same clean copy.  MINIT patches the raw JRST slots below.
        .globl  dtfs_dtc_read
        .globl  bcache_fetch
        .globl  bcache_store
        .globl  bcache_reclaim
        .globl  bcache_invalidate_all
dtfs_dtc_read:
        move    4,2                     ; physical block fits RH
        hrl     4,1                     ; DTC key is UNIT,,BLOCK
        push    17,4
        push    17,3
        move    1,4
        move    2,3
        pushj   17,bcache_fetch
        jumpn   1,dtfs_dtc_read_hit
        hlrz    1,-1(17)                ; recover DTC unit
        hrrz    2,-1(17)                ; physical block
        move    3,(17)                  ; caller buffer
        pushj   17,dtfs_dtc_read_jump
        jumpn   1,dtfs_dtc_read_failed
        move    1,-1(17)                ; successful miss becomes clean hit
        move    2,(17)
        pushj   17,bcache_store
dtfs_dtc_read_hit:
        setz    1,
dtfs_dtc_read_done:
        sub     17,kconst_2_2
        popj    17,
dtfs_dtc_read_failed:
        ; Failed physical reads are not a media-change verdict, but the
        ; shared directory and clean block tags must not survive an
        ; unverified read.  A later access must reach real DTC I/O again.
        ; This preserves the original error in AC1; the cache leaf uses AC4.
        setzm   dtfs_cache_mount
        pushj   17,bcache_invalidate_all
        ; Mark every DTFS mount on the actual failed physical UNIT.  A later
        ; unrelated mount/cache reload must not erase the recovery barrier.
        push    17,1
        hlrz    1,-2(17)               ; saved UNIT,,BLOCK key
        movei   2,0200000              ; READ_SUSPECT in media RH
        pushj   17,dtfs_mark_unit_suspect
        pop     17,1                   ; preserve physical error exactly
        jrst    dtfs_dtc_read_done

        .globl  dtfs_dtc_read_jump
; MINIT-patched raw DTC block read target.
dtfs_dtc_read_jump:
        jrst    0

        .globl  dtfs_dtc_write
; Require the mounted write-intent gate, invalidate clean cache entries and
; mark the physical unit uncertain on write failure.
dtfs_dtc_write:
        ; v1572 operator-trust contract: the operator keeps the SAME reel
        ; physically installed for the entire live writable mount. The
        ; v1555 unconditional V2 read-only veto is no longer needed.
        ; The v1561 exclusive mounted owner/RO check and v1551 physical
        ; first-write DIRTY barrier still precede EVERY DATA/DIR write.
        push    17,1
        ; AC2=block and AC3=buffer are live across the entire physical
        ; marker/lease operation. Save both on the private process stack:
        ; the v1552 MM allocator and controller reads may sleep/clobber ACs.
        push    17,2
        push    17,3
        move    1,-2(17)               ; original physical unit
        pushj   17,dtfs_intent_mount_gate
        jumpn   1,dtfs_dtc_write_intent_refuse
        pop     17,3
        pop     17,2
        move    1,(17)
        ; Invalidate without MM release: reclaim can refuse and can clobber
        ; the raw DTC unit/block/buffer ABI in AC1..AC3.  A successful
        ; physical write must never leave an older clean cache hit behind.
        pushj   17,bcache_invalidate_all
        pushj   17,dtfs_dtc_write_jump
        jumpe   1,dtfs_dtc_write_done
        ; A failed write may have changed part of the physical medium.
        ; Discard the shared directory identity instead of reusing it as
        ; if the metadata commit had succeeded.  Do not free the mount.
        setzm   dtfs_cache_mount
        push    17,1                   ; exact failed raw return status
        move    1,-1(17)               ; saved unit from write entry
        movei   2,0400000              ; WRITE_UNCERTAIN in media RH
        pushj   17,dtfs_mark_unit_suspect
        pop     17,1
dtfs_dtc_write_done:
        pop     17,4
        popj    17,
dtfs_dtc_write_intent_refuse:
        pop     17,3                   ; no DATA/DIR raw transfer
        pop     17,2
dtfs_dtc_write_refuse:
        pop     17,4                   ; release saved unit, no raw I/O
        jrst    kret_neg1

        .globl  dtfs_dtc_write_jump
; MINIT-patched raw DTC block write target.
dtfs_dtc_write_jump:
        jrst    0

; AC1=physical DTC unit, AC2=exact READ_SUSPECT or WRITE_UNCERTAIN bit.
; Scan the boot-published MM mount slab, not stale unit fields left behind
; by VFS unmount.  Root vnodes identify DTFS independently of media tags.
; No new state words, no guessed error-count threshold or lost-root HALT.
; Caller retains its original error on the stack; AC3..AC7 are scratch.
        .globl  dtfs_mark_unit_suspect
        .globl  vfs_mount_root_base
        .globl  vfs_mount_limit
        .globl  dtfs_media_base
dtfs_mark_unit_suspect:
        move    3,vfs_mount_root_base
        jumpe   3,dtfs_mark_unit_done
        move    6,dtfs_media_base
        jumpe   6,dtfs_mark_unit_done
        move    7,vfs_mount_limit
        jumple  7,dtfs_mark_unit_done
dtfs_mark_unit_next:
        move    4,(3)
        lsh     4,-036                 ; root vnode provider
        caie    4,5                    ; DTFS only
        jrst    dtfs_mark_unit_skip
        move    5,(6)
        andi    5,7
        came    5,1
        jrst    dtfs_mark_unit_skip
        iorm    2,(6)                  ; preserve owner/unit/transaction flags
dtfs_mark_unit_skip:
        aoj     3,
        aoj     6,
        sojg    7,dtfs_mark_unit_next
dtfs_mark_unit_done:
        popj    17,


; Compact provider lookup.  Preserve the three live arguments and one slot
; word with PUSH/POP rather than GCC's frame plus callee-save spill block.
        .globl  dtfs_load
        .globl  dtfs_commit
        .globl  dtfs_set_exec
        .globl  dtfs_native_scan_slot
; int dtfs_native_scan_slot(const struct vfs_name *name, unsigned int *slotp)
; Native names occupy two words; unused slots have a zero first word.
; Inline the VFS name-range check because DTFS's 11-character limit is stricter.
dtfs_native_scan_slot:
        jumpe   1,dtfs_native_scan_begin
        move    4,(1)
        jumple  4,kret_neg2
        caile   4,013                    ; DTFS_NAME_MAX_CHARS = 11
        jrst    kret_neg2
        skipe   3(1)
        jrst    kret_neg2
        skipe   4(1)
        jrst    kret_neg2
dtfs_native_scan_begin:
        setz    3,                       ; slot
        move    7,dtfs_dir
        addi    7,0123                   ; DTFS_NAME_BASE
dtfs_native_scan_loop:
        jumpe   1,dtfs_native_scan_empty
        move    5,(7)
        came    5,1(1)
        jrst    dtfs_native_scan_next
        move    5,1(7)
        andcmi  5,077                    ; ignore native tail-count bits
        move    6,2(1)
        andcmi  6,077
        came    5,6
        jrst    dtfs_native_scan_next
        jrst    dtfs_native_scan_match
dtfs_native_scan_empty:
        skipn   (7)
        jrst    dtfs_native_scan_match
dtfs_native_scan_next:
        addi    7,2
        addi    3,1
        caige   3,026                    ; DTFS_FILE_SLOTS = 22
        jrst    dtfs_native_scan_loop
        jrst    kret_neg1
dtfs_native_scan_match:
        jumpe   2,kret_zero
        movem   3,(2)
        jrst    kret_zero

        .globl  kret_zero
        .globl  kret_neg1

        .globl  dtfs_mount_unit
        .globl  vfs_mount_prevalidated
        .globl  vfs_current_owner
; int dtfs_mount_unit(unit, target, flags, rootp)
; Cold mount-control path.  AC10=media, AC11=target, AC12=flags/mount id,
; AC13=rootp.  One stack local holds the prevalidated mounted root vnode.
dtfs_mount_unit:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        move    010,1                   ; unit, later packed media
        move    011,2                   ; target vnode
        move    012,3                   ; flags
        move    013,4                   ; rootp

        ; Unsigned unit <= 7, non-null output, and only RO/type flag bits.
        move    1,010
        tlc     1,0400000
        camg    1,[0400000000007]
        skipn   013
        jrst    dtfs_mount_unit_fail
        move    1,012
        and     1,[-032]
        jumpn   1,dtfs_mount_unit_fail

        ; Reject every type except native DTFS.
        move    1,012
        andi    1,030
        caie    1,010                   ; SYS_DTFS_TYPE_NATIVE
        jrst    dtfs_mount_unit_fail
        ; V1519: the short-lived userspace probe is not a trust boundary.
        ; A direct MOUNT_UNIT caller can bypass it, and the medium can be
        ; changed after the probe.  Verify native directory invariants from
        ; a FRESH PHYSICAL read before publishing a VFS mount slot.  An
        ; ordinary BCACHE hit is not proof of the current tape contents.
        ; These are format checks, NOT unique-volume identity: two distinct
        ; native tapes can both pass them.  Replacement of an OPEN mount
        ; still requires a separate checked media-identity protocol.
        pushj   17,bcache_invalidate_all
        setzm   dtfs_cache_mount
        ; v1558: physical DTC success does not necessarily prove 128
        ; words transferred. Wipe the shared workspace before admission
        ; of BOTH the directory and independently checked RBN0.
        ; The native directory must contain nonzero structural metadata;
        ; clearing stale words makes false-successful short reads invalid.
        pushj   17,dtfs_workspace_clear
        move    1,010
        andi    1,7                     ; physical DTC unit
        movei   2,0144                  ; native directory block
        movei   3,fs_block_workspace
        pushj   17,dtfs_dtc_read_jump  ; bypass all old clean tags
        jumpn   1,dtfs_mount_unit_fail
        move    1,fs_block_workspace+0177
        came    1,[0446446630000]      ; native directory magic
        jrst    dtfs_mount_unit_fail
        move    1,fs_block_workspace
        lsh     1,-037                  ; owner of physical block zero
        caie    1,036                   ; reserved
        jrst    dtfs_mount_unit_fail
        ; The native owner map stores physical RBN 0144 at dir[14]
        ; (C decimal index 14 = PDP-6 assembly octal offset 016).
        ; Octal +014 would inspect word 12 and reject a valid MKDTFS tape.
        move    1,fs_block_workspace+016
        lsh     1,-025                  ; owner of physical block 0144
        andi    1,037
        caie    1,036                   ; directory is reserved
        jrst    dtfs_mount_unit_fail
        move    1,fs_block_workspace+0122
        and     1,[0177776]            ; 3 final five-bit owner tags
        came    1,[0167572]            ; each must be 035 (native tag)
        jrst    dtfs_mount_unit_fail

        ; Read mandatory physical volume record, never a cache hit.
        pushj   17,dtfs_workspace_poison
        move    1,010
        andi    1,7
        setz    2,                      ; native identity RBN 0
        movei   3,fs_block_workspace
        pushj   17,dtfs_dtc_read_jump
        jumpn   1,dtfs_mount_unit_fail
        movei   1,fs_block_workspace
        pushj   17,dtfs_intent_validate
        jumpn   1,dtfs_mount_unit_fail
        move    1,010
        andi    1,7
        pushj   17,dtfs_durable_mount_exclusive
        jumpn   1,dtfs_mount_unit_fail
        iori    010,0100000              ; admitted durable record
        push    17,fs_block_workspace+1 ; preserve ID across VFS call
        push    17,[0]                  ; root local
        movei   1,(17)                  ; sixth argument: &root
        push    17,1
        move    1,012
        andi    1,1                     ; fifth argument: read-only bit
        push    17,1
        move    1,011
        movei   2,5                     ; DTFS_PROVIDER
        movei   3,1                     ; DTFS_KIND_ROOT
        setz    4,                      ; index 0
        pushj   17,vfs_mount_prevalidated
        sub     17,kconst_2_2
        jumpn   1,dtfs_mount_unit_fail_local

        hlrz    012,(17)
        lsh     012,-6
        andi    012,077                 ; mount id
        pushj   17,vfs_current_owner
        lsh     1,022                   ; owner18 into LH
        move    2,010
        ior     2,1                     ; media | owner18
        move    1,012
        pushj   17,dtfs_patch_media
        ; Reuse the per-slot TSFS shape word for the DTFS identity.
        move    3,012
        subi    3,1
        move    2,tsfs_file_shape_base
        add     2,3
        move    1,-1(17)
        movem   1,(2)
        setzm   dtfs_cache_mount
        move    1,(17)
        movem   1,(013)
        setz    1,
        jrst    dtfs_mount_unit_done_local

dtfs_mount_unit_fail_local:
        seto    1,
dtfs_mount_unit_done_local:
        sub     17,kconst_2_2          ; root local and volume ID
        jrst    dtfs_restore4
dtfs_mount_unit_fail:
        seto    1,
        jrst    dtfs_restore4

; Initialize the complete physical transfer workspace before admission.
; Poison RBN0 so omitted padding cannot pass the mandatory record check.
; Directory admission uses zero fill; its structural header is nonzero.
; Scratch AC4..AC6, preserves mount arguments and saved identity.
dtfs_workspace_clear:
        setz    6,
        jrst    dtfs_workspace_fill
dtfs_workspace_poison:
        seto    6,
dtfs_workspace_fill:
        movei   4,fs_block_workspace
        movei   5,0200                 ; 128 PDP-6 data words
dtfs_workspace_clear_loop:
        movem   6,(4)
        aoj     4,
        sojg    5,dtfs_workspace_clear_loop
        popj    17,

; Load a validated root directory and resolve a native name to a file slot
; vnode.
dtfs_lookup:
        push    17,010
        push    17,011
        push    17,012
        push    17,[0]
        move    010,1                   ; dir
        move    011,2                   ; name
        move    012,3                   ; nodep
        pushj   17,dtfs_is_root
        jumpe   1,dtfs_lookup_fail
        jumpe   012,dtfs_lookup_fail
        move    1,010
        pushj   17,dtfs_load
        jumpn   1,dtfs_lookup_fail
        move    1,011
        movei   2,(17)
        pushj   17,dtfs_native_scan_slot
        jumpn   1,dtfs_lookup_fail
        hrrz    010,(17)                ; slot index
        tlo     010,050002              ; provider 5, local FILE kind
        movem   010,(012)
        setz    1,
        jrst    dtfs_lookup_return

dtfs_lookup_fail:
        seto    1,
dtfs_lookup_return:
        pop     17,0                    ; slot scratch
        pop     17,012
        jrst    dtfs_restore2

        .globl  dtfs_create
        .globl  fs_zero_block_workspace
        .globl  fs_block_workspace
; int dtfs_create(dir, name, mode, nodep)
; Transactional native metadata creation. Stack local holds selected slot.
dtfs_create:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        push    17,014
        push    17,015
        push    17,[0]
        move    010,1                   ; dir
        move    011,2                   ; name
        move    012,3                   ; mode
        move    013,4                   ; nodep

        pushj   17,dtfs_is_root
        jumpe   1,dtfs_create_fail
        skipn   013
        jrst    dtfs_create_fail
        move    1,010
        pushj   17,dtfs_load
        jumpn   1,dtfs_create_fail
        move    1,010
        move    2,011
        setz    3,
        pushj   17,dtfs_scan_slot
        aoje    1,dtfs_create_find_slot ; exactly -1 means name absent
        jrst    dtfs_create_fail

dtfs_create_find_slot:
        setz    015,
        move    1,010
        setz    2,
        movei   3,(17)
        pushj   17,dtfs_scan_slot
        jumpn   1,dtfs_create_fail
        move    014,(17)                ; free directory slot

        jrst    dtfs_create_native



dtfs_create_native:
        move    1,014
        move    2,011
        pushj   17,dtfs_set_name
        move    1,014
        setz    2,
        pushj   17,dtfs_set_last_words
        move    1,014
        move    2,012
        andi    2,0111
        jumpe   2,dtfs_create_native_exec
        movei   2,1
dtfs_create_native_exec:
        pushj   17,dtfs_set_exec
        move    1,010
        pushj   17,dtfs_commit
        jumpe   1,dtfs_create_success
        move    1,014
        pushj   17,dtfs_clear_slot
        jrst    dtfs_create_fail

dtfs_create_success:
        move    2,014
        tlo     2,050002                ; provider-local DTFS FILE vnode
        movem   2,(013)
        setz    1,
        jrst    dtfs_create_done
dtfs_create_fail:
        seto    1,
dtfs_create_done:
        sub     17,kconst_1_1
        pop     17,015
        pop     17,014
        jrst    dtfs_restore4

        .globl  dtfs_unlink
; int dtfs_unlink(dir, name)
; AC10=dir, AC11=name, AC12=slot, AC14=file vnode.
dtfs_unlink:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        push    17,014
        push    17,015
        add     17,kconst_2_2
        move    010,1
        move    011,2

        pushj   17,dtfs_is_root
        jumpe   1,dtfs_unlink_fail
        move    1,010
        pushj   17,dtfs_load
        jumpn   1,dtfs_unlink_fail
        move    1,010
        move    2,011
        movei   3,-1(17)               ; slot local
        pushj   17,dtfs_scan_slot
        jumpn   1,dtfs_unlink_fail
        move    012,-1(17)

        setz    013,

        ; Convert mounted ROOT vnode to FILE while preserving provider/mount.
        move    014,010
        tlc     014,000003              ; ROOT(1) XOR 3 = FILE(2)
        hrr     014,012
        move    1,014
        pushj   17,proc_swap_backing_busy
        jumpn   1,dtfs_unlink_fail

        jrst    dtfs_unlink_regular


dtfs_unlink_regular:
        move    1,014
        setz    2,
        pushj   17,dtfs_resize
        jumpn   1,dtfs_unlink_fail
        move    1,012
        pushj   17,dtfs_clear_slot
        jrst    dtfs_unlink_commit

dtfs_unlink_commit:
        move    1,010
        pushj   17,dtfs_commit
        jrst    dtfs_unlink_done
dtfs_unlink_success:
        setz    1,
        jrst    dtfs_unlink_done
dtfs_unlink_fail:
        seto    1,
dtfs_unlink_done:
        sub     17,kconst_2_2
        pop     17,015
        pop     17,014
        jrst    dtfs_restore4

        .globl  dtfs_rename
; int dtfs_rename(olddir, oldname, newdir, newname)
; Cold metadata path.  Four callee-saved ACs retain the arguments and one
; stack word retains the source slot while helper calls use caller-scratch ACs.
dtfs_rename:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        push    17,[0]                  ; source slot
        move    010,1                   ; olddir
        move    011,2                   ; oldname
        move    012,3                   ; newdir
        move    013,4                   ; newname

        pushj   17,dtfs_is_root
        jumpe   1,dtfs_rename_fail
        move    1,012
        pushj   17,dtfs_is_root
        jumpe   1,dtfs_rename_fail
        move    1,010
        xor     1,012
        and     1,[007700000000]        ; mount ids must match
        jumpn   1,dtfs_rename_fail
        move    1,010
        pushj   17,dtfs_load
        jumpn   1,dtfs_rename_fail

        move    1,010
        move    2,011
        movei   3,(17)
        pushj   17,dtfs_scan_slot
        jumpn   1,dtfs_rename_fail
        move    1,010
        move    2,013
        setz    3,
        pushj   17,dtfs_scan_slot
        aoje    1,dtfs_rename_name      ; exactly -1 means destination absent
        jrst    dtfs_rename_fail

dtfs_rename_name:

dtfs_rename_native:
        move    1,(17)
        move    2,013
        pushj   17,dtfs_set_name

dtfs_rename_commit:
        move    1,010
        pushj   17,dtfs_commit
        jrst    dtfs_rename_done
dtfs_rename_fail:
        seto    1,
dtfs_rename_done:
        sub     17,kconst_1_1
        jrst    dtfs_restore4

; Update the executable bit of a valid file and commit its directory;
; reject private attribute commands.
dtfs_chmod:
        push    17,010
        push    17,011
        move    010,1
        move    011,2
        caile   011,07777                 ; reject CHOWN/UTIME private commands
        jrst    dtfs_chmod_fail
        pushj   17,dtfs_is_file
        jumpe   1,dtfs_chmod_fail
        move    1,010
        pushj   17,dtfs_load
        jumpn   1,dtfs_chmod_fail
        hrrz    1,010
        move    2,011
        andi    2,0111
        jumpe   2,dtfs_chmod_have_exec
        movei   2,1
dtfs_chmod_have_exec:
        pushj   17,dtfs_set_exec
        move    1,010
        pop     17,011
        pop     17,010
        jrst    dtfs_commit

dtfs_chmod_fail:
        pop     17,011
        pop     17,010
        jrst    kret_neg1

; Packed media contains unit and transaction flags in RH; LH stores
; the mount owner used by VFS stat/access policy.
        .globl  dtfs_stat_owner
dtfs_stat_owner:
        ldb     3,[POINT 6,1,11]
        subi    3,1
        move    4,3
        add     4,dtfs_media_base
        hlrz    4,(4)
        move    3,4
        lsh     3,-011
        andi    3,0777
        movem   3,4(2)
        andi    4,0777
        movem   4,5(2)
        popj    17,

        .globl  dtfs_scan_slot
; Adapt the caller's AC2/AC3 name and slot pointer to the native directory
; scan ABI.
dtfs_scan_slot:
        move    1,2
        move    2,3
        jrst    dtfs_native_scan_slot

        .globl  dtfs_patch_media
; Replace the selected mount media word and request block-cache reclaim.
dtfs_patch_media:
        move    3,1
        subi    3,1
        add     3,dtfs_media_base
        movem   2,(3)
        pushj   17,bcache_reclaim
        popj    17,

        .globl  dtfs_cache_mount
        .globl  dtfs_media_base

; Revalidate media identity before using or loading the shared directory
; cache.
dtfs_load:
        push    17,010
        ldb     010,[POINT 6,1,11]
        move    1,010
        pushj   17,dtfs_identity_revalidate
        jumpn   1,dtfs_load_native_fail
        move    4,dtfs_cache_mount
        camn    4,010
        jrst    dtfs_load_native_ok
        move    1,010
        subi    1,1
        add     1,dtfs_media_base
        move    1,(1)
        andi    1,7
        movei   2,0144
        move    3,dtfs_dir
        pushj   17,dtfs_dtc_read
        jumpn   1,dtfs_load_native_fail
        movem   010,dtfs_cache_mount
dtfs_load_native_ok:
        pop     17,010
        jrst    kret_zero
dtfs_load_native_fail:
        pop     17,010
        jrst    kret_neg1


; PURE reconstruction: serialized DTFS provider, ordinary vnode admission
; already checked. Require fresh physical proof of the saved volume ID.
; Never clear poison on absent or inconsistent identity metadata.
        .globl dtfs_pure_media
dtfs_pure_media:
        ldb     1,[POINT 6,1,11]        ; public mount ID
        sojl    1,kret_neg1
        caml    1,vfs_mount_limit
        jrst    kret_neg1
        skipn   2,dtfs_media_base
        jrst    kret_neg1
        add     2,1
        move    3,(2)
        trne    3,0420000               ; write uncertain or quiescing
        jrst    kret_neg1
        skipn   4,tsfs_file_shape_base
        jrst    kret_neg1
        add     4,1
        skipn   (4)
        jrst    kret_neg1
        ; Publish the existing recovery barrier before issuing I/O.
        ; The physical verifier retires it ONLY on an exact ID match.
        movei   3,0200000
        iorm    3,(2)
        setzm   dtfs_cache_mount
        pushj   17,bcache_invalidate_all ; no stale directory/payload reuse
        addi    1,1
        jrst    dtfs_identity_revalidate

; AC1=public DTFS mount ID. A read fault in a mounted physical unit
; marks that mount in an unused bit of its existing media word. On its
; next operation, read RBN0 PHYSICALLY before allowing any cached vnode,
; clean BCACHE, directory or FILE reuse. A complete DTVOL record
; matching the original ID and transaction state may clear READ_SUSPECT.
; A write failure may have partially changed directory/data: preserve
; WRITE_UNCERTAIN and refuse all old operations, even on an ID match,
; until an explicit checked recovery path is implemented. Neither
; condition is evidence that a critical root medium vanished.
dtfs_identity_revalidate:
        sojl    1,dtfs_identity_revalidate_fail
        caml    1,vfs_mount_limit
        jrst    dtfs_identity_revalidate_fail
        move    6,1                     ; zero-based mount slot
        add     1,dtfs_media_base
        move    5,(1)
        trne    5,0400000              ; WRITE_UNCERTAIN
        jrst    dtfs_identity_revalidate_fail
        trnn    5,0200000              ; READ_SUSPECT
        jrst    kret_zero
        ; BCACHE slot 0 IS fs_block_workspace. A raw RBN0 read overwrites
        ; that storage without going through bcache_fetch's tag tracking.
        ; Invalidate the workspace tag first: otherwise a later TSFS
        ; metadata lookup can hit a stale tag and interpret the freshly
        ; read DTVOL record as a cached TSFS file record. Slot 1 remains
        ; a valid independent clean copy; no global cache flush needed.
        pushj   17,bcache_workspace_invalidate
        ; v1556: clear stale words before I/O. A short transfer reporting
        ; success must not reuse an earlier complete RBN0 from BCACHE.
        ; Raw DTC may clobber AC4..AC7; retain BOTH the original media
        ; word and slot on the process stack across the sleeping read.
        push    17,6
        push    17,5
        movei   4,fs_block_workspace
        movei   7,0200
dtfs_revalidate_clear:
        setzm   (4)
        aoj     4,
        sojg    7,dtfs_revalidate_clear
        move    1,(17)
        andi    1,7                     ; physical DTC selector
        setz    2,                      ; reserved native RBN0
        movei   3,fs_block_workspace
        pushj   17,dtfs_dtc_read_jump  ; no stale BCACHE hit
        jumpn   1,dtfs_identity_revalidate_pop_fail
        movei   1,fs_block_workspace
        pushj   17,dtfs_intent_validate
        ; v1572: the original mounted V2 can be RO/CLEAN, RW/CLEAN
        ; (before first write), or RW/DIRTY (after verified first arm).
        ; Do not clear an observed read fault for any inconsistent
        ; physical state, even if the volume ID matches.
        move    5,(17)                  ; original mounted media
        trne    5,0040000              ; successful first-write arm?
        jrst    dtfs_revalidate_armed
        jumpn   1,dtfs_identity_revalidate_pop_fail
        jrst    dtfs_revalidate_valid
dtfs_revalidate_armed:
        caie    1,1                     ; physical WRITE_INTENT required
        jrst    dtfs_identity_revalidate_pop_fail
        jrst    dtfs_revalidate_valid
dtfs_revalidate_valid:
        pop     17,5                    ; original mount media word
        pop     17,6
        move    4,tsfs_file_shape_base
        jumpe   4,dtfs_identity_revalidate_fail
        add     4,6
        move    4,(4)
        jumpe   4,dtfs_identity_revalidate_fail
        came    4,fs_block_workspace+1
        jrst    dtfs_identity_revalidate_fail
        move    4,dtfs_media_base
        add     4,6
        move    3,(4)
        came    3,5                     ; mount changed during sleeping I/O
        jrst    dtfs_identity_revalidate_fail
        ; An observed fault may recover ONLY with the original public
        ; root and the original VFS mount policy. Under operator trust,
        ; RW/CLEAN before first arm and RW/DIRTY after first arm are
        ; legitimate. An ARMED RO mount is NEVER legitimate.
        move    1,vfs_mount_root_base
        jumpe   1,dtfs_identity_revalidate_fail
        add     1,6
        move    2,(1)
        ldb     3,[POINT 6,2,5]
        caie    3,5                     ; exact DTFS provider
        jrst    dtfs_identity_revalidate_fail
        ldb     3,[POINT 6,2,11]
        movei   7,1(6)
        came    3,7                     ; original published mount slot
        jrst    dtfs_identity_revalidate_fail
        move    1,vfs_mount_policy
        movn    2,6
        lsh     1,0(2)
        trnn    1,1                     ; writable mount still in effect?
        jrst    dtfs_revalidate_clear_suspect
        trne    5,0040000              ; cannot have ARMED on RO mount
        jrst    dtfs_identity_revalidate_fail
dtfs_revalidate_clear_suspect:
        movei   3,0200000
        andcam  3,(4)                   ; clear ONLY the read-fault marker
        jrst    kret_zero
dtfs_identity_revalidate_pop_fail:
        pop     17,5
        pop     17,6
dtfs_identity_revalidate_fail:
        jrst    kret_neg1


; Native-only compact directory enumeration.
dtfs_readdir:
        push    17,010
        push    17,011
        push    17,012
        move    012,1                   ; dir survives dtfs_is_root
        move    010,2                   ; requested visible entry
        move    011,3                   ; result
        pushj   17,dtfs_is_root
        jumpe   1,dtfs_readdir_native_fail
        jumpe   011,dtfs_readdir_native_fail
        move    1,012
        pushj   17,dtfs_load
        jumpn   1,dtfs_readdir_native_fail
        setzb   4,5                     ; slot, seen
dtfs_readdir_native_loop:
        move    6,4
        lsh     6,1
        addi    6,0123
        add     6,dtfs_dir
        skipn   (6)
        jrst    dtfs_readdir_native_next
        came    5,010
        jrst    dtfs_readdir_native_seen
        move    7,(6)
        movem   7,1(011)
        move    7,1(6)
        andcmi  7,077
        movem   7,2(011)
        setzm   3(011)
        setzm   4(011)
        movei   1,1(011)
        movei   2,013
        pushj   17,vfs_sixbit_name_chars
        movem   1,(011)
        movei   1,2
        movem   1,5(011)
        movei   1,1
        jrst    dtfs_readdir_native_return
dtfs_readdir_native_seen:
        addi    5,1
dtfs_readdir_native_next:
        addi    4,1
        caige   4,026
        jrst    dtfs_readdir_native_loop
        setz    1,
        jrst    dtfs_readdir_native_return
dtfs_readdir_native_fail:
        seto    1,
dtfs_readdir_native_return:
        pop     17,012
        pop     17,011
        pop     17,010
        popj    17,


        .globl  dtfs_find_free_block
; Search the cached allocation map from the preferred block, wrapping at
; the native limit.
dtfs_find_free_block:
        push    17,010
        move    010,2                   ; blockp
        move    6,1                     ; preferred first block
        caig    6,1
        jrst    dtfs_find_free_native_reset
        caig    6,01101
        jrst    dtfs_find_free_native_start
dtfs_find_free_native_reset:
        movei   6,0145                  ; first native data block
dtfs_find_free_native_start:
        setz    7,
dtfs_find_free_native_loop:
        setz    1,
        move    2,6
        pushj   17,dtfs_owner
        jumpe   1,dtfs_find_free_native_found
        addi    6,1
        caile   6,01101
        movei   6,1
dtfs_find_free_native_count:
        addi    7,1
        caige   7,01101
        jrst    dtfs_find_free_native_loop
        pop     17,010
        jrst    kret_neg1
dtfs_find_free_native_found:
        movem   6,(010)
        pop     17,010
        jrst    kret_zero

        .globl  dtfs_block_info
        .globl  dtfs_size_words
; Compute file length from its block count and validated final-block
; payload size.
dtfs_size_words:
        push    17,010
        move    010,2                   ; slot
        setz    3,
        pushj   17,dtfs_block_info
        jumpe   1,dtfs_size_words_native_zero
        move    4,010
        lsh     4,1
        add     4,dtfs_dir
        move    2,0124(4)
        andi    2,077
        move    3,010
        add     3,dtfs_dir
        move    3,026(3)
        trne    3,1
        iori    2,0100
        cail    2,1
        cail    2,0200
        jrst    dtfs_size_words_native_zero
        move    3,1
        lsh     1,7
        sub     1,3
        add     1,2
        subi    1,0177
dtfs_size_words_native_return:
        pop     17,010
        popj    17,
dtfs_size_words_native_zero:
        setz    1,
        jrst    dtfs_size_words_native_return

        .globl  dtfs_set_name
; Replace the two packed name words while preserving the tail-count bits.
dtfs_set_name:
        lsh     1,1
        add     1,dtfs_dir
        move    3,0124(1)
        andi    3,077
        move    4,1(2)
        movem   4,0123(1)
        move    4,2(2)
        dpb     3,[POINT 6,4,35]
        movem   4,0124(1)
        popj    17,

        .text
        .globl  native_sys_map_one
        .globl  native_sys_lookup_user_path
        .globl  vm_user_mapping_release
        .globl  file_check_root
; Decode a literal /DEV/DTC0 through /DEV/DTC7 device pathname without
; allocating eight MonitorFS vnodes or expanding resident device counters.
; Input AC1 is a user SIXBIT counted pathname.  Return AC1=unit+1, or zero.
; The mapping is held only while inspecting its three immutable words.
native_sys_dtc_unit_path:
        pushj   17,native_sys_map_one
        jumpe   1,kret_zero
        move    4,(1)
        caie    4,011                  ; nine characters
        jrst    native_sys_dtc_unit_bad
        move    4,1(1)
        came    4,[174445661744]      ; SIXBIT /DEV/D
        jrst    native_sys_dtc_unit_bad
        hrrz    4,2(1)
        jumpn   4,native_sys_dtc_unit_bad ; trailing SIXBIT blanks
        hlrz    4,2(1)
        subi    4,0644320              ; SIXBIT TC0 (first three chars)
        caile   4,7
        jrst    native_sys_dtc_unit_bad
        movei   1,1(4)                 ; zero reserved for failure
        jrst    vm_user_mapping_release
native_sys_dtc_unit_bad:
        pushj   17,vm_user_mapping_release
        jrst    kret_zero

        .globl  dtfs_sys_mount
; Require root privilege, decode the DTC device path and resolve the target
; before mounting.
dtfs_sys_mount:
        ; AC1 device path, AC2 mount path, AC3 flags.  file_check_root preserves
        ; AC2..AC4, so only the AC1 path needs saving across the privilege test.
        push    17,1
        pushj   17,file_check_root
        jumpn   1,native_sys_dtfs_mount_denied
        pop     17,1
        push    17,2                    ; preserve mount path
        push    17,3                    ; preserve flags
        pushj   17,native_sys_dtc_unit_path
        jumpe   1,native_sys_dtfs_mount_bad2
        push    17,1                    ; verified device unit + 1
        move    1,-2(17)                ; saved mount path
        pushj   17,native_sys_lookup_user_path
        jumpe   1,native_sys_dtfs_mount_bad3
        move    2,1                     ; mounted-on root vnode
        pop     17,4                    ; device unit + 1
        pop     17,3                    ; restore flags
        pop     17,0                    ; discard saved mount path
        hrrz    3,3
        caile   3,031                   ; RO plus DTFS type override
        jrst    kret_neg1
        move    1,4
        subi    1,1                     ; requested DTC0..DTC7 unit
        push    17,0                    ; returned root scratch
        movei   4,(17)
        pushj   17,dtfs_mount_unit
        pop     17,0                    ; result scratch
        popj    17,
native_sys_dtfs_mount_bad2:
        pop     17,0
        pop     17,0
        jrst    kret_neg1
native_sys_dtfs_mount_bad3:
        pop     17,0
        jrst    native_sys_dtfs_mount_bad2
native_sys_dtfs_mount_denied:
        pop     17,0
        jrst    kret_neg1
