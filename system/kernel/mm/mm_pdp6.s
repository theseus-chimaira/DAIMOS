/**
 * @file mm_pdp6.s
 * @brief Compact PDP-6 permanent contiguous-core allocator.
 *
 * This is the authoritative PDP-6 implementation of the core allocator.
 * No alternate C allocator exists. PDP-6 uses a sorted table of two-word
 * allocated extents and up to three managed arenas;
 * free memory is represented implicitly by gaps.  The assembly path removes
 * KCC save frames and structure-copy scaffolding without changing policy.
 */

        .text
        .globl  mm_extents
        .globl  mm_extent_capacity
        .globl  mm_arenas
        .globl  mm_core_words
        .globl  mm_extent_count
        .globl  mm_arena_count
        .globl  mm_alloc
        .globl  mm_alloc_aligned
        .globl  mm_alloc_aligned_noreclaim
        .globl  mm_free
        .globl  mm_process_transfer_pinned
        .globl  mm_process_verify_pinned_v792
        .globl  mm_process_shrink_pinned
        .globl  mm_process_grow_pinned
        .globl  mm_pin
        .globl  mm_unpin
        .globl  mm_is_pinned
        .globl  mm_uarea_probe_v887
        .globl  mm_compact
        .globl  mm_extent_insert
        .globl  mm_find_base

        .globl  vm_extent_move
        .globl  proc_swap_reclaim
        .globl  fs_memory_reclaim
        .globl  mach_pi_disable
        .globl  mach_pi_restore

        .equ    MM_BOOT_DEFAULT_EXTENTS,040
        .equ    MM_MAX_ARENAS,3
        .equ    MM_TYPE_PROCESS,1
        .equ    MM_ALLOC_LOW,0
        .equ    MM_ALLOC_HIGH,1
        .equ    MM_ERR_NOMEM,-1
        .equ    MM_ERR_FRAGMENTED,-2
        .equ    MM_ERR_DESCRIPTORS,-3
        .equ    MM_ERR_INVAL,-4
        .equ    MM_ERR_BUSY,-5
        .equ    MM_PIN_ONE,010000000
        .equ    MM_PIN_FIELD,03770000000
        .equ    VM_EXTENT_ALIGN_WORDS,02000
        .equ    PROC_NO_SLOT,0400

; Delete extent slot AC1.  Private leaf, AC2..AC7 scratch.
mm_delete:
        move    2,mm_extent_count
        subi    2,1
        caml    1,2
        jrst    mm_delete_done
        ; Destination precedes source: forward BLT is overlap-safe.
        move    4,1
        lsh     4,1
        movei   3,mm_extents(4)
        hrli    3,mm_extents+2(4)
        lsh     2,1
        blt     3,mm_extents-1(2)
mm_delete_done:
        sos     mm_extent_count
        popj    17,

; int mm_extent_insert(int slot, const struct mm_extent *extent)
mm_extent_insert:
        move    7,mm_extent_count
        camge   7,mm_extent_capacity
        jrst    mm_extent_insert_space
        movni   1,3
        popj    17,
mm_extent_insert_space:
        move    6,2
        move    4,1
        lsh     4,1
        move    5,7
        lsh     5,1
        caml    4,5
        jrst    mm_extent_insert_copy
mm_extent_insert_shift:
        ; Backward pair copy is required when the destination is higher.
        move    2,mm_extents-2(5)
        move    3,mm_extents-1(5)
        movem   2,mm_extents(5)
        movem   3,mm_extents+1(5)
        subi    5,2
        camle   5,4
        jrst    mm_extent_insert_shift
mm_extent_insert_copy:
        move    2,(6)
        move    3,1(6)
        movem   2,mm_extents(4)
        movem   3,mm_extents+1(4)
        aos     mm_extent_count
        setz    1,
        popj    17,

; AC1=base. Return exact matching slot or extent_count. The sorted
; lower-bound search also serves allocation and relocation.
mm_find_base:
        move    2,1
        setz    1,
        pushj   17,mm_lower_bound_v20261210_17
        camn    4,2
        popj    17,
        move    1,mm_extent_count
        popj    17,

; AC1=start slot, AC2=full requested base. Return first slot whose
; base is >= AC2, or extent_count. AC4=base found or -1 at table end.
; AC3/4 scratch; preserve key and AC5..7 for ownership checks.
mm_lower_bound_v20261210_17:
        move    3,1
        lsh     3,1
mm_find_base_loop:
        caml    1,mm_extent_count
        jrst    mm_lower_end_v20261210_17
        hrrz    4,mm_extents(3)
        caml    4,2
        popj    17,
        addi    3,2
        aoja    1,mm_find_base_loop
mm_lower_end_v20261210_17:
        seto    4,
        popj    17,

; Return exact AC1 with caller's global PI enable bit restored.
; Enter by JRST with saved CONI word at top of stack.
mm_restore_global_v20261210_17:
        pop     17,2
        trne    2,000200
        cono    0004,000200
        popj    17,

; int mm_is_pinned(kword_t base)
mm_is_pinned:
        ; An interrupt-side MM mutation must not replace the selected
        ; descriptor between the base lookup and pin-field read.  The
        ; result is advisory: the swap transaction still pins and proves
        ; exact ownership independently before using physical memory.
        move    5,1
        coni    0004,1
        push    17,1                   ; prior global PI state
        cono    0004,000400
        move    1,5
        pushj   17,mm_find_base
        caml    1,mm_extent_count
        jrst    mm_is_pinned_no
        lsh     1,1
        move    2,mm_extents+1(1)
        tlne    2,03770
        jrst    mm_is_pinned_yes
mm_is_pinned_no:
        setz    1,
        jrst    mm_is_pinned_restore_pi_v1711
mm_is_pinned_yes:
        movei   1,1
mm_is_pinned_restore_pi_v1711:
        jrst    mm_restore_global_v20261210_17

; Read-only u-area extent ownership/pin diagnostic. AC1 exact base,
; AC2 owning process slot. Returns 0..255 pins, or 0400 missing,
; 0401 wrong type, 0402 wrong owner. No allocation, no mutation.
mm_uarea_probe_v887:
        move    6,2
        move    5,1                    ; base across PI snapshot
        ; GETTEARDOWN must not report a stale slot's type/owner/pins
        ; when an interrupt frees or moves an MM descriptor between
        ; the base search and the metadata read.
        coni    0004,1
        push    17,1                   ; prior global PI enable state
        cono    0004,000400
        move    1,5
        pushj   17,mm_find_base
        caml    1,mm_extent_count
        jrst    mm_uarea_probe_missing_v887
        lsh     1,1
        move    4,mm_extents+1(1)
        hlrz    5,4
        andi    5,7
        caie    5,3                    ; MM_TYPE_KERNEL_DYNAMIC
        jrst    mm_uarea_probe_type_v887
        hrrz    5,4
        addi    6,01000               ; PROC_UAREA_MM_OWNER_BASE
        came    5,6
        jrst    mm_uarea_probe_owner_v887
        move    1,4
        lsh     1,-025                 ; pin field starts at bit 21
        andi    1,0377
        jrst    mm_uarea_probe_return_v1701
mm_uarea_probe_missing_v887:
        movei   1,0400
        jrst    mm_uarea_probe_return_v1701
mm_uarea_probe_type_v887:
        movei   1,0401
        jrst    mm_uarea_probe_return_v1701
mm_uarea_probe_owner_v887:
        movei   1,0402
mm_uarea_probe_return_v1701:
        jrst    mm_restore_global_v20261210_17

; Find a fitting free gap. The allocation and relocation callers own
; PI exclusion and positive power-of-two alignment validation.
        .globl mm_find_fit
; AC1=words, AC2=alignment, AC3=preference, AC4=basep.
; Return AC1=1 fit / 0 no fit. On failure *basep=total free words.
mm_find_fit:
        add     17,[010,,010]
        movei   0,-7(17)
        hrli    0,010
        blt     0,-1(17)
        move    010,1
        move    011,2
        move    012,3
        move    013,4
        move    0,011                     ; alignment mask computed once
        subi    0,1
        setcm   0,0
        setz    014,
        setz    015,
        seto    016,
        setzm   (17)

mm_find_fit_arena:
        caml    014,mm_arena_count
        jrst    mm_find_fit_finish
        hrrz    4,mm_arenas(014)
        hlrz    5,mm_arenas(014)
        add     5,4

mm_find_fit_skip:
        caml    015,mm_extent_count
        jrst    mm_find_fit_tail
        move    1,015
        lsh     1,1
        hrrz    2,mm_extents(1)
        caml    2,4
        jrst    mm_find_fit_extent_ready_v20261210_17
        aoja    015,mm_find_fit_skip

mm_find_fit_extent:
        caml    015,mm_extent_count
        jrst    mm_find_fit_tail
        move    1,015
        lsh     1,1
        hrrz    2,mm_extents(1)
mm_find_fit_extent_ready_v20261210_17:
        caml    2,5
        jrst    mm_find_fit_tail

; Inspect an interior or arena-tail gap using the same low/high policy.
; AC2 is the exclusive gap end; AC4 is the first free word.
mm_find_fit_gap:
        move    6,2
        sub     6,4
        jumple  6,mm_find_fit_after_gap
        addm    6,(17)
        jumpe   012,mm_find_fit_low_gap
        camge   6,010
        jrst    mm_find_fit_after_gap
        move    7,2
        sub     7,010
        and     7,0
        caml    7,4
        move    016,7
        jrst    mm_find_fit_after_gap
mm_find_fit_low_gap:
        move    7,4
        add     7,011
        subi    7,1
        and     7,0
        move    6,2
        sub     6,7
        camg    010,6
        jrst    mm_find_fit_low_found

mm_find_fit_after_gap:
        ; Tail boundary equals arena end. Otherwise AC1 still indexes
        ; the current extent and AC2 is its base; gap checks preserve both.
        caml    2,5
        jrst    mm_find_fit_next_arena
        hlrz    3,mm_extents(1)
        add     3,2
        camle   3,4
        move    4,3
        aoja    015,mm_find_fit_extent

mm_find_fit_tail:
        move    2,5                      ; arena end is final gap boundary
        jrst    mm_find_fit_gap

mm_find_fit_next_arena:
        aoja    014,mm_find_fit_arena

mm_find_fit_low_found:
        movem   7,(013)
        movei   1,1
        jrst    mm_find_fit_return
mm_find_fit_finish:
        jumpge  016,mm_find_fit_high_found
        move    1,(17)
        movem   1,(013)
        setz    1,
        jrst    mm_find_fit_return
mm_find_fit_high_found:
        movem   016,(013)
        movei   1,1
mm_find_fit_return:
        movei   0,010
        hrli    0,-7(17)
        blt     0,016
        sub     17,[010,,010]
        popj    17,

; int mm_alloc_aligned_noreclaim(words,align,type,owner,pref,basep)
mm_alloc_aligned_noreclaim:
        move    5,-1(17)
        move    6,-2(17)
        ; Seven saved ACs, two descriptor locals, and one PI snapshot.
        add     17,[012,,012]
        movei   0,-010(17)
        hrli    0,010
        blt     0,-2(17)
        move    010,1
        move    011,2
        move    012,3
        move    013,4
        move    014,5
        move    015,6
        jumpe   015,mm_alloc_nr_inval
        jumpe   010,mm_alloc_nr_inval
        tlne    010,0777777
        jrst    mm_alloc_nr_inval
        jumpe   011,mm_alloc_nr_inval
        tlne    011,0777777
        jrst    mm_alloc_nr_inval
        move    1,011
        subi    1,1
        and     1,011
        jumpn   1,mm_alloc_nr_inval
        jumpe   012,mm_alloc_nr_inval
        ; MM extent metadata has THREE type bits. The original test
        ; accidentally permitted only 1..3, rejecting legitimate
        ; MM_TYPE_PACKED_PROCESS=4 allocations even with a free gap.
        ; Accept exactly 1..4; preserve invalid rejection for 5..7,
        ; negative values and any high bits. No type5 alias is safe.
        tdne    012,[-10]
        jrst    mm_alloc_nr_inval
        caile   012,4
        jrst    mm_alloc_nr_inval
        tdne    014,[-2]
        jrst    mm_alloc_nr_inval

        ; The free-gap search and descriptor insertion are one physical
        ; ownership transaction. Scheduler PI6 must not alter the sorted
        ; table between fit and publish. Keep PI3/PI5 enabled: a long fit
        ; scan under global PI disable starves DCT disk transfers (DRL).
        ; -2(17) belongs to the saved AC16 image: reserve the new
        ; -011(17) local instead, without adding permanent KCORE RAM.
        coni    0004,1
        movem   1,-011(17)             ; previous PI6 enable state
        cono    0004,01002             ; inhibit scheduler PI6 only
        movei   4,-1(17)
        move    1,010
        move    2,011
        move    3,014
        pushj   17,mm_find_fit
        jumpn   1,mm_alloc_nr_fit
        move    1,-1(17)
        camge   1,010
        jrst    mm_alloc_nr_nomem
        movni   1,2
        jrst    mm_alloc_nr_return
mm_alloc_nr_nomem:
        seto    1,
        jrst    mm_alloc_nr_return

mm_alloc_nr_fit:
        move    016,-1(17)
        setz    1,
        move    2,016
        pushj   17,mm_lower_bound_v20261210_17
mm_alloc_nr_build:
        hrlz    2,010
        hrr     2,016
        movem   2,-1(17)
        move    2,012
        lsh     2,022
        hrr     2,013
        movem   2,(17)
        movei   2,-1(17)
        pushj   17,mm_extent_insert
        jumpn   1,mm_alloc_nr_descriptors
        movem   016,(015)
        setz    1,
        jrst    mm_alloc_nr_return
mm_alloc_nr_descriptors:
        movni   1,3
        jrst    mm_alloc_nr_return
mm_alloc_nr_inval:
        movni   1,4
        jrst    mm_alloc_nr_return_unlocked_v1702
mm_alloc_nr_return:
        move    0,-011(17)
        trne    0,000002              ; restore PI6 only if previously on
        cono    0004,02002
mm_alloc_nr_return_unlocked_v1702:
        movei   0,010
        hrli    0,-010(17)
        blt     0,016
        sub     17,[012,,012]
        popj    17,

; Move one process extent upward. AC1=slot, AC2=alignment.
mm_move_extent:
        add     17,[015,,015]
        movei   0,-014(17)
        hrli    0,010
        blt     0,-6(17)
        move    010,1
        move    011,2
        ; PI6 alone can preempt MM descriptor ownership.  Do not suppress
        ; disk PI3/PI5 across vm_extent_move's full physical image copy.
        ; Recheck the source after inhibiting the scheduler, because the
        ; preceding compactor scan ran with interrupts enabled.
        coni    0004,1
        movem   1,-3(17)
        cono    0004,01002
        ; Reinsertion is mandatory on every relocation exit. The table
        ; must be valid before we delete its original physical owner.
        move    1,mm_extent_count
        camle   1,mm_extent_capacity
        jrst    mm_move_bad_table_locked_v1694
        jumpge  010,mm_move_slot_nonnegative_v1694
        jrst    mm_move_bad_table_locked_v1694
mm_move_slot_nonnegative_v1694:
        caml    010,1
        jrst    mm_move_bad_table_locked_v1694
        move    1,010
        lsh     1,1
        move    2,mm_extents(1)
        move    3,mm_extents+1(1)
        hlrz    4,3
        andi    4,7
        caie    4,MM_TYPE_PROCESS
        jrst    mm_move_bad_table_locked_v1694
        tlne    3,03770
        jrst    mm_move_pinned_locked_v1694
        movem   2,-5(17)
        movem   3,-4(17)
        hrrz    012,2
        hlrz    013,2
        move    1,010
        pushj   17,mm_delete
        move    1,013
        move    2,011
        movei   3,MM_ALLOC_HIGH
        movei   4,-2(17)
        pushj   17,mm_find_fit
        movem   1,(17)
        move    1,010
        movei   2,-5(17)
        pushj   17,mm_extent_insert
        ; Failure here means the source owner was removed from MM.
        ; Neither fragmentation nor a retry may be reported safely.
        jumpn   1,mm_move_rollback_fatal_v1745
        skipn   (17)
        jrst    mm_move_fragmented
        move    015,-2(17)
        camg    015,012
        jrst    mm_move_fragmented

        hrrz    1,-4(17)
        move    2,012
        move    3,013
        move    4,015
        pushj   17,vm_extent_move
        movem   1,-1(17)
        jumpn   1,mm_move_restore_pi

        ; Preserve saved extent length: only its physical base changes.
        hrrm    015,-5(17)
        move    1,010
        pushj   17,mm_delete
        ; Moving upward: the destination insertion index is never below
        ; the source index. Start there instead of rescanning from zero.
        move    1,010
        move    2,015
        pushj   17,mm_lower_bound_v20261210_17
mm_move_publish:
        movei   2,-5(17)
        pushj   17,mm_extent_insert
        ; VM has already published the new physical base. If MM cannot
        ; publish its matching descriptor, returning would expose that
        ; memory as free to unrelated allocations. Fail closed with PI
        ; still protected from PI6 and the exact insertion error in AC1.
        jumpn   1,mm_move_publish_fatal_v1745
        jrst    mm_move_restore_pi

        .globl  mm_move_rollback_lost_v1690
        .globl  mm_move_publish_lost_v1690
mm_move_rollback_fatal_v1745:
        cono    0004,000400           ; fail-stop: inhibit all PI before HALT
mm_move_rollback_lost_v1690:
        halt    .                       ; original MM owner unpublished
        jrst    .-1
mm_move_publish_fatal_v1745:
        cono    0004,000400           ; fail-stop: inhibit all PI before HALT
mm_move_publish_lost_v1690:
        halt    .                       ; moved VM owner unpublished in MM
        jrst    .-1

mm_move_fragmented:
        movni   1,2
        movem   1,-1(17)
mm_move_restore_pi:
        move    1,-3(17)
        trne    1,000002
        cono    0004,02002
        move    1,-1(17)
        movei   0,010
        hrli    0,-014(17)
        blt     0,016
        sub     17,[015,,015]
        popj    17,

mm_move_bad_table_locked_v1694:
        movni   1,4                   ; MM_ERR_INVAL, no owner mutation
        jrst    mm_move_locked_refuse_v1694
mm_move_pinned_locked_v1694:
        movni   1,5                   ; MM_ERR_BUSY, existing pin retained
mm_move_locked_refuse_v1694:
        movem   1,-1(17)
        jrst    mm_move_restore_pi

; int mm_compact(words, alignment)
mm_compact:
        add     17,[011,,011]
        movei   0,-010(17)
        hrli    0,010
        blt     0,-2(17)
        move    010,1
        move    011,2
        jumpe   010,mm_compact_inval
        tlne    010,0777777
        jrst    mm_compact_inval
        jumpe   011,mm_compact_inval
        tlne    011,0777777
        jrst    mm_compact_inval
        move    1,011
        subi    1,1
        and     1,011
        jumpn   1,mm_compact_inval
        pushj   17,mm_compact_find
        jumpn   1,mm_compact_ok
        move    1,(17)
        camge   1,010
        jrst    mm_compact_nomem
        ; Retain a refused VM move while checking the remaining candidates.
        ; A pinned/mapped process may become movable later, but a failed
        ; move must not be misreported as ordinary fragmentation and used
        ; to justify swapping unrelated process images.
        setz    013,
        setz    012,

mm_compact_scan:
        caml    012,mm_extent_count
        jrst    mm_compact_fragmented
        move    1,012
        lsh     1,1
        move    2,mm_extents+1(1)
        hlrz    3,2
        andi    3,7
        caie    3,MM_TYPE_PROCESS
        jrst    mm_compact_next
        tlne    2,03770
        jrst    mm_compact_next
        ; The active process is intentionally immovable: its APR and
        ; instruction stream still refer to this extent. Asking
        ; vm_extent_move to relocate it returns MM_ERR_BUSY, but that
        ; is not a failed ownership transaction and must not poison
        ; every later allocation with a spurious hard MM refusal.
        ; Keep the existing hard-refusal handling for other owners.
        skipn   proc_current_slot
        jrst    mm_compact_candidate_ready_v1710
        hrrz    3,2
        camn    3,proc_current_slot
        jrst    mm_compact_next
mm_compact_candidate_ready_v1710:
        move    1,012
        movei   2,VM_EXTENT_ALIGN_WORDS
        pushj   17,mm_move_extent
        jumpn   1,mm_compact_move_refused_v1678
        pushj   17,mm_compact_find
        jumpn   1,mm_compact_ok
        setz    012,
        jrst    mm_compact_scan
mm_compact_move_refused_v1678:
        came    1,[-5]                  ; MM_ERR_BUSY
        jrst    mm_compact_move_error_v1678
        move    013,1                   ; remember a real VM/MM refusal
        jrst    mm_compact_next          ; another candidate may still work
mm_compact_move_error_v1678:
        camge   1,[-3]                  ; invalid/unknown: fail closed
        jrst    mm_compact_return
        jrst    mm_compact_next         ; no fitting gap for this candidate
; Private common setup for repeated LOW gap checks.
mm_compact_find:
        move    1,010
        move    2,011
        movei   3,MM_ALLOC_LOW
        movei   4,-1(17)
        jrst    mm_find_fit

mm_compact_next:
        aoja    012,mm_compact_scan
mm_compact_ok:
        setz    1,
        jrst    mm_compact_return
mm_compact_nomem:
        seto    1,
        jrst    mm_compact_return
mm_compact_fragmented:
        move    1,013
        jumpn   1,mm_compact_return    ; report MM_ERR_BUSY, not -2
        movni   1,2
        jrst    mm_compact_return
mm_compact_inval:
        movni   1,4
mm_compact_return:
        movei   0,010
        hrli    0,-010(17)
        blt     0,016
        sub     17,[011,,011]
        popj    17,

; int mm_alloc(words,type,owner,preference,basep)
mm_alloc:
        move    5,-1(17)
        push    17,5
        push    17,4
        move    4,3
        move    3,2
        movei   2,1
        pushj   17,mm_alloc_aligned
        sub     17,[2,,2]
        popj    17,

; int mm_alloc_aligned(words,align,type,owner,preference,basep)
; v1260: a request exceeding every arena's largest aligned interval
; cannot succeed, regardless of swap, compaction or cache eviction.
; AC1=words, AC2=alignment; return AC1=1 when an arena could fit or
; AC1=0 when all arenas are too small. AC3..AC7 are scratch. Invalid
; arguments remain the responsibility of the normal typed allocator.
        .globl mm_arena_fits_v1260
mm_arena_fits_v1260:
        jumpe   1,mm_arena_fits_yes_v1260
        jumpe   2,mm_arena_fits_yes_v1260
        movei   3,0
        move    7,2
        subi    7,1                   ; alignment mask, invariant across arenas
mm_arena_fits_next_v1260:
        caml    3,mm_arena_count
        jrst    mm_arena_fits_no_v1260
        hrrz    4,mm_arenas(3)        ; first managed physical word
        hlrz    5,mm_arenas(3)        ; arena capacity in words
        move    6,4
        add     6,7
        andcm   6,7                   ; aligned start, no MM mutation
        add     5,4                   ; exclusive arena end
        sub     5,6                   ; maximum aligned extent length
        caml    5,1
        jrst    mm_arena_fits_yes_v1260
        aoja    3,mm_arena_fits_next_v1260
mm_arena_fits_no_v1260:
        setz    1,
        popj    17,
mm_arena_fits_yes_v1260:
        movei   1,1
        popj    17,

; int mm_alloc_aligned(words,align,type,owner,preference,basep)
mm_alloc_aligned:
        move    5,-1(17)
        move    6,-2(17)
        add     17,[011,,011]
        movei   0,-010(17)
        hrli    0,010
        blt     0,-2(17)
        move    010,1
        move    011,2
        move    012,3
        move    013,4
        move    014,5
        move    015,6
        setz    016,
mm_alloc_aligned_retry:
        pushj   17,mm_alloc_retry_leaf_v20261210_17
        movem   1,(17)
        ; A typed physical-pressure result means argument validation
        ; has already succeeded. Test physical arena capacity before
        ; potentially destructive compaction or victim swap-out.
        jumpe   1,mm_alloc_aligned_after_compact
        camge   1,[-3]
        jrst    mm_alloc_aligned_after_compact
        move    1,010
        move    2,011
        pushj   17,mm_arena_fits_v1260
        jumpe   1,mm_alloc_aligned_impossible_v1260
        move    1,(17)                 ; retain the typed MM failure
        jumpe   016,mm_alloc_aligned_after_compact
        came    1,[MM_ERR_FRAGMENTED]   ; compare signed 36-bit result, not 18-bit EA
        jrst    mm_alloc_aligned_after_compact
        move    1,010
        move    2,011
        pushj   17,mm_compact
        jumpn   1,mm_alloc_aligned_store_compact
        pushj   17,mm_alloc_retry_leaf_v20261210_17
mm_alloc_aligned_store_compact:
        movem   1,(17)

mm_alloc_aligned_after_compact:
        move    1,(17)
        jumpe   1,mm_alloc_aligned_return
        camge   1,[-3]
        jrst    mm_alloc_aligned_return
        caige   016,3
        jrst    mm_alloc_aligned_pressure
        jrst    mm_alloc_aligned_return

mm_alloc_aligned_impossible_v1260:
        ; No possible aligned extent, even after reclaiming all users.
        ; Preserve MM_ERR_NOMEM rather than destroying victim images.
        seto    1,
        jrst    mm_alloc_aligned_return

mm_alloc_aligned_pressure:
        caige   016,2
        jrst    mm_alloc_aligned_fs_reclaim
        movei   3,PROC_NO_SLOT
        caie    012,MM_TYPE_PROCESS
        jrst    mm_alloc_aligned_swap
        move    3,013
mm_alloc_aligned_swap:
        move    1,010
        move    2,011
        pushj   17,proc_swap_reclaim
        ; A hard MM refusal must not initiate more victim reclamation.
        ; Ordinary no-victim (-1) and fragmentation (-2) still follow
        ; the bounded allocator pressure schedule.
        camge   1,[MM_ERR_DESCRIPTORS]
        jrst    mm_alloc_aligned_mm_refused_v1678
        jrst    mm_alloc_aligned_pressure_done
mm_alloc_aligned_fs_reclaim:
        move    1,010
        move    2,016
        pushj   17,fs_memory_reclaim
mm_alloc_aligned_pressure_done:
        aoj     016,
        jrst    mm_alloc_aligned_retry
mm_alloc_aligned_mm_refused_v1678:
        movem   1,(17)                 ; preserve exact -4/-5 for caller
        jrst    mm_alloc_aligned_return

mm_alloc_aligned_return:
        movei   0,010
        hrli    0,-010(17)
        blt     0,016
        sub     17,[011,,011]
        popj    17,

; Both allocation attempts use the same validated request registers.
mm_alloc_retry_leaf_v20261210_17:
        push    17,015
        push    17,014
        move    1,010
        move    2,011
        move    3,012
        move    4,013
        pushj   17,mm_alloc_aligned_noreclaim
        sub     17,[2,,2]
        popj    17,

; int mm_free(base,type,owner)
mm_free:
        move    5,1
        move    6,2
        move    7,3
        ; Like fit/insert and relocation, serialize MM ownership against
        ; scheduler PI6. Disk PI3/PI5 must remain available throughout
        ; the lookup and deletion: a global mask causes Type 270 DRL.
        ; Preserve a caller's existing PI6 mask and global gate.
        coni    0004,1
        cono    0004,01002
        push    17,1                   ; prior PI6 enable state
        move    1,5
        pushj   17,mm_find_base
        caml    1,mm_extent_count
        jrst    mm_free_inval
        move    4,1
        lsh     4,1
        move    2,mm_extents+1(4)
        hlrz    3,2
        andi    3,7
        came    3,6
        jrst    mm_free_inval
        hrrz    3,2
        came    3,7
        jrst    mm_free_inval
        tlne    2,03770
        jrst    mm_free_busy
        pushj   17,mm_delete
        setz    1,
        jrst    mm_free_restore_pi_v1697
mm_free_inval:
        movni   1,4
        jrst    mm_free_restore_pi_v1697
mm_free_busy:
        movni   1,5
mm_free_restore_pi_v1697:
        pop     17,2                   ; preserve exact typed result in AC1
        trne    2,000002
        cono    0004,02002
        popj    17,

; int mm_process_transfer_pinned(base,old_owner,new_owner)
; Exact pinned-process transactions. One atomic lookup/validation path.
; AC1=base, AC2=owner, AC3=size or new owner. Verify returns 0/-1;
; mutations return 0/-4/-5, and grow also -1 for insufficient space.
; AC10 selects the operation and is preserved. No new resident state.
mm_process_verify_pinned_v792:
        setz    0,
        jrst    mm_pinned_begin_v20261210_12
mm_process_transfer_pinned:
        movei   0,1
        jrst    mm_pinned_begin_v20261210_12
mm_process_shrink_pinned:
        movei   0,2
        jrst    mm_pinned_begin_v20261210_12
mm_process_grow_pinned:
        movei   0,3
mm_pinned_begin_v20261210_12:
        push    17,010
        move    010,0
        move    5,2
        move    6,3
        move    7,1
        ; Preserve the original global PI exclusion across lookup and
        ; mutation. Do not reopen PI until the transaction has finished.
        coni    0004,1
        push    17,1
        cono    0004,000400
        move    1,7
        jumpe   5,mm_pinned_inval_v20261210_12
        caile   5,0377
        jrst    mm_pinned_inval_v20261210_12
        jumpe   6,mm_pinned_inval_v20261210_12
        cain    010,1
        jrst    mm_pinned_transfer_args_v20261210_12
        trne    6,01777
        jrst    mm_pinned_inval_v20261210_12
        jumpn   010,mm_pinned_lookup_v20261210_12
        jumpe   1,mm_pinned_inval_v20261210_12
        jrst    mm_pinned_lookup_v20261210_12
mm_pinned_transfer_args_v20261210_12:
        caile   6,0377
        jrst    mm_pinned_inval_v20261210_12
        camn    5,6
        jrst    mm_pinned_inval_v20261210_12
mm_pinned_lookup_v20261210_12:
        pushj   17,mm_find_base
        caml    1,mm_extent_count
        jrst    mm_pinned_inval_v20261210_12
        lsh     1,1
        move    4,mm_extents+1(1)
        hlrz    7,4
        andi    7,7
        caie    7,MM_TYPE_PROCESS
        jrst    mm_pinned_inval_v20261210_12
        hrrz    7,4
        came    7,5
        jrst    mm_pinned_inval_v20261210_12
        move    7,4
        and     7,[MM_PIN_FIELD]
        came    7,[MM_PIN_ONE]
        jrst    mm_pinned_busy_v20261210_12
        cain    010,1
        jrst    mm_pinned_transfer_v20261210_12
        hlrz    7,mm_extents(1)
        jumpe   010,mm_pinned_verify_v20261210_12
        cain    010,3
        jrst    mm_pinned_grow_v20261210_12
        camle   6,7                    ; shrink cannot enlarge
        jrst    mm_pinned_inval_v20261210_12
mm_pinned_size_commit_v20261210_12:
        hrlm    6,mm_extents(1)
        jrst    mm_pinned_ok_v20261210_12
mm_pinned_transfer_v20261210_12:
        hrr     4,6
        movem   4,mm_extents+1(1)
        jrst    mm_pinned_ok_v20261210_12
mm_pinned_verify_v20261210_12:
        came    6,7
        jrst    mm_pinned_inval_v20261210_12
        jrst    mm_pinned_ok_v20261210_12
mm_pinned_grow_v20261210_12:
        caml    7,6                    ; already large enough
        jrst    mm_pinned_ok_v20261210_12
        hrrz    7,mm_extents(1)
        move    0,7
        add     0,6                    ; exclusive new end
        setz    2,
mm_pinned_arena_v20261210_12:
        caml    2,mm_arena_count
        jrst    mm_pinned_inval_v20261210_12
        hrrz    3,mm_arenas(2)
        caml    7,3
        jrst    mm_pinned_arena_upper_v20261210_12
        aoja    2,mm_pinned_arena_v20261210_12
mm_pinned_arena_upper_v20261210_12:
        hlrz    4,mm_arenas(2)
        add     4,3
        caml    7,4
        aoja    2,mm_pinned_arena_v20261210_12
        camle   0,4
        jrst    mm_pinned_nospace_v20261210_12
        move    2,1
        lsh     2,-1
        aoj     2,
        caml    2,mm_extent_count
        jrst    mm_pinned_size_commit_v20261210_12
        lsh     2,1
        hrrz    3,mm_extents(2)
        camle   0,3
        jrst    mm_pinned_nospace_v20261210_12
        jrst    mm_pinned_size_commit_v20261210_12
mm_pinned_busy_v20261210_12:
        movni   1,5
        jrst    mm_pinned_error_v20261210_12
mm_pinned_inval_v20261210_12:
        movni   1,4
mm_pinned_error_v20261210_12:
        jumpn   010,mm_pinned_return_v20261210_12
mm_pinned_nospace_v20261210_12:
        seto    1,
        jrst    mm_pinned_return_v20261210_12
mm_pinned_ok_v20261210_12:
        setz    1,
mm_pinned_return_v20261210_12:
        pop     17,2                   ; AC1 retains exact return status
        trne    2,000200
        cono    0004,000200
        pop     17,010
        popj    17,

; AC1=base, AC2=+1/-1. Shared pin adjustment.
mm_pin_adjust:
        move    6,2
        move    5,1                    ; preserve base across PI snapshot
        ; An interrupt-side MM free or another pin update must not occur
        ; between locating a descriptor and publishing its new pin count.
        coni    0004,1
        push    17,1                   ; exact prior PI enable state
        cono    0004,000400             ; disable global PI
        move    1,5
        pushj   17,mm_find_base
        caml    1,mm_extent_count
        jrst    mm_pin_inval
        lsh     1,1
        move    4,mm_extents+1(1)
        jumpg   6,mm_pin_add
        tlne    4,03770
        jrst    mm_pin_sub
mm_pin_inval:
        movni   1,4
        jrst    mm_pin_restore_pi_v1698
mm_pin_add:
        move    5,4
        and     5,[MM_PIN_FIELD]
        came    5,[MM_PIN_FIELD]
        jrst    mm_pin_add_ok
        movni   1,5
        jrst    mm_pin_restore_pi_v1698
mm_pin_add_ok:
        add     4,[MM_PIN_ONE]
        movem   4,mm_extents+1(1)
        setz    1,
        jrst    mm_pin_restore_pi_v1698
mm_pin_sub:
        sub     4,[MM_PIN_ONE]
        movem   4,mm_extents+1(1)
        setz    1,
mm_pin_restore_pi_v1698:
        jrst    mm_restore_global_v20261210_17

mm_pin:
        movei   2,1
        jrst    mm_pin_adjust

mm_unpin:
        seto    2,
        jrst    mm_pin_adjust

        .bss
mm_arenas:
        .block  MM_MAX_ARENAS
mm_core_words:
        .block  1
mm_extent_count:
        .block  1
mm_arena_count:
        .block  1
        .data
mm_extent_capacity:
        .word   MM_BOOT_DEFAULT_EXTENTS
