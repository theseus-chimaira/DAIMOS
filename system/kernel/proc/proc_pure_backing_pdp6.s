/**
 * @file proc_pure_backing_pdp6.s
 * @brief Fixed executable backing decoding and immutability guards.
 *
 * EXEC/RUN and all backing providers share these leaves. Disk-only text
 * reconstruction lives in the disk-swap MRES.
 */
        .text
        .globl proc_swap_unpack_backing
        .globl proc_table
        .globl proc_high_slot
        .globl proc_swap_records
        .globl vfs_mount_root_base
        .globl vfs_mount_limit
        /* Constants are supplied by the parent proc_swap assembly unit.
         * When this leaf becomes an independently linked package, move the
         * constants into a common assembler include. */

/*
 * Reconstruct the canonical executable vnode encoded by the one-word swap
 * backing record. Provider identity is supplied by the mount root: a mounted
 * slot has one provider, and swapped PURE users prevent its unmount.
 *
 * Input:  AC1 = packed resident backing state; AC2 = owning u-area base.
 * Output: AC1 = vnode, AC2 = PURE text words, AC5 = exact mount root.
 * Clobbers AC0, AC3..AC5.
 */
proc_swap_unpack_backing:
        jumpe   1,proc_swap_unpack_backing_bad
        jumpe   2,proc_swap_unpack_backing_bad
        move    5,1
        move    4,1
        lsh     4,-PROC_SWAP_TEXT_SHIFT
        andi    4,PROC_SWAP_TEXT_MASK
        hrrz    3,5                     ; vnode index
        move    1,5
        lsh     1,-PROC_SWAP_MOUNT_SHIFT
        andi    1,017                   ; low four zero-based slot bits
        move    0,066(2)
        tlne    0,001000              ; credential word bit 27 is slot bit 4
        addi    1,020
        caml    1,vfs_mount_limit       ; validate before indexing the MM slab
        jrst    proc_swap_unpack_backing_bad
        skipn   2,vfs_mount_root_base
        jrst    proc_swap_unpack_backing_bad
        add     2,1
        move    2,(2)                   ; exact published mount root
        addi    1,1                     ; public mount id
        ldb     5,[POINT 6,2,11]
        came    5,1
        jrst    proc_swap_unpack_backing_bad
        ldb     5,[POINT 3,0,7]         ; original provider in cred bits 28..30
        move    0,2                     ; exact root snapshot
        lsh     2,-036                  ; vnode provider:6
        came    2,5
        jrst    proc_swap_unpack_backing_bad
        caige   2,4                     ; reject anything outside MEMFS..TSFS
        jrst    proc_swap_unpack_backing_bad
        caile   2,7
        jrst    proc_swap_unpack_backing_bad
        move    5,2
        andi    5,1
        addi    5,1                     ; provider-local executable kind
        lsh     1,6
        add     1,5
        lsh     1,022                   ; VFS kind/mount field
        ior     3,1
        lsh     2,036                   ; VFS provider field
        ior     3,2
        move    1,3
        move    2,4
        move    5,0                     ; exact root snapshot for PURE I/O
        popj    17,

proc_swap_unpack_backing_bad:
        setz    1,                      ; invalid/unmounted backing
        setz    2,                      ; PURE reload must fail closed
        setz    5,
        popj    17,

; PURE disk reload is implemented in proc_swap_reload_v20261210_3.s.

; Transient executable backing reservation. AC1 canonical vnode,
; AC2 address of two words on the live private kernel stack: next, vnode.
; The physical provider lease is held by the gateway; MEMFS is non-sleeping.
; No process switch occurs between validation and list publication.
        .globl proc_exec_reserve_v1933
        .globl proc_exec_release_v1933
        .globl vfs_dtfs_owner_admit_v1562
        .globl proc_swap_storage_invariant_v30
proc_exec_reserve_v1933:
        jumpe   2,proc_exec_reserve_bad_v1933
        skipn   1(2)
        jrst    proc_exec_reserve_new_v1933
        jrst    proc_exec_reserve_bad_v1933
proc_exec_reserve_new_v1933:
        ldb     3,[POINT 6,1,5]
        cail    3,4
        caile   3,7
        jrst    proc_exec_reserve_bad_v1933
        ldb     4,[POINT 6,1,11]
        sojl    4,proc_exec_reserve_bad_v1933
        caml    4,vfs_mount_limit
        jrst    proc_exec_reserve_bad_v1933
        skipn   5,vfs_mount_root_base
        jrst    proc_exec_reserve_bad_v1933
        add     5,4
        move    3,(5)
        xor     3,1
        tdne    3,[0777700000000]
        jrst    proc_exec_reserve_bad_v1933
        push    17,1
        pushj   17,vfs_dtfs_owner_admit_v1562
        move    3,1
        pop     17,1
        jumpn   3,proc_exec_reserve_bad_v1933
        move    3,proc_exec_resv_head_v1933
        movem   3,(2)
        movem   1,1(2)
        movem   2,proc_exec_resv_head_v1933
        setz    1,
        popj    17,
proc_exec_reserve_bad_v1933:
        seto    1,
        popj    17,

; Extend an existing PURE dependency into a transaction-owned record.
; AC1 packed backing, AC2 stable u-area, AC3 empty two-word stack record.
; The caller still publishes this exact dependency in the process table;
; no provider wait or new file admission is needed. Non-PURE needs no hold.
        .globl proc_exec_hold_v1934
proc_exec_hold_v1934:
        tlnn    1,0777760               ; packed text length (14 bits)
        jrst    kret_zero
        push    17,3
        pushj   17,proc_swap_unpack_backing
        pop     17,2
        jumpe   1,proc_exec_reserve_bad_v1933
        jrst    proc_exec_reserve_v1933

; AC1 = u-area base. Refuse release while any reservation record
; intersects the extent. Scan addresses before dereferencing the next
; link; even a malformed boundary record must not permit stack reuse.
; AC2..5 preserved for finalization callers. No scheduling or I/O.
        .globl proc_exec_stack_busy_v1937
proc_exec_stack_busy_v1937:
        jumpe   1,kret_zero
        move    7,1
        addi    7,0510                ; PROC_UAREA_WORDS, exclusive end
        move    6,proc_exec_resv_head_v1933
proc_exec_stack_scan_v1937:
        jumpe   6,kret_zero
        caml    6,7
        jrst    proc_exec_stack_next_v1937
        addi    6,1                   ; two-word record overlaps base?
        caml    6,1
        jrst    proc_exec_stack_found_v1937
        subi    6,1
proc_exec_stack_next_v1937:
        move    6,(6)
        jrst    proc_exec_stack_scan_v1937
proc_exec_stack_found_v1937:
        movni   1,5
        popj    17,

; Release exactly this stack record, not necessarily the list head.
; A zero vnode means the reservation was never admitted (or released).
; An absent published record is an invariant failure, never a dangling
; pointer to stack storage that has been returned to its caller.
proc_exec_release_v1933:
        skipn   1(1)
        popj    17,
        movei   2,proc_exec_resv_head_v1933
proc_exec_release_scan_v1933:
        skipn   3,(2)
        jrst    proc_swap_storage_invariant_v30
        camn    3,1
        jrst    proc_exec_release_found_v1933
        move    2,3
        jrst    proc_exec_release_scan_v1933
proc_exec_release_found_v1933:
        move    3,(1)
        movem   3,(2)
        setzm   1(1)
        popj    17,

        .bss
        .globl proc_exec_resv_head_v1933
proc_exec_resv_head_v1933: .block 1
        .text

/* Provider-independent backing immutability guards. */
/*
 * Return nonzero while ANY staged, resident or nonresident PURE process
 * depends on NODE. Resident text may be reclaimed later, so its backing
 * must remain immutable too.
 */
        .globl  proc_swap_backing_busy
proc_swap_backing_busy:
        ; Stack-owned in-flight loads are authoritative before the
        ; permanent record exists. Compare provider, mount and index.
        move    2,proc_exec_resv_head_v1933
proc_exec_node_scan_v1933:
        jumpe   2,proc_swap_backing_scan_v1933
        move    3,1(2)
        xor     3,1
        tdnn    3,[0777700777777]
        jrst    proc_exec_resv_busy_v1933
        move    2,(2)
        jrst    proc_exec_node_scan_v1933
proc_exec_resv_busy_v1933:
        movei   1,1
        popj    17,
proc_swap_backing_scan_v1933:
        push    17,4
        push    17,5
        push    17,7
        hrrz    4,1                    ; packed key: index + low slot bits
        ldb     2,[POINT 6,1,11]
        subi    2,1
        ldb     5,[POINT 1,2,31]       ; expected fifth slot bit
        dpb     2,[POINT 4,4,17]
        jrst    proc_owner_scan_v20261210_11

/* Return nonzero while any staged, resident or swapped PURE image owns MOUNT id.
 * The resident backing record is in proc_swap_records; swap-out moves it
 * to the stable u-area before clearing the VM base. Never inspect a disk
 * span as though it were an executable backing record.
 */
        .globl  proc_swap_mount_busy
proc_swap_mount_busy:
        move    2,proc_exec_resv_head_v1933
proc_exec_mount_scan_v1933:
        jumpe   2,proc_swap_mount_scan_v1933
        ldb     3,[POINT 6,1(2),11]
        camn    3,1
        jrst    proc_exec_mount_busy_v1933
        move    2,(2)
        jrst    proc_exec_mount_scan_v1933
proc_exec_mount_busy_v1933:
        movei   1,1
        popj    17,
proc_swap_mount_scan_v1933:
        push    17,4
        push    17,5
        push    17,7
        move    4,1                    ; exact public mount id
        seto    5,                    ; negative: mount-only query

; One owner scan for both immutability and unmount checks. AC4 holds
; either packed node key or public mount id, AC5 the expected fifth
; slot bit or -1. AC7 is the slot index. Preserve AC0/4..7, including
; AC6 (live provider operation). No callee-saved ACs needed.
; SIDL missing record table retains its historical fail-closed rule.
proc_owner_scan_v20261210_11:
        movei   7,1
proc_owner_loop_v20261210_11:
        caml    7,proc_high_slot
        jrst    proc_owner_not_busy_v20261210_11
        move    2,7
        imuli   2,3
        add     2,proc_table
        ; SIDL precedes UAREA classification even if a u-area exists.
        ldb     1,[POINT 3,2(2),2]
        caie    1,1                    ; PROC_SIDL
        jrst    proc_owner_stable_v20261210_11
        ldb     3,[POINT 1,2(2),35]     ; staged fifth bit
        jumpl   5,proc_owner_staged_v20261210_11
        came    3,5
        jrst    proc_owner_next_v20261210_11
proc_owner_staged_v20261210_11:
        skipn   1,proc_swap_records
        jrst    proc_owner_busy_v20261210_11
        jrst    proc_owner_record_table_v20261210_11
proc_owner_stable_v20261210_11:
        move    1,(2)
        trnn    1,0400000              ; PROC_F_UAREA
        jrst    proc_owner_next_v20261210_11
        hlrz    1,1
        jumpe   1,proc_owner_next_v20261210_11
        ldb     3,[POINT 1,066(1),8]    ; credential fifth bit
        jumpl   5,proc_owner_select_v20261210_11
        came    3,5
        jrst    proc_owner_next_v20261210_11
proc_owner_select_v20261210_11:
        hrrz    2,1(2)
        jumpe   2,proc_owner_saved_v20261210_11
        move    1,proc_swap_records
proc_owner_record_table_v20261210_11:
        add     1,7
        move    1,(1)                  ; resident or staged backing
        jrst    proc_owner_record_v20261210_11
proc_owner_saved_v20261210_11:
        move    1,PROC_SWAP_BACKING_OFFSET(1)
proc_owner_record_v20261210_11:
        ldb     2,[POINT 14,1,13]
        jumpe   2,proc_owner_next_v20261210_11
        jumpl   5,proc_owner_compare_mount_v20261210_11
        and     1,[017,,0777777]
        jrst    proc_owner_compare_v20261210_11
proc_owner_compare_mount_v20261210_11:
        ldb     1,[POINT 4,1,17]
        dpb     3,[POINT 1,1,31]
        addi    1,1
proc_owner_compare_v20261210_11:
        camn    1,4
        jrst    proc_owner_busy_v20261210_11
proc_owner_next_v20261210_11:
        aoja    7,proc_owner_loop_v20261210_11
proc_owner_busy_v20261210_11:
        movei   1,1
        jrst    proc_owner_return_v20261210_11
proc_owner_not_busy_v20261210_11:
        setz    1,
proc_owner_return_v20261210_11:
        pop     17,7
        pop     17,5
        pop     17,4
        popj    17,
