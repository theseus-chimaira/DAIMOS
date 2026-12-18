/*
 * @file proc_packed_lifetime.c
 * @brief Checked ownership and teardown of per-slot packed MM descriptors.
 *
 * The packed registry is allocated only when the packed lifecycle is enabled.
 * No global 256-slot descriptor array or reclaim-time allocation is used.
 */
#include "proc_packed_lifetime.h"
#include "proc.h"
#include "vm_pdp6.h"

/** @brief Check packed descriptor geometry and exact physical MM type, base, size and slot owner. */
static int
proc_packed_owned(unsigned int slot, const struct proc_packed *d)
{
        int i;
        kword_t base;
        kword_t words;

        if (!d || !d->span || !d->layout)
                return 0;
        base = PROC_PACKED_BASE(d);
        words = PROC_PACKED_WORDS(d);
        if (!base || !words || !PROC_PACKED_DECODED(d) ||
            PROC_PACKED_OFFSET(d) > MM_HALF_MASK - PROC_PACKED_DECODED(d))
                return 0;
        for (i = 0; i < mm_extent_count; ++i) {
                const struct mm_extent *e = &mm_extents[i];
                if (MM_EXTENT_BASE(e) == base)
                        return MM_EXTENT_WORDS(e) == words &&
                            MM_EXTENT_TYPE(e) == MM_TYPE_PACKED_PROCESS &&
                            MM_EXTENT_OWNER(e) == slot;
        }
        return 0;
}

/** @brief Publish a dense descriptor registry only after validating the supplied zeroed storage. */
int
proc_packed_registry_init(struct proc_packed_registry *registry,
    struct proc_packed *entries, unsigned int slots)
{
        unsigned int i;

        if (!registry || !entries || registry->entries || registry->slots ||
            slots < PROC_MIN_SLOTS || slots > PROC_MAX_SLOTS)
                return MM_ERR_INVAL;
        for (i = 0U; i < slots; ++i) {
                if (entries[i].span || entries[i].layout)
                        return MM_ERR_INVAL;
        }
        registry->entries = entries;
        registry->slots = slots;
        return MM_OK;
}

/** @brief Return the dense entry for a valid slot in PACKED mode, or null. */
struct proc_packed *
proc_packed_registry_get(struct proc_packed_registry *registry,
    unsigned int slot)
{
        if (!registry || !registry->entries || !proc_table || slot == 0U ||
            slot >= registry->slots ||
            proc_storage_get(&proc_storage_runtime, slot) !=
                PROC_STORAGE_PACKED)
                return 0;
        return &registry->entries[slot];
}

/** @brief Copy a prepared descriptor into an empty entry after exact ownership and transition checks. */
int
proc_packed_registry_publish(struct proc_packed_registry *registry,
    unsigned int slot, const struct proc_packed *prepared)
{
        struct proc_packed *entry;
        struct proc *p;

        entry = proc_packed_registry_get(registry, slot);
        if (!entry || !prepared || entry->span || entry->layout ||
            !proc_packed_owned(slot, prepared))
                return MM_ERR_INVAL;
        p = &proc_table[slot];
        if (!PROC_TRANSITION(p) || VM_PDP6_BASE(p) != 0UL)
                return MM_ERR_BUSY;
        *entry = *prepared;
        return MM_OK;
}

/** @brief Release the PACKED extent under lifecycle exclusion, then clear the entry and change its storage mode. */
int
proc_packed_registry_discard(struct proc_packed_registry *registry,
    unsigned int slot)
{
        struct proc_packed *entry;
        struct proc *p;
        int rc;

        entry = proc_packed_registry_get(registry, slot);
        if (!entry || !proc_packed_owned(slot, entry))
                return MM_ERR_INVAL;
        p = &proc_table[slot];
        if (!PROC_TRANSITION(p) || VM_PDP6_BASE(p) != 0UL)
                return MM_ERR_BUSY;
        rc = mm_free(PROC_PACKED_BASE(entry), MM_TYPE_PACKED_PROCESS, slot);
        if (rc != MM_OK)
                return rc;
        /* After a successful MM free, no fallible operation remains. */
        entry->span = 0UL;
        entry->layout = 0UL;
        return proc_storage_change(&proc_storage_runtime, slot,
            PROC_STORAGE_PACKED, PROC_STORAGE_RESIDENT) == 0 ?
            MM_OK : MM_ERR_BUSY;
}
