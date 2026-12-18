/**
 * @file proc_swap_boot.c
 * @brief Transient boot allocation of the compact process swap-record table.
 *
 * The table size follows the runtime process-slot count selected after memory
 * discovery. Its storage survives KINIT in kernel-dynamic managed core; this
 * compilation unit itself is reclaimable boot code.
 */
#include "proc_swap.h"
#include "fs_mres.h"
#include "mm.h"
#include "blockset_mres.h"
#include "bstore.h"
#include "proc_storage_map.h"
#include "bcache.h"

#define PROC_SWAP_MM_OWNER 4U
#define SWAP_PERSIST_MAGIC   055464663UL
#define SWAP_PERSIST_VERSION 1UL
#define MEMFS_SNAPSHOT_VERSION 2UL

/** @brief Reserve a valid persistent MEMFS snapshot's terminal BACKSTORE block run before swap can allocate it. */
static int
proc_swap_reserve_persistent(kword_t blocks)
{
        kword_t *h;
        kword_t b;
        kword_t mask;
        unsigned int bit;
        unsigned int word;
        kword_t last;

        if (blocks == 0UL)
                return 0;
        /* BACKSTORE writes into the filesystem's shared block workspace.
         * Invalidate its clean-cache tag before the direct read; otherwise
         * a subsequent TSFS/DTFS metadata lookup may accept stale contents
         * as a cached DECtape block.  The independent cache slot stays valid.
         */
        bcache_workspace_invalidate();
        h = fs_block_workspace;
        last = blocks - 1UL;
        if (backstore_read(last, 1UL, h) != 0)
                return 0;
        /* v1480: MEMFS snapshot v2 retains the v1 four-word range header.
         * Reserve that exact run at KINIT too: otherwise early swap
         * allocations may overwrite committed snapshot sectors before
         * MOUNTALL can restore the MEMFS namespace. */
        if (h[0] != SWAP_PERSIST_MAGIC ||
            (h[1] != SWAP_PERSIST_VERSION &&
            h[1] != MEMFS_SNAPSHOT_VERSION))
                return 0;
        if (h[2] >= blocks || h[3] == 0UL || h[3] > blocks - h[2] ||
            h[2] + h[3] != blocks)
                return 0;
        for (b = h[2]; b < blocks; ++b) {
                word = (unsigned int)(b / 36UL);
                bit = (unsigned int)(b % 36UL);
                mask = (kword_t)1U << bit;
                backstore_bitmap[word] |= mask;
        }
        backstore_blocks_used += h[3];
        return 0;
}

/** Allocate, zero, and publish the per-slot swap-record table. */
int
proc_swap_boot_init(unsigned int slots)
{
        kword_t base;
        kword_t blocks;
        kword_t words;
        kword_t *wp;
        unsigned int bitmap_words;

        if (proc_swap_records != 0 || proc_storage_runtime.words != 0 ||
            slots == 0U || slots > PROC_MAX_SLOTS)
                return -1;
        blocks = backstore_blocks;
        if (blocks == 0UL)
                blocks = backing_region_blocks();
        /* A device-free TSFS boot still needs per-process executable
         * backing and packed storage modes, but no BACKSTORE bitmap.
         * Keep this KINIT-only path independent of optional MRES exports. */
        bitmap_words = blocks != 0UL ? backstore_bitmap_words(blocks) : 0U;
        words = (kword_t)slots * (kword_t)PROC_SWAP_RECORD_WORDS +
            (kword_t)bitmap_words +
            (kword_t)PROC_STORAGE_MAP_WORDS(slots);
        if (mm_alloc(words, MM_TYPE_KERNEL_DYNAMIC, PROC_SWAP_MM_OWNER,
            MM_ALLOC_LOW, &base) != MM_OK)
                return -1;
        wp = (kword_t *)(unsigned long)base;
        fs_zero_words(wp, (unsigned int)words);
        proc_swap_records = (struct proc_swap_record *)(unsigned long)base;
        if (blocks != 0UL)
                backstore_init(wp + slots * PROC_SWAP_RECORD_WORDS, blocks);
        else {
                /* Clear stale backing publication without calling the
                 * optional allocator. All four words remain authoritative. */
                backstore_bitmap = 0;
                backstore_blocks = 0UL;
                backstore_blocks_used = 0UL;
                backstore_enabled = 0U;
        }
        /* KINIT zeroed the entire extent; initial mode is RESIDENT. */
        proc_storage_runtime.words =
            wp + slots * PROC_SWAP_RECORD_WORDS + bitmap_words;
        proc_storage_runtime.slots = slots;
        if (proc_swap_reserve_persistent(blocks) != 0)
                return -1;
        proc_swap_blocks_used = 0UL;
        return 0;
}
