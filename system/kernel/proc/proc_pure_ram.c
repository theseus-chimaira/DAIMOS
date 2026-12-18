/**
 * @file proc_pure_ram.c
 * @brief Zero-copy PURE prefix release and registry-free RAM restore.
 *
 * The MM extent table is authoritative. The existing two-bit storage
 * mode distinguishes resident from inactive RAM; a RAW mutable suffix
 * is recovered by exact owner/type/word-count matching. The PURE skip
 * boundary is derivable from the saved backing and original VM size.
 * No second registry, compression, disk allocator or temporary suffix
 * allocation is needed. MM rebases the existing pinned process extent to
 * its high-address writable suffix without copying a single data word.
 *
 * v1611: DROP is linked only in the explicit experimental swapless MRES.
 * Default KCORE and the accepted disk-swap profile remain unaffected.
 */
#include "proc_pure_ram.h"
#include "proc_swap.h"
#include "proc_storage_map.h"
#include "vm_pdp6.h"
#include "exec.h"
#include "mm_internal.h"
#include "mm_pure_rebase.h"
#include "fs_mres.h"
#include "dtfs_media.h"
#include "dtfs.h"
#include "d6fs_provider.h"
#include "proc_pure_lifecycle.h"
#include "proc_pure_admit.h"
#include "vm_pdp6_pure_range.h"
#ifdef DAIMOS_PURE_ZERO_TAIL
#include "proc_pure_zero_tail.h"
#endif

#if !defined(DAIMOS_SWAPLESS_PURE_RAM) || \
    DAIMOS_SWAPLESS_PURE_RAM != 1
#error proc_pure_ram_requires_swapless_build
#endif

#ifdef DAIMOS_TEST_HOST_WORD_ADDR
#define PRAM_PTR(x) ((kword_t *)(unsigned long)((x) * sizeof(kword_t)))
#else
#define PRAM_PTR(x) ((kword_t *)(unsigned long)(x))
#endif

/* Reuse the already linked assembler's exact two-bit mode operations. */
extern int proc_storage_expect(unsigned int, unsigned int);
extern int proc_storage_publish(unsigned int, unsigned int,
    unsigned int);
extern void proc_swap_storage_invariant(void);
extern kword_t mach_pi_disable(void);
extern void mach_pi_restore(kword_t saved);

#ifdef DAIMOS_TEST_HOST_WORD_ADDR
#define PPL_PTR(x) ((kword_t *)(unsigned long)((x) * sizeof(kword_t)))
#else
#define PPL_PTR(x) ((kword_t *)(unsigned long)(x))
#endif

/* Static: no new exported API, heap state, or forced runtime dispatch. */
static int
pure_life_prepare(unsigned int slot, unsigned int action,
    struct proc **pp, kword_t *backingp, kword_t *wordsp)
{
        struct proc *p;
        kword_t *u;

        if (!slot || action > PURE_LIFE_RESTORE ||
            !proc_table || !proc_swap_records ||
            !proc_storage_runtime.words ||
            slot >= proc_storage_runtime.slots)
                return MM_ERR_INVAL;
        p = &proc_table[slot];
        if (!PROC_TRANSITION(p) || !PROC_HAS_UAREA(p) ||
            !PROC_UAREA_BASE(p) ||
            (action == PURE_LIFE_TERMINAL &&
             PROC_STATE(p) == PROC_FREE) ||
            (action != PURE_LIFE_TERMINAL &&
             PROC_STATE(p) != PROC_SLEEP &&
             PROC_STATE(p) != PROC_STOP &&
             !(action == PURE_LIFE_RESTORE &&
               PROC_STATE(p) == PROC_SRUN &&
               proc_current_slot == 0UL)))
                return MM_ERR_INVAL;
        u = PPL_PTR(PROC_UAREA_BASE(p));
        if (action != PURE_LIFE_TERMINAL &&
            (u[PROC_FDCTL_OFFSET] &
            (PROC_USER_MAP_BIT | PROC_FATAL_CLOSE_BIT)))
                return MM_ERR_BUSY;
        *pp = p;
        *backingp = proc_swap_records[slot].state;
        *wordsp = VM_SPACE_WORDS(p);
        return MM_OK;
}

/* PI-excluded proof of a sole user extent. A zero expected base permits
 * discovery only before a transaction starts. The shared MM proof
 * checks every range before this scan. MODULE and KERNEL_DYNAMIC use
 * independent owner namespaces.
 */
kword_t
proc_pure_owner(unsigned int slot, unsigned int type,
    kword_t base, kword_t words, unsigned int pins)
{
        int i;
        kword_t found = 0UL;

        if (!words || mm_pure_table() != MM_OK)
                return 0UL;
        for (i = 0; i < mm_extent_count; ++i) {
                const struct mm_extent *e = &mm_extents[i];
                unsigned int kind = MM_EXTENT_TYPE(e);
                kword_t start = MM_EXTENT_BASE(e);
                kword_t size = MM_EXTENT_WORDS(e);

                if (MM_EXTENT_OWNER(e) != slot ||
                    kind == MM_TYPE_MODULE || kind == MM_TYPE_KERNEL_DYNAMIC)
                        continue;
                if (found || kind != type || size != words ||
                    MM_EXTENT_PINS(e) != pins || (base && base != start))
                        return 0UL;
                found = start;
        }
        return found;
}

/*
 * Caller already holds the process transition. The live executable
 * backing guard is supplied by proc_swap_attach and the resident/
 * nonresident guard scan. No new kernel word is needed.
 */
int
proc_pure_prepare(unsigned int slot, unsigned int action,
    struct proc **pp, kword_t *backingp, kword_t *wordsp,
    kword_t *skipp)
{
        struct proc *p;
        kword_t backing, words, skip;
        int rc;

        rc = pure_life_prepare(slot, action, &p, &backing,
            &words);
        if (rc != MM_OK)
                return rc;
        if (action != PURE_LIFE_TERMINAL) {
                rc = pure_admit_source(p, backing);
                if (rc != MM_OK)
                        return rc;
        }
        rc = pdp6_pure_skip(backing, words, &skip);
        if (rc != MM_OK)
                return rc;
        *pp = p;
        *backingp = backing;
        *wordsp = words;
        *skipp = skip;
        return MM_OK;
}

/** @brief Publish the expected storage-mode transition or halt on an impossible mismatch. */
static void
pram_publish(unsigned int slot, unsigned int before, unsigned int after)
{
        if (proc_storage_publish(slot, before, after) != 0)
                proc_swap_storage_invariant();
}

/* Existing mount-owned state only. These pointers are published by KINIT
 * and retired by VFS; no provider dispatch or physical I/O here. */
extern kword_t *dtfs_media_base, *tsfs_file_shape_base;
extern kword_t *tsfs_extent_media_base, *d6fs_reader_slots_base;
extern int fs_mres_no_service(void);

/* Called with PI excluded, after ordinary backing admission. A known
 * unavailable source must not cost the only resident copy of its text.
 * A healthy publication is not proof of physical media continuity. */
static int
pram_drop_available(kword_t backing, const kword_t *u)
{
        unsigned int mount, provider;
        kword_t service, media;
        vnode_t root;

        mount = (unsigned int)((backing >> PROC_SWAP_MOUNT_SHIFT) &
            PROC_SWAP_MOUNT_MASK);
        if (u[PROC_CRED_OFFSET] & PROC_SWAP_MOUNT_EXT_BIT)
                mount |= 020U;
        provider = (unsigned int)((u[PROC_CRED_OFFSET] &
            PROC_SWAP_PROVIDER_MASK) >> PROC_SWAP_PROVIDER_SHIFT);
        /* Recheck the binding inside the same PI window as rebase. */
        if (!vfs_mount_root_base || mount >= vfs_mount_limit)
                return 0;
        root = vfs_mount_root_base[mount];
        if (VFS_PROVIDER(root) != provider || VFS_MOUNT_ID(root) != mount + 1U)
                return 0;
        switch (provider) {
        case MEMFS_PROVIDER:
                service = fs_memfs_service_jump;
                break;
        case DTFS_PROVIDER:
                if (!dtfs_media_base || !tsfs_file_shape_base ||
                    !tsfs_file_shape_base[mount])
                        return 0;
                media = dtfs_media_base[mount];
                if (!(media & DTFS_MEDIA_DURABLE) ||
                    (media & (DTFS_MEDIA_RD_SUSPECT |
                    DTFS_MEDIA_WR_UNCERT | DTFS_MEDIA_QUIESCING)))
                        return 0;
                if ((media & DTFS_MEDIA_INTENT_ARMED) && vfs_readonly(root))
                        return 0;
                service = fs_dtfs_service_jump;
                break;
        case D6FS_PROVIDER:
                if (!d6fs_reader_slots_base || !d6fs_reader_slots_base[mount] ||
                    !dtfs_media_base || !tsfs_file_shape_base ||
                    !tsfs_extent_media_base || dtfs_media_base[mount] ||
                    !(tsfs_file_shape_base[mount] | tsfs_extent_media_base[mount]))
                        return 0;
                service = fs_d6fs_service_jump;
                break;
        case TSFS_PROVIDER:
                if (!dtfs_media_base || !tsfs_file_shape_base ||
                    !tsfs_extent_media_base || !dtfs_media_base[mount] ||
                    !tsfs_file_shape_base[mount] || !tsfs_extent_media_base[mount] ||
                    (tsfs_file_shape_base[mount] & TSFS_MEDIA_SUSPECT))
                        return 0;
                service = fs_tsfs_service_jump;
                break;
        default:
                return 0;
        }
        /* MINIT and module relocation publish a plain JRST, while an
         * absent service points at the resident refusing fallback. */
        return (service >> 18U) == 0254000UL &&
            (service & MM_HALF_MASK) &&
            (service & MM_HALF_MASK) != (kword_t)(unsigned long)fs_mres_no_service;
}

/** @brief Drop the reconstructible PURE prefix of the resident image while retaining checked RAW owner and backing identity. */
int
proc_pure_ram_drop(unsigned int slot)
{
        struct proc *p;
        kword_t backing, words, skip, source, suffix;
        kword_t pi_state;
        kword_t *u;
        int rc;
#ifdef DAIMOS_PURE_ZERO_TAIL
        int zero = 0;
#endif

        rc = proc_pure_prepare(slot, PURE_LIFE_DROP,
            &p, &backing, &words, &skip);
        if (rc != MM_OK)
                return rc;
        if (proc_storage_expect(slot, PROC_STORAGE_RESIDENT) != 0)
                return MM_ERR_INVAL;
        source = VM_PDP6_BASE(p);
        u = PRAM_PTR(PROC_UAREA_BASE(p));
        if (!source || u[PROC_SWAP_BACKING_OFFSET] ||
            (u[PROC_FINALIZE_OFFSET] &
             (PROC_FINALIZE_MARK | PROC_SWAP_RETRY_TAG)) ||
            (source & (VM_PDP6_ALIGN_WORDS - 1UL)) ||
            (words & (VM_PDP6_ALIGN_WORDS - 1UL)))
                return MM_ERR_INVAL;
        pi_state = mach_pi_disable();
        if (!pram_drop_available(backing, u)) {
                rc = MM_ERR_INVAL;
                goto out;
        }
        if (!proc_pure_owner(slot, MM_TYPE_PROCESS, source,
            words, 0U)) {
                rc = MM_ERR_INVAL;
                goto out;
        }
        suffix = source + skip;
        /* Save the original suffix identity before any mutation. A
         * failed pin/rebase must not authorize an unrelated RAW owner
         * discovered later by the service. */
        u[PROC_FINALIZE_OFFSET] = PROC_PURE_INPLACE_ESCROW(suffix,
            PROC_PURE_DROP_TAG);
        rc = mm_pin(source);
        if (rc != MM_OK)
                goto resident_done;
        if (!proc_pure_owner(slot, MM_TYPE_PROCESS, source,
            words, 1U))
                goto uncertain;

        /* Both shapes keep the same high end. Reconcile a reported
         * failure using the original physical addresses, never a
         * newly discovered descriptor. PI remains off for rebase,
         * mode publication and checked pin retirement; the optional
         * zero-tail scan runs with the original pin and PI enabled. */
        rc = mm_pure_rebase_pinned(source, slot, skip, words);
        if (proc_pure_owner(slot, MM_TYPE_PACKED_PROCESS, suffix,
            words - skip, 1U)) {
                u[PROC_SWAP_BACKING_OFFSET] = backing;
                VM_PDP6_SET_BASE(p, 0UL);
                pram_publish(slot, PROC_STORAGE_RESIDENT,
                    PROC_STORAGE_PACKED);
#ifdef DAIMOS_PURE_ZERO_TAIL
                /* Reuse the original DROP pin and escrow. Scan only the
                 * exact writable tail, with normal PI enabled. The last
                 * partial TEXT sector is reloadable too. */
                {
                        kword_t end = ((backing >> PROC_SWAP_TEXT_SHIFT) &
                            PROC_SWAP_TEXT_MASK) + EXEC_USER_ORIGIN;
                        kword_t *tail = PRAM_PTR(source + end);
                        kword_t n = words - end;
                        mach_pi_restore(pi_state);
                        while (n && !*tail++)
                                --n;
                        zero = n == 0UL;
                        pi_state = mach_pi_disable();
                        if (!proc_pure_owner(slot, MM_TYPE_PACKED_PROCESS,
                            suffix, words - skip, 1U))
                                goto uncertain;
                }
#endif
                rc = mm_unpin(suffix);
                if (!proc_pure_owner(slot, MM_TYPE_PACKED_PROCESS,
                    suffix, words - skip, 0U))
                        goto uncertain;
#ifdef DAIMOS_PURE_ZERO_TAIL
                if (rc == MM_OK && zero &&
                    pram_drop_available(backing, u)) {
                        int owners;
                        rc = mm_free(suffix, MM_TYPE_PACKED_PROCESS, slot);
                        owners = proc_pure_full_owners(slot, suffix,
                            words - skip, 0UL, 0UL, 0U, 0U);
                        if (owners == 0) {
                                u[PROC_CRED_OFFSET] |= PROC_PURE_ZERO_TAIL;
                                rc = MM_OK;
                        } else if (owners != 1)
                                goto uncertain;
                        else if (rc == MM_OK)
                                rc = MM_ERR_BUSY;
                }
#endif
                u[PROC_FINALIZE_OFFSET] = 0UL;
                if (rc == MM_OK)
                        PROC_CLEAR_TRANSITION(p);
                goto out;
        }
        if (rc == MM_OK ||
            !proc_pure_owner(slot, MM_TYPE_PROCESS, source,
                words, 1U))
                goto uncertain;
        if (mm_unpin(source) != MM_OK)
                rc = MM_ERR_BUSY;
resident_done:
        if (!proc_pure_owner(slot, MM_TYPE_PROCESS, source,
            words, 0U))
                goto uncertain;
        u[PROC_FINALIZE_OFFSET] = 0UL;
        goto out;
uncertain:
        rc = MM_ERR_BUSY;
out:
        mach_pi_restore(pi_state);
        return rc;
}


/* v1611: the resident swapless MRES only needs the zero-copy DROP.
 * The historical unbounded restore and staged terminal cleanup are
 * retained for native regression, but neither is linked into that MRES.
 * Production FULL restoration uses the capacity-bounded v1391 path;
 * production terminal cleanup is already handled by v1609 KCORE. */
#ifndef DAIMOS_PURE_DROP_ONLY
int
proc_pure_ram_restore_direct(unsigned int slot,
    proc_pure_ram_reload reload)
{
        struct proc *p;
        kword_t backing, words, skip, raw, source, target;
        kword_t *u;
        int rc;
        int source_pinned = 0;
        int target_pinned = 0;
        int source_uncertain = 0;

        if (!reload)
                return MM_ERR_INVAL;
        rc = proc_pure_prepare(slot, PURE_LIFE_RESTORE,
            &p, &backing, &words, &skip);
        if (rc != MM_OK)
                return rc;
        if (proc_storage_expect(slot, PROC_STORAGE_PACKED) != 0)
                return MM_ERR_INVAL;
        u = PRAM_PTR(PROC_UAREA_BASE(p));
        raw = words - skip;
        if (VM_PDP6_BASE(p) ||
            u[PROC_SWAP_BACKING_OFFSET] != backing ||
            !(source = proc_pure_owner(slot, MM_TYPE_PACKED_PROCESS,
                0UL, raw, 0U)))
                return MM_ERR_INVAL;
        rc = mm_pin(source);
        if (rc != MM_OK)
                return rc;
        source_pinned = 1;
        rc = mm_alloc_aligned_noreclaim(words, VM_PDP6_ALIGN_WORDS,
            MM_TYPE_PROCESS, slot, MM_ALLOC_HIGH, &target);
        if (rc != MM_OK)
                goto fail_source;
        rc = mm_pin(target);
        if (rc != MM_OK)
                goto fail_target;
        target_pinned = 1;
        fs_zero_words(PRAM_PTR(target), (unsigned int)skip);
        if (reload(backing, target, PROC_UAREA_BASE(p))) {
                rc = MM_ERR_INVAL;
                goto fail_target;
        }
        /* Decode/reload may have initialized writable words. The raw
         * inactive suffix is always authoritative and overlays them.
         */
        fs_copy_words(PRAM_PTR(source), PRAM_PTR(target + skip),
            (unsigned int)raw);
        rc = mm_unpin(source);
        if (rc != MM_OK) {
                source_uncertain = 1;
                goto fail_target;
        }
        source_pinned = 0;
        rc = mm_free(source, MM_TYPE_PACKED_PROCESS, slot);
        if (rc != MM_OK)
                goto fail_target;

        VM_PDP6_SET_BASE(p, target);
        u[PROC_SWAP_BACKING_OFFSET] = 0UL;
        pram_publish(slot, PROC_STORAGE_PACKED, PROC_STORAGE_RESIDENT);
        rc = mm_unpin(target);
        if (rc != MM_OK)
                return MM_ERR_BUSY;
        PROC_CLEAR_TRANSITION(p);
        return MM_OK;

fail_target:
        if (target_pinned)
                (void)mm_unpin(target);
        (void)mm_free(target, MM_TYPE_PROCESS, slot);
fail_source:
        if (source_pinned && !source_uncertain)
                (void)mm_unpin(source);
        return rc;
}

/** @brief Discard a terminal packed RAW extent, then retire swap metadata while retaining teardown exclusion. */
int
proc_pure_ram_discard(unsigned int slot)
{
        struct proc *p;
        kword_t backing, words, skip, source;
        kword_t *u;
        int rc;

        rc = proc_pure_prepare(slot, PURE_LIFE_TERMINAL,
            &p, &backing, &words, &skip);
        if (rc != MM_OK)
                return rc;
        u = PRAM_PTR(PROC_UAREA_BASE(p));
        if (VM_PDP6_BASE(p) ||
            u[PROC_SWAP_BACKING_OFFSET] != backing ||
            proc_storage_expect(slot, PROC_STORAGE_PACKED) != 0 ||
            !(source = proc_pure_owner(slot, MM_TYPE_PACKED_PROCESS,
                0UL, words - skip, 0U)))
                return MM_ERR_INVAL;
        rc = mm_free(source, MM_TYPE_PACKED_PROCESS, slot);
        if (rc != MM_OK)
                return rc;
        pram_publish(slot, PROC_STORAGE_PACKED, PROC_STORAGE_RESIDENT);
        proc_swap_records[slot].state = 0UL;
        u[PROC_SWAP_BACKING_OFFSET] = 0UL;
        u[PROC_CRED_OFFSET] &= ~PROC_SWAP_ID_MASK;
        /* Teardown owns TRANSITION until the complete slot is retired. */
        return MM_OK;
}
#endif /* !DAIMOS_PURE_DROP_ONLY */
