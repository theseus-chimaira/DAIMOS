/* MM extent descriptors are authoritative for physical packed storage.
 * Every call requires exclusive access to process lifecycle / MM metadata.
 */
#include "proc_packed_mm_registry.h"
#include "proc.h"
#include "vm_pdp6.h"

/** @brief Find the one valid PACKED_PROCESS extent owned by a slot; reject duplicates or absent geometry. */
static int
packed_extent(unsigned int slot, struct proc_packed *d)
{
        int i;
        int found = 0;
        for (i = 0; i < mm_extent_count; ++i) {
                const struct mm_extent *e = &mm_extents[i];
                if (MM_EXTENT_TYPE(e) == MM_TYPE_PACKED_PROCESS &&
                    MM_EXTENT_OWNER(e) == slot) {
                        if (found || !MM_EXTENT_WORDS(e) ||
                            !MM_EXTENT_BASE(e))
                                return MM_ERR_INVAL;
                        d->span = e->span;
                        found = 1;
                }
        }
        return found ? MM_OK : MM_ERR_INVAL;
}

/** @brief Initialize the bounded sparse MM-authoritative layout registry from empty caller storage. */
int
proc_packed_mm_init(struct proc_packed_mm_registry *registry,
    struct proc_packed_mm_entry *entries, unsigned int capacity)
{
        unsigned int i;
        if (!registry || !entries || registry->entries || registry->capacity ||
            !capacity || capacity >= PROC_MAX_SLOTS)
                return MM_ERR_INVAL;
        for (i = 0; i < capacity; ++i)
                if (entries[i].slot || entries[i].layout)
                        return MM_ERR_INVAL;
        registry->entries = entries;
        registry->capacity = capacity;
        return MM_OK;
}

/** @brief Reconstruct the packed descriptor from one matching layout entry and its authoritative MM span. */
int
proc_packed_mm_lookup(const struct proc_packed_mm_registry *registry,
    unsigned int slot, struct proc_packed *result)
{
        unsigned int i;
        struct proc_packed d;
        int found = 0;
        if (!result || !registry || !registry->entries || !proc_table ||
            slot == 0U || slot >= proc_storage_runtime.slots ||
            proc_storage_get(&proc_storage_runtime, slot) !=
                PROC_STORAGE_PACKED)
                return MM_ERR_INVAL;
        for (i = 0U; i < registry->capacity; ++i) {
                if (registry->entries[i].slot != slot)
                        continue;
                if (found)
                        return MM_ERR_INVAL;
                found = 1;
                d.span = 0UL;
                d.layout = registry->entries[i].layout;
                if (!PROC_PACKED_DECODED(&d) ||
                    PROC_PACKED_OFFSET(&d) >
                    MM_HALF_MASK - PROC_PACKED_DECODED(&d) ||
                    packed_extent(slot, &d) != MM_OK)
                        return MM_ERR_INVAL;
                *result = d;
        }
        return found ? MM_OK : MM_ERR_INVAL;
}

/** @brief Publish layout and slot into a free entry after matching the sole MM owner and process transition. */
int
proc_packed_mm_publish(struct proc_packed_mm_registry *registry,
    unsigned int slot, const struct proc_packed *prepared)
{
        unsigned int i;
        struct proc_packed d;
        struct proc_packed_mm_entry *free_entry = 0;
        if (!registry || !registry->entries || !prepared || !proc_table ||
            slot == 0U || slot >= proc_storage_runtime.slots ||
            proc_storage_get(&proc_storage_runtime, slot) !=
                PROC_STORAGE_PACKED ||
            !PROC_TRANSITION(&proc_table[slot]) ||
            VM_PDP6_BASE(&proc_table[slot]) ||
            !PROC_PACKED_DECODED(prepared) ||
            PROC_PACKED_OFFSET(prepared) >
                MM_HALF_MASK - PROC_PACKED_DECODED(prepared) ||
            packed_extent(slot, &d) != MM_OK ||
            d.span != prepared->span)
                return MM_ERR_INVAL;
        for (i = 0U; i < registry->capacity; ++i) {
                if (registry->entries[i].slot == slot)
                        return MM_ERR_INVAL;
                if (!registry->entries[i].slot && !free_entry)
                        free_entry = &registry->entries[i];
        }
        if (!free_entry)
                return MM_ERR_DESCRIPTORS;
        free_entry->layout = prepared->layout;
        free_entry->slot = slot;
        return MM_OK;
}

/** @brief Free the exact MM extent first; only on success clear its mode bits and sparse entry. */
int
proc_packed_mm_discard(struct proc_packed_mm_registry *registry,
    unsigned int slot)
{
        struct proc_packed d;
        struct proc_packed_mm_entry *entry = 0;
        unsigned int i;
        unsigned int shift;
        kword_t mask;
        kword_t *word;
        int rc;
        if (!registry || proc_packed_mm_lookup(registry, slot, &d) !=
            MM_OK || !PROC_TRANSITION(&proc_table[slot]) ||
            VM_PDP6_BASE(&proc_table[slot]))
                return MM_ERR_INVAL;
        for (i = 0U; i < registry->capacity; ++i)
                if (registry->entries[i].slot == slot) {
                        entry = &registry->entries[i];
                        break;
                }
        if (!entry)
                return MM_ERR_INVAL;
        rc = mm_free(PROC_PACKED_BASE(&d), MM_TYPE_PACKED_PROCESS, slot);
        if (rc != MM_OK)
                return rc;
        shift = (slot % PROC_STMAP_SLOTS_WORD) * 2U;
        word = &proc_storage_runtime.words[
            slot / PROC_STMAP_SLOTS_WORD];
        mask = (kword_t)3UL << shift;
        *word &= ~mask;
        entry->layout = 0UL;
        entry->slot = 0UL;
        return MM_OK;
}
