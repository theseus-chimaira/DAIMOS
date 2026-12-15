/*
 * @file proc_packed.h
 * @brief RAW suffix allocation descriptor and storage states.
 *
 * The storage-state tags below are used by the current runtime map.
 * The two-word staging descriptor/API must not be confused with the
 * production packed span and MM ownership used by RAW PURE.
 */
#ifndef DAIMOS_PROC_PACKED_H
#define DAIMOS_PROC_PACKED_H

#include "mm.h"

/* Packed extents belong to their process slot and need no APR alignment. */
#define PROC_PACKED_MM_TYPE MM_TYPE_PACKED_PROCESS

/*
 * Two-word inactive-process payload descriptor.  The separate lifecycle
 * discriminator is mandatory: neither a zero VM base nor a swap-record value
 * identifies the storage type safely.
 *
 * span: LH retained word count, RH physical MM base.
 * layout: LH first retained writable word, RH logical writable word count.
 *
 * This descriptor describes one contiguous writable suffix. Its
 * offsets are logical process offsets, not physical addresses.
 */
struct proc_packed {
        kword_t span;
        kword_t layout;
};

/*
 * Staging-only allocation API. The caller owns DESCRIPTOR and must keep it
 * unpublished until the entire eviction transaction succeeds. These calls
 * do not alter process residency or legacy swap records.
 */
int proc_packed_reserve(unsigned int slot, kword_t encoded_words,
    kword_t logical_offset, kword_t decoded_words,
    struct proc_packed *descriptor);
int proc_packed_release_storage(unsigned int slot,
    struct proc_packed *descriptor);

#define PROC_PACKED_SPAN(base, words) \
        ((((kword_t)(words) & MM_HALF_MASK) << 18U) | \
         ((kword_t)(base) & MM_HALF_MASK))
#define PROC_PACKED_BASE(p) ((p)->span & MM_HALF_MASK)
#define PROC_PACKED_WORDS(p) (((p)->span >> 18U) & MM_HALF_MASK)
#define PROC_PACKED_OFFSET(p) (((p)->layout >> 18U) & MM_HALF_MASK)
#define PROC_PACKED_DECODED(p) ((p)->layout & MM_HALF_MASK)

/* Runtime storage-state tag, stored outside the overloaded swap record. */
#define PROC_STORAGE_RESIDENT 0U
#define PROC_STORAGE_DISK     1U
#define PROC_STORAGE_PACKED   2U

/*
 * A nonresident RAW PURE process must retain:
 * - stable u-area containing saved registers and PURE executable backing;
 * - an MM_TYPE_PACKED_PROCESS extent owned by its process slot;
 * - a packed span (RH physical base, LH retained word count).
 *
 * The overloaded proc_swap_records[slot].state is not a storage-type
 * discriminator. Interpret a packed span only with the separately
 * validated storage map and exact MM owner. A packed process may not
 * be dispatched or released through the ordinary disk-swap path.
 */
#endif
