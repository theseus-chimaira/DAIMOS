; fs_mres.s -- fixed resident bridge to optional filesystem MRES.
        .text
        .globl fs_provider_reg_call
        .globl file_table
        .globl fs_memfs_service_jump
        .globl fs_dtfs_service_jump
        .globl fs_d6fs_service_jump
        .globl fs_tsfs_service_jump
        .globl fs_mres_no_service
        .globl proc_wait_event
        .globl proc_wakeup_event

        .globl blockset_runtime_service_call
        .globl blockset_tail_blocks
        .globl blockset_direct_configure
        .globl device_range_configure
        .globl volume_tail_configure
        .globl blockset_direct_blocks
        .globl blockset_direct_tail
        .globl backing_region_blocks
        .globl device_region_map
        .globl volume_data_blocks
        .globl backing_region_count
        .globl dsk270_read_sector
        .globl dsk270_write_sector
        .globl drm236_read_block
        .globl drm236_write_block
        .globl backstore_enabled
        .globl backstore_blocks_used
        .globl kcore_critical_device_lost_v1515

; Legacy configuration entry: AC3 nonzero requests VOLUME (BLOCKSET)
; mapping; AC3 zero selects a direct DEVICE range. Preserve its ABI.
blockset_direct_configure:
volume_tail_configure:
        move    5,1
        lsh     5,022
        ior     5,2
        movem   5,device_region_map
        movem   3,volume_data_blocks
        movem   4,backing_region_count
        popj    17,

; DEVICE: one physical unit, bounded contiguous range, no VOLUME mapper.
; AC1=unit selector, AC2=physical start, AC3=block count.
; Pass through the legacy state layout until all consumers are migrated.
device_range_configure:
        move    4,3
        setz    3,
        jrst    blockset_direct_configure

        .globl  backstore_read
backstore_read:
blockset_direct_tail_read:
        setz    4,
        jrst    backing_region_io
        .globl  backstore_write
backstore_write:
blockset_direct_tail_write:
        movei   4,1

; One BACKING transfer gateway: direct DEVICE or mapped VOLUME.  The
; legacy tail labels above retain their exact callable addresses.
backing_region_io:
        jumpe   2,kret_zero
        jumpe   3,kret_neg1
        jumpl   1,kret_neg1
        jumpl   2,kret_neg1
        move    6,backing_region_count
        jumpe   6,kret_neg1
        caml    1,6
        jrst    kret_neg1
        sub     6,1
        camle   2,6
        jrst    kret_neg1
        jumpe   4,blockset_direct_tail_account_read
        jrst    blockset_direct_tail_account_done
blockset_direct_tail_account_read:
blockset_direct_tail_account_done:
        add     17,kconst_6_6
        movei   0,-5(17)
        hrli    0,010
        blt     0,(17)
        move    010,3                  ; buffer
        move    011,1                  ; logical tail block
        move    012,2                  ; count
        move    013,4                  ; write flag

blockset_direct_tail_loop:
        skipn   volume_data_blocks
        jrst    device_range_translate
        ; A configured multi-member VOLUME requires its mapper.  Treat a
        ; missing/unloaded mapper as an I/O error; direct arithmetic would
        ; silently access the wrong physical sector on the first unit.
        ; Absent MRES calls kret_neg1: never translate VOLUME as DEVICE.
        move    1,011
        add     1,volume_data_blocks ; offset past filesystem data
blockset_runtime_service_call:
        pushj   17,kret_neg1           ; KINIT patches RH to mapper service
        jumpl   1,blockset_direct_tail_done
        jrst    device_block_transfer

blockset_direct_tail_error:
        seto    1,
        jrst    blockset_direct_tail_done

; Direct DEVICE path: selector/physical base come from the configured range.
device_range_translate:
        hlrz    1,device_region_map
        andi    1,07                     ; strip direct-device tag bits
        hrrz    2,device_region_map
        add     2,011

; Shared final hardware transfer, with no duplicate DSK/DRM dispatch.
device_block_transfer:
        move    3,010
        hlrz    0,device_region_map
        trne    0,0400000
        jrst    blockset_direct_tail_drm
        jumpe   013,blockset_direct_tail_read_one
        pushj   17,dsk270_write_sector
        jrst    blockset_direct_tail_after_one
blockset_direct_tail_read_one:
        pushj   17,dsk270_read_sector
        jrst    blockset_direct_tail_after_one
blockset_direct_tail_drm:
        jumpe   013,blockset_direct_tail_drm_read
        pushj   17,drm236_write_block
        jrst    blockset_direct_tail_after_one
blockset_direct_tail_drm_read:
        pushj   17,drm236_read_block
blockset_direct_tail_after_one:
        jumpe   1,blockset_direct_tail_after_ok
        jrst    blockset_direct_tail_done
blockset_direct_tail_after_ok:
        addi    010,0200
        aoj     011,
        sojn    012,blockset_direct_tail_loop
        setz    1,
blockset_direct_tail_done:
        movei   0,010
        hrli    0,-5(17)
        blt     0,013
        sub     17,kconst_6_6
        ; v1541: BACKSTORE is critical just like the selected root. Once
        ; the configured DEVICE/VOLUME provider actually refuses a valid
        ; transfer after its normal driver recovery, continuing would
        ; leave swapped owners or RAM-backed snapshot data inaccessible.
        ; HALT at the existing v1515 BACKSTORE-specific instruction.
        ; An inactive, unowned service must still return failure: KINIT
        ; probes optional snapshots before STORAGECTL enables swap.
        ; STORAGECTL may also disable new allocations while old swapped
        ; owners still hold blocks; those owners remain critical. Range/
        ; argument validation above never reaches this branch.
        jumpe   1,blockset_direct_tail_return_v1541
        skipn   backstore_enabled
        jrst    blockset_direct_tail_owned_v1541
        jrst    blockset_direct_tail_halt_v1541
blockset_direct_tail_owned_v1541:
        skipn   backstore_blocks_used
        jrst    blockset_direct_tail_return_v1541
blockset_direct_tail_halt_v1541:
        movei   1,2
        jrst    kcore_critical_device_lost_v1515
blockset_direct_tail_return_v1541:
        popj    17,
blockset_tail_blocks:
backing_region_blocks:
        move    1,backing_region_count
        popj    17,

; Register provider ABI used by the private PDP-6 UUO bridge:
;   AC6       FS_MRES_OP_*
;   AC7       provider number (4 MEMFS, 5 DTFS, 6 D6FS, 7 TSFS)
;   AC1..AC5 request a..e
;
; MINIT already maintains one movable register-dispatch service per provider.
; Use that binding directly instead of adding another permanent republished
; entry point.
fs_provider_reg_call:
        subi    7,4                    ; service-table index, 0..3
        jumpl   7,fs_mres_no_service
        caile   7,3
        jrst    fs_mres_no_service
        jumpn   7,fs_provider_serialized ; index zero: MEMFS never sleeps
        cain    6,032                   ; private executable reservation
        jrst    proc_exec_reserve_v1933
        jrst    fs_provider_epoch_dispatch_v1936

; DTFS, TSFS and D6FS share fs_block_workspace and provider state across calls.
; A physical disk request may sleep, so another process can otherwise enter
; the provider while the first request is suspended and corrupt that state.
; Serialize those providers across the complete call.  The saved arguments
; live on the process-private kernel stack while proc_wait_event() switches.
fs_provider_serialized:
        ; Keep the original request registers on the process-private stack
        ; for the entire lock wait.  A resumed waiter may lose live scratch
        ; ACs while another process owns the provider.
        add     17,kconst_7_7
        movei   0,-6(17)
        hrli    0,1
        blt     0,(17)
fs_provider_lock_retry:
        ; A pending uncaught fatal event forbids starting a transaction.
        ; Caught events permit an immediately free lease, but interrupt
        ; an undispatched wait. Active provider calls are never aborted.
        ; An already established fatal-close owner bypasses pending bits:
        ; it must still enter a free provider to finish its own closure.
        skipn   1,file_table
        jrst    fs_provider_lock_probe_v1090
        move    2,1                   ; stable FILE table base
        move    1,-2(1)               ; packed FDCTL, before FILE table
        trne    1,04                  ; already in owner-side FILE teardown
        jrst    fs_provider_lock_probe_v1090
        ldb     2,[POINT 3,040(2),3]  ; caught events do not forbid free lease
        lsh     2,023
        setca   2,
        and     1,2
        tlne    1,016                 ; uncaught pending INT/TERM/HUP
        jrst    fs_provider_lock_refuse_v917
        trne    1,01                  ; pending PIPE
        jrst    fs_provider_lock_refuse_v917
fs_provider_lock_probe_v1090:
        ; RH nonzero denotes FREE. While held, store owner_slot+1 in LH
        ; and zero RH. OOM can identify the owner without another word.
        hrrz    0,fs_provider_ready
        jumpe   0,fs_provider_lock_wait
        move    0,proc_current_slot
        addi    0,1
        hrlzm   0,fs_provider_ready
        ; Waiters sleep on a separate zero-valued event, not on the
        ; owner-encoded lock word (which is nonzero even while held).
        setzm   fs_provider_wait_event_v917
        ; VFS checked before the lease wait. A foreign RUN/EXEC or
        ; REMOUNT can have published new state while this request slept.
        ; Keep the original request frame until the final check.
        move    6,-1(17)
        cain    6,032
        jrst    fs_provider_reserve_v1933
        caie    6,013                  ; TRUNCATE
        cain    6,016                  ; WRITE_WORDS
        jrst    fs_provider_write_v1932
fs_provider_dispatch_v1932:
        movei   0,1
        hrli    0,-6(17)
        blt     0,7
        sub     17,kconst_7_7
        ; The missing-service trampoline already returns -1 normally.
        ; Invoke it under the same lease and use the common unlock path.
        pushj   17,fs_provider_epoch_dispatch_v1936
        jrst    fs_provider_unlock

; Namespace revision for optimistic executable path validation.
; Bracket every potentially mutating provider dispatch, even a refused
; or partially completed write. Physical completion is recorded before
; unlocking; MEMFS does not sleep. AC1..7 remain the original request.
; Saturate on wrap: a saturated revision cannot admit another walk.
        .globl fs_namespace_epoch_v1936
fs_provider_epoch_dispatch_v1936:
        cail    6,6
        caile   6,014                  ; CREATE..CHMOD
        jrst    fs_provider_epoch_other_v1936
        jrst    fs_provider_epoch_write_v1936
fs_provider_epoch_other_v1936:
        cain    6,016                  ; WRITE_WORDS (also symlink data)
        jrst    fs_provider_epoch_write_v1936
        cail    6,020
        caile   6,024                  ; PREPARE..REMOUNT/private usage
        jrst    @fs_memfs_service_jump(7)
fs_provider_epoch_write_v1936:
        aosn    fs_namespace_epoch_v1936
        setom   fs_namespace_epoch_v1936
        pushj   17,@fs_memfs_service_jump(7)
        aosn    fs_namespace_epoch_v1936
        setom   fs_namespace_epoch_v1936
        popj    17,

        .globl  proc_exec_reserve_v1933
fs_provider_reserve_v1933:
        move    1,-6(17)
        move    2,-5(17)
        pushj   17,proc_exec_reserve_v1933
        sub     17,kconst_7_7
        jrst    fs_provider_unlock

        .globl  vfs_readonly
        .globl  proc_swap_backing_busy
fs_provider_write_v1932:
        move    1,-6(17)
        pushj   17,vfs_readonly
        jumpn   1,fs_provider_write_refuse_v1932
        move    1,-6(17)
        pushj   17,proc_swap_backing_busy
        jumpe   1,fs_provider_dispatch_v1932
fs_provider_write_refuse_v1932:
        sub     17,kconst_7_7
        seto    1,
        jrst    fs_provider_unlock

; The executive is not process-preemptible between the ready test and clear.
fs_provider_lock_wait:
        ; Slot 0 has no sleeping process context. Never enter the boot
        ; wait-spin when another process owns the provider lease.
        skipn   proc_current_slot
        jrst    fs_provider_lock_refuse_v917
        ; A recursive call by the owner cannot make progress by sleeping:
        ; this very stack must release the lease. Fail without unlocking.
        hlrz    0,fs_provider_ready
        subi    0,1                   ; decode owner_slot+1
        came    0,proc_current_slot
        jrst    fs_provider_lock_foreign_v1078
        jrst    fs_provider_lock_refuse_v917
fs_provider_lock_foreign_v1078:
        ; Fatal FILE close is already on the owner's private retry path.
        ; Do not sleep indefinitely behind a foreign serialized provider:
        ; return BUSY before dispatch, leaving its lease untouched. The
        ; descriptor survives and the owner resumes after its backoff.
        ; Ordinary callers continue sleeping until the holder returns.
        ; AC0 is not an index register on PDP-6. Use saved AC1 for the
        ; u-area-relative load; the request frame restores AC1 on return.
        skipn   1,file_table
        jrst    fs_provider_lock_sleep_v915
        move    1,-2(1)               ; u-area FDCTL before FILE table
        tlne    1,016                 ; caught or fatal: do not block
        jrst    fs_provider_lock_refuse_v917
        trnn    1,04                  ; skip wait when fatal-close is set
        jrst    fs_provider_lock_sleep_v915
        jrst    fs_provider_lock_refuse_v917
fs_provider_lock_refuse_v917:
        ; Restore the same request ACs as successful dispatch before
        ; discarding the frame. AC1 is then replaced by the -5 result.
        movei   0,1
        hrli    0,-6(17)
        blt     0,7
        sub     17,kconst_7_7
        jrst    kret_neg5           ; busy lease owned by this caller
fs_provider_lock_sleep_v915:
        movei   1,fs_provider_wait_event_v917
        pushj   17,proc_wait_event
        ; If interrupted while undispatched, return BUSY even if the
        ; foreign lease became free before we resumed. Do not lose the
        ; interruption or acquire a new transaction on the old request.
        skipn   1,file_table
        jrst    fs_provider_lock_retry
        move    1,-2(1)
        tlne    1,016
        jrst    fs_provider_lock_refuse_v917
        trne    1,1
        jrst    fs_provider_lock_refuse_v917
        jrst    fs_provider_lock_retry

fs_provider_unlock:
        push    17,1
        setom   fs_provider_ready
        setom   fs_provider_wait_event_v917
        movei   1,fs_provider_wait_event_v917
        pushj   17,proc_wakeup_event
        pop     17,1
        popj    17,
fs_memfs_service_jump:
        jrst    fs_mres_no_service
fs_dtfs_service_jump:
        jrst    fs_mres_no_service
fs_d6fs_service_jump:
        jrst    fs_mres_no_service
fs_tsfs_service_jump:
        jrst    fs_mres_no_service

        .bss
fs_namespace_epoch_v1936: .block 1
        .text

; KCORE memory-pressure bridge for reclaimable filesystem memory.
; AC1=requested words, AC2=0 cheap/discardable cache, AC2=1 backed eviction.
; The clean BCACHE L1 is common KCORE state; backed MEMFS eviction remains in
; its independently movable MRES.
        .globl  fs_memory_reclaim
        .globl  bcache_reclaim
        .globl  memfs_reclaim_call
fs_memory_reclaim:
        jumpn   2,fs_memory_reclaim_memfs
        jrst    bcache_reclaim
fs_memory_reclaim_memfs:
memfs_reclaim_call:
        pushj   17,kret_zero           ; KINIT patches target when installed
        popj    17,

; Orderly-halt bridge.  Volatile/unmounted MEMFS returns immediately in MRES;
; a persistent instance commits its snapshot before the hardware HALT.
        .globl  fs_memfs_shutdown
        .globl  memfs_shutdown_call
fs_memfs_shutdown:
memfs_shutdown_call:
        pushj   17,kret_zero           ; absent MEMFS: successful no-op
        popj    17,
fs_mres_no_service:
        jrst    kret_neg1

        .globl  fs_copy_words
; void fs_copy_words(src, dst, count)
; Shared forward word copy for resident filesystem data paths.
; AC1=src, AC2=dst, AC3=count.  AC4 is scratch.
fs_copy_words:
        jumpe   3,fs_copy_words_done
        move    4,2
        hrl     4,1
        add     2,3
        subi    2,1
        blt     4,(2)
fs_copy_words_done:
        popj    17,

        .globl  fs_move_words
; void fs_move_words(src, dst, count)
; Overlap-safe resident word move.  Forward/non-overlapping copies retain the
; BLT fast path; an upward overlapping move walks backwards.
; AC1=src, AC2=dst, AC3=count.  AC4 is scratch.
fs_move_words:
        jumpe   3,fs_move_words_done
        move    4,2
        sub     4,1                    ; delta = dst - src
        jumple  4,fs_copy_words       ; dst <= src: forward copy is safe
        sub     4,3
        jumpge  4,fs_copy_words       ; dst >= src + count: no overlap
        add     1,3
        subi    1,1
        add     2,3
        subi    2,1
fs_move_words_back:
        move    4,(1)
        movem   4,(2)
        subi    1,1
        subi    2,1
        sojg    3,fs_move_words_back
fs_move_words_done:
        popj    17,

        .globl  fs_zero_words
; void fs_zero_words(dst, count)
; Shared contiguous word clear.  AC1=dst, AC2=count, AC3 is scratch.
fs_zero_words:
        jumpe   2,fs_zero_words_done
        setzm   (1)
        soje    2,fs_zero_words_done
        move    3,1
        aoj     3,
        hrl     3,1
        add     1,2
        blt     3,(1)
fs_zero_words_done:
        popj    17,

        .globl  fs_zero_block_workspace
        .globl  bcache_workspace_invalidate
; Zero the shared 128-word filesystem transfer block without disturbing AC1.
fs_zero_block_workspace:
        push    17,1
        pushj   17,bcache_workspace_invalidate
        movei   1,fs_block_workspace
        movei   2,0200
        pushj   17,fs_zero_words
        pop     17,1
        popj    17,

        .globl  fs_mres_vector_dispatch
; Filesystem provider vectors pack two 18-bit target addresses per word.
; Operations are 1..16; a zero halfword denotes an unsupported operation.
; AC6 is scratch after target selection and AC0..AC5 remain untouched.
fs_mres_vector_target:
        jumple  6,fs_mres_vector_target_none
        caile   6,020
        jrst    fs_mres_vector_target_none
        subi    6,1                     ; zero-based operation
        trne    6,1
        jrst    fs_mres_vector_target_odd
        lsh     6,-1
        add     7,6
        hlrz    7,(7)
        popj    17,
fs_mres_vector_target_odd:
        lsh     6,-1
        add     7,6
        hrrz    7,(7)
        popj    17,
fs_mres_vector_target_none:
        setz    7,
        popj    17,

; Register provider dispatcher.  AC6 is the operation, AC7 the packed vector,
; and request a..e are already in AC1..AC5.  The fifth C argument is staged in
; one stack word.
fs_mres_vector_dispatch:
        pushj   17,fs_mres_vector_target
        jumpe   7,fs_mres_no_service
        add     17,kconst_1_1               ; reserve C arg 5
        movem   5,(17)
        pushj   17,(7)
        sub     17,kconst_1_1
        popj    17,

        .globl  fs_mres_context_vector_dispatch
; Context-register provider dispatcher.  AC0 is the provider context, AC6 the
; operation, AC7 the packed vector, and request a..e are in AC1..AC5.  Provider
; C ABI receives context as argument 1, a..c as 2..4 and d/e as stack args 5/6.
fs_mres_context_vector_dispatch:
        pushj   17,fs_mres_vector_target
        jumpe   7,fs_mres_no_service
        add     17,kconst_2_2
        movem   4,(17)                  ; arg 5 = request d
        movem   5,-1(17)                ; arg 6 = request e
        move    4,3
        move    3,2
        move    2,1
        move    1,0                     ; arg 1 = context
        pushj   17,(7)
        sub     17,kconst_2_2
        popj    17,

        .data
        .globl  fs_provider_ready
        .globl  proc_current_slot
fs_provider_ready:
        .word   1
; Real proc_wait_event examines the entire event word. Owner metadata
; lives in the lock word, so this independent word stays zero while
; locked and becomes nonzero on unlock. A waiter cannot poll forever.
        .globl  fs_provider_wait_event_v917
fs_provider_wait_event_v917:
        .word   1

        .bss
        .globl  d6fs_active_reader
; Active D6FS dispatch pointer only.  Reader state itself is dynamic/mount-owned.
d6fs_active_reader:  .block 1
        .globl  d6fs_reader_slots_base
        .globl  vfs_mount_aux_base_v1560
        .globl  dtfs_media_base
        .globl  tsfs_file_shape_base
        .globl  tsfs_extent_media_base
        .data
; KINIT publishes the MM slab reader table before the first root mount.
; Until then the boot reader is held by d6fs_active_reader; there is no
; mounted VFS volume and the slot table must not be indexed.
; v1560: this is one provider-private owner word per published VFS slot,
; allocated already by the six-array MM-backed mount slab. D6FS stores its
; exact reader extent here; DTFS may store its exact retained 0200-word
; RBN0 intent scratch extent here. A published mount has ONE provider,
; never both. Reuse the SAME pointer word, not a second KCORE allocation.
; Unmount/discard must refuse an outstanding DTFS scratch owner; it must
; never be overwritten by another provider or lost on slot retirement.
d6fs_reader_slots_base:
vfs_mount_aux_base_v1560:
        .word   0
; All three mount-indexed tape tables are initially inaccessible. MINIT
; prepares only the shared directory cache, not mount metadata. KINIT
; publishes the three MM-slab bases before root selection and TSFS mount.
dtfs_media_base:
        .word   0
tsfs_file_shape_base:
        .word   0
tsfs_extent_media_base:
        .word   0
        .bss
; Existing exported names are aliases, not additional resident words.
blockset_direct_map:
device_region_map:       .block 1     ; selector,,physical start
blockset_direct_blocks:
volume_data_blocks:      .block 1     ; 0 means direct DEVICE mode
blockset_direct_tail:
backing_region_count:    .block 1     ; logical BACKING capacity
