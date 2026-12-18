/* Boot-only MM allocation for dense or sparse packed descriptor metadata.
 * Ownership belongs to this allocator, not to the process being packed.
 * KINIT code may be reclaimed; the published layout and extent persist.
 */
#include "proc_packed_boot.h"
#include "fs_mres.h"
#include "proc.h"

#define PROC_PACKED_BOOT_OWNER 5U

struct proc_packed_layout proc_packed_runtime;

/** @brief Plan and allocate zeroed packed metadata for the selected slot count and budget before publishing the layout. */
int
proc_packed_boot_prepare(unsigned int slots,
    unsigned int simultaneous_packed, unsigned int budget_words)
{
        kword_t base;
        kword_t *words;
        unsigned int format;
        unsigned int required;
        int rc;

        if (proc_packed_runtime.words ||
            proc_packed_runtime.slots ||
            proc_packed_runtime.capacity || slots != proc_slots ||
            proc_storage_runtime.slots != slots ||
            !proc_storage_runtime.words)
                return MM_ERR_INVAL;
        rc = proc_packed_layout_plan(slots, simultaneous_packed,
            budget_words, &format, &required);
        if (rc != MM_OK)
                return rc;
        rc = mm_alloc((kword_t)required, MM_TYPE_KERNEL_DYNAMIC,
            PROC_PACKED_BOOT_OWNER, MM_ALLOC_LOW, &base);
        if (rc != MM_OK)
                return rc;
        words = (kword_t *)(unsigned long)base;
        fs_zero_words(words, required);
        rc = proc_packed_layout_init(&proc_packed_runtime,
            words, slots, simultaneous_packed, format);
        if (rc != MM_OK) {
                /* The runtime descriptor remains entirely unpublished. */
                (void)mm_free(base, MM_TYPE_KERNEL_DYNAMIC,
                    PROC_PACKED_BOOT_OWNER);
                return rc;
        }
        return MM_OK;
}

/** @brief Release an empty boot-owned layout; refuse live entries and preserve the layout if MM refuses release. */
int
proc_packed_boot_abort(void)
{
        unsigned int i;
        unsigned int words;
        kword_t base;
        int rc;

        if (!proc_packed_runtime.words)
                return MM_ERR_INVAL;
        words = proc_packed_runtime.format ==
            PROC_PACKED_LAYOUT_DENSE ?
            proc_packed_runtime.slots :
            2U * proc_packed_runtime.capacity;
        for (i = 0U; i < words; ++i)
                if (proc_packed_runtime.words[i])
                        return MM_ERR_BUSY;
        base = (kword_t)(unsigned long)proc_packed_runtime.words;
        rc = mm_free(base, MM_TYPE_KERNEL_DYNAMIC,
            PROC_PACKED_BOOT_OWNER);
        if (rc != MM_OK)
                return rc;
        proc_packed_runtime.words = 0;
        proc_packed_runtime.slots = 0U;
        proc_packed_runtime.capacity = 0U;
        proc_packed_runtime.format = 0U;
        return MM_OK;
}
