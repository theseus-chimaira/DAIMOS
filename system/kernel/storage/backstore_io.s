; Shared disk-SWAP MRES backing transfers. Fixed state and mapper
; binding remain authoritative for boot, MEMFS and MonitorFS consumers.
        .text
        .globl  backstore_mres_read
; Read a checked range of backing blocks through the shared DEVICE or
; VOLUME transfer gateway.
backstore_mres_read:
blockset_direct_tail_read:
        setz    4,
        jrst    backing_region_io
        .globl  backstore_mres_write
; Write a checked range of backing blocks through the shared DEVICE or
; VOLUME transfer gateway.
backstore_mres_write:
blockset_direct_tail_write:
        movei   4,1

; One BACKING transfer gateway: direct DEVICE or mapped VOLUME.  The
; fixed entry points are bound to these exports by disk-SWAP MINIT.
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
        pushj   17,blockset_runtime_service_call
        jumpl   1,blockset_direct_tail_done
        jrst    device_block_transfer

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
        jumpe   1,blockset_direct_tail_return
        skipe   backstore_enabled
        jrst    blockset_direct_tail_halt
        skipe   backstore_blocks_used
        jrst    blockset_direct_tail_halt
        popj    17,
blockset_direct_tail_halt:
        movei   1,2
        jrst    kcore_critical_device_lost
blockset_direct_tail_return:
        popj    17,
