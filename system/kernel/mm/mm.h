/**
 * @file mm.h
 * @brief DAIMOS contiguous physical-core allocator interface.
 *
 * PDP-6 has relocation/protection hardware but no paged MMU. DAIMOS therefore
 * allocates contiguous physical extents and moves stopped process images when
 * fragmentation prevents an otherwise affordable allocation. Free space is
 * represented by gaps between sorted allocated extents inside up to three
 * managed arenas.
 *
 * This is a contiguous-core allocator, not an abstract page-frame manager.
 * Its two-word descriptor has an 18-bit physical base. Preserve it for the
 * existing PDP-6 KCORE and contiguous device/kernel allocations; do not
 * widen it or force page-sized allocations for a hypothetical paged machine.
 * Noncontiguous user mappings and wider physical frame identity belong to
 * that machine's VM backend, not to this descriptor layout.
 *
 * Architecture boundary v1605: the two-word descriptor encodes an 18-bit
 * physical base. This format remains valid for the current PDP-6/KA10
 * contiguous-core implementation, but cannot describe the KI10's 22-bit
 * page-frame addresses. A KI10 port should retain contiguous low-core
 * allocation for KCORE/MRES/device workspaces and add a separate user-page
 * frame allocator. Do not enlarge this hot descriptor or change PDP-6
 * extent alignment in anticipation of paging.
 */
#ifndef DAIMON_MM_H
#define DAIMON_MM_H

#include "kcore.h"

/**
 * Maximum descriptor capacity selected by the 256K process-slot policy.
 * Actual PDP-6 backing is reserved by KINIT after linked KCORE, not here.
 * A process generally needs user-VM and u-area extents. Keep eight more
 * entries for ordinary non-process and transient allocations.
 */
#define MM_MAX_EXTENTS         136
#define MM_BOOT_DEFAULT_EXTENTS 32
/** Maximum disjoint managed physical arenas needed during/after KINIT. */
#define MM_MAX_ARENAS           3

#define MM_TYPE_FREE            0U
#define MM_TYPE_PROCESS         1U
#define MM_TYPE_MODULE          2U
#define MM_TYPE_KERNEL_DYNAMIC  3U
/**
 * Evicted writable state stored in core, not a runnable APR process image.
 * The no-reclaim allocator accepts this fourth defined MM type
 * (v1659 fix). Reserved type values 5..7 remain invalid.
 * v1609 accepts exact terminal cleanup of a PACKED_PROCESS owner.
 * RAW PURE creation/restore is an opt-in MRES with scoped native
 * and guest acceptance; the default remains OFF. Mutable-memory
 * compression is retired. See current TODO.MD for release gates.
 * In particular, mm_compact() must not treat it as a movable VM extent:
 * relocation of packed data requires updating the owner's packed descriptor.
 */
#define MM_TYPE_PACKED_PROCESS  4U

#define MM_ALLOC_LOW            0U
#define MM_ALLOC_HIGH           1U

#define MM_OK                    0
/* Retryable pressure results are deliberately contiguous: -1 through -3. */
#define MM_ERR_NOMEM           -1
#define MM_ERR_FRAGMENTED      -2
#define MM_ERR_DESCRIPTORS     -3
#define MM_ERR_INVAL           -4
#define MM_ERR_BUSY            -5

#define MM_HALF_MASK            0777777UL
#define MM_TYPE_SHIFT           18U
#define MM_TYPE_MASK            07UL
#define MM_PIN_SHIFT            21U
#define MM_PIN_MASK             0377UL
#define MM_PIN_FIELD_MASK       ((kword_t)MM_PIN_MASK << MM_PIN_SHIFT)
#define MM_OWNER_MASK           MM_HALF_MASK

struct mm_extent {
        kword_t span;           /**< LH size, RH physical base. */
        kword_t meta;           /**< LH pins/type, RH owner id. */
};


extern struct mm_extent mm_extents[MM_MAX_EXTENTS];
extern unsigned int mm_extent_capacity;
extern kword_t mm_arenas[MM_MAX_ARENAS];
extern kword_t mm_core_words;
extern int mm_extent_count;
extern int mm_arena_count;

/** Initialize MM bookkeeping before boot-time arenas are published. */
void mm_boot_init(kword_t core_words);
/** Add one free physical boot range, merging adjacent arenas. */
int mm_add_free(kword_t base, kword_t words);
/** Allocate an unaligned contiguous physical extent. */
int mm_alloc(kword_t words, unsigned int type, unsigned int owner,
    unsigned int preference, kword_t *basep);
/** Allocate with a power-of-two physical alignment requirement. */
int mm_alloc_aligned(kword_t words, kword_t alignment, unsigned int type,
    unsigned int owner, unsigned int preference, kword_t *basep);
/** Free one exact allocated extent after owner/type/pin validation. */
int mm_free(kword_t base, unsigned int type, unsigned int owner);
/** Transfer exactly-once pinned process extent ownership between slots.
 * Caller holds process lifecycle exclusion; pin stays held on success.
 * No physical movement, resizing or allocation occurs. */
int mm_process_transfer_pinned(kword_t base, unsigned int old_owner,
    unsigned int new_owner);
/** Shrink an exactly-once pinned process extent without moving its base.
 * The released high-address tail becomes an implicit free MM gap.
 * The caller must exclude process execution and MM compaction. */
int mm_process_shrink_pinned(kword_t base, unsigned int owner,
    kword_t new_words);
/** Grow a once-pinned process extent only into an adjacent free arena gap. */
int mm_process_grow_pinned(kword_t base, unsigned int owner,
    kword_t new_words);
/** Increment an extent's physical pin count. */
int mm_pin(kword_t base);
/** Decrement an extent's physical pin count. */
int mm_unpin(kword_t base);
/** Return nonzero when the extent beginning at base is physically pinned. */
int mm_is_pinned(kword_t base);
/** Compact movable process extents until an aligned request can fit.
 * Returns MM_ERR_BUSY if an otherwise eligible owner refuses relocation
 * and no other candidate succeeds, or MM_ERR_INVAL for an invalid move.
 * Neither error authorizes swapping other owners to hide the failure. */
int mm_compact(kword_t words, kword_t alignment);
/** Return the largest currently contiguous free run. */
kword_t mm_largest_free(void);

#define MM_ARENA_BASE(a) ((a) & MM_HALF_MASK)
#define MM_ARENA_WORDS(a) (((a) >> 18U) & MM_HALF_MASK)

#define MM_EXTENT_BASE(e) ((e)->span & MM_HALF_MASK)
#define MM_EXTENT_WORDS(e) (((e)->span >> 18U) & MM_HALF_MASK)
#define MM_EXTENT_OWNER(e) ((unsigned int)((e)->meta & MM_OWNER_MASK))
#define MM_EXTENT_TYPE(e) \
        ((unsigned int)(((e)->meta >> MM_TYPE_SHIFT) & MM_TYPE_MASK))
#define MM_EXTENT_PINS(e) \
        ((unsigned int)(((e)->meta >> MM_PIN_SHIFT) & MM_PIN_MASK))
#define MM_EXTENT_PINNED(e)     (((e)->meta & MM_PIN_FIELD_MASK) != 0UL)

#endif
