/** Reclaimable AUXSTORE discovery and descriptor validation. */
#include "auxstore.h"
#include "bstore.h"
#include "dsk270.h"
#include "drm236.h"
#include "fs_backing.h"
#include "fs_mres.h"
#include "module.h"

#define AUXSTORE_HALF_MASK   0777777UL

unsigned int auxstore_kind;
unsigned int auxstore_unit;
kword_t auxstore_backstore_start;
kword_t auxstore_backstore_blocks;
kword_t auxstore_logstore_start;
kword_t auxstore_logstore_blocks;
kword_t auxstore_cache_start;
kword_t auxstore_cache_blocks;

/**
 * Read one absolute physical block through the selected DRM or DSK bridge.
 */
static int
auxstore_phys_read(unsigned int kind, unsigned int unit, kword_t block,
    kword_t *buf)
{
        if (kind == AUXSTORE_KIND_DRM)
                return drm236_read_block(unit, block, buf);
        return dsk270_read_sector(unit, block, buf);
}

/**
 * Write one absolute physical block through the selected DRM or DSK bridge.
 */
static int
auxstore_phys_write(unsigned int kind, unsigned int unit, kword_t block,
    const kword_t *buf)
{
        if (kind == AUXSTORE_KIND_DRM)
                return drm236_write_block(unit, block, buf);
        return dsk270_write_sector(unit, block, buf);
}

/**
 * Test nonempty half-open region overlap; empty regions occupy no blocks.
 */
static int
auxstore_overlap(kword_t first, kword_t second)
{
        int a = (first >> 18U) & AUXSTORE_HALF_MASK;
        int an = first & AUXSTORE_HALF_MASK;
        int b = (second >> 18U) & AUXSTORE_HALF_MASK;
        int bn = second & AUXSTORE_HALF_MASK;

        if (an == 0UL || bn == 0UL)
                return 0;
        return a < b + bn && b < a + an;
}

/* All decoded fields are 18-bit unsigned values. The physical limit
 * is also bounded by the device geometry, so signed comparisons here
 * avoid full-width unsigned comparison code on PDP-6 and KA10. Empty
 * legacy regions retain their unused start address. */
static int
auxstore_range_valid(kword_t region, int limit)
{
        int start = (region >> 18U) & AUXSTORE_HALF_MASK;
        int count = region & AUXSTORE_HALF_MASK;

        return count == 0 || (start > 0 && start < limit &&
            count <= limit - start);
}

/**
 * Read AUXST1 block zero, validate ranges and D6FS superblock positions,
 * then publish geometry.
 */
static int
auxstore_try(unsigned int kind, unsigned int unit)
{
        kword_t *block;
        kword_t limit;
        kword_t s;
        kword_t l;
        kword_t c;
        kword_t d;
        kword_t dn;
        kword_t super_a;
        kword_t super_b;

        block = fs_block_workspace;
        if (auxstore_phys_read(kind, unit, 0UL, block) != 0 ||
            block[AUXSTORE_DESC_MAGIC] != AUXSTORE_MAGIC ||
            block[AUXSTORE_DESC_VERSION] != AUXSTORE_VERSION)
                return -1;
        limit = kind == AUXSTORE_KIND_DRM ? DRM236_BLOCKS_PER_UNIT :
            DSK270_SECTORS_PER_UNIT;
        s = block[AUXSTORE_DESC_BACKSTORE];
        l = block[AUXSTORE_DESC_LOGSTORE];
        c = block[AUXSTORE_DESC_CACHE];
        /* Version 1 media may encode a zero-length region with its unused
         * would-be start position. Keep reading old descriptors: no consumer
         * may use that address when the corresponding block count is zero. */
        if (!auxstore_range_valid(s, limit) ||
            !auxstore_range_valid(l, limit) ||
            !auxstore_range_valid(c, limit) ||
            auxstore_overlap(s, l) ||
            auxstore_overlap(s, c) ||
            auxstore_overlap(l, c))
                return -1;

        d = block[AUXSTORE_DESC_D6FS];
        if (!auxstore_range_valid(d, limit))
                return -1;
        dn = d & AUXSTORE_HALF_MASK;
        super_a = (block[AUXSTORE_DESC_D6SUPER] >> 18U) &
            AUXSTORE_HALF_MASK;
        super_b = block[AUXSTORE_DESC_D6SUPER] & AUXSTORE_HALF_MASK;
        if ((dn != 0UL && (super_a >= dn || super_b >= dn ||
            super_a == super_b)) ||
            (dn == 0UL && (d != 0UL || super_a != 0UL || super_b != 0UL)) ||
            auxstore_overlap(d, s) ||
            auxstore_overlap(d, l) ||
            auxstore_overlap(d, c))
                return -1;
        auxstore_kind = kind;
        auxstore_unit = unit;
        auxstore_backstore_start = (s >> 18U) & AUXSTORE_HALF_MASK;
        auxstore_backstore_blocks = s & AUXSTORE_HALF_MASK;
        auxstore_logstore_start = (l >> 18U) & AUXSTORE_HALF_MASK;
        auxstore_logstore_blocks = l & AUXSTORE_HALF_MASK;
        auxstore_cache_start = (c >> 18U) & AUXSTORE_HALF_MASK;
        auxstore_cache_blocks = c & AUXSTORE_HALF_MASK;
        return 0;
}

/**
 * Probe unit zero only; prefer a drum with backing, then disk, retaining a
 * log-only drum fallback.
 */
int
auxstore_boot_discover(void)
{
        unsigned int drum_valid;

        auxstore_kind = AUXSTORE_KIND_NONE;
        auxstore_backstore_blocks = 0UL;
        auxstore_logstore_blocks = 0UL;
        auxstore_cache_blocks = 0UL;

        /* V0.9 auto-discovery is deliberately limited to unit zero of each
         * controller class.  Type-270 has no harmless media-presence probe:
         * issuing a transfer to an unattached trailing unit can leave the
         * controller unusable for the attached root unit.  Root discovery
         * follows the same rule and stops before absent trailing units.  A
         * future explicit AUXSTORE selector may name higher units without
         * making boot guess by destructive I/O.  Systems with the intended
         * single auxiliary drum naturally use DRM0; DSK0 is the fallback. */
        drum_valid = 0U;
        if (module_service_get(MODULE_SERVICE_DRM_READ_BLOCK) != 0U &&
            module_service_get(MODULE_SERVICE_DRM_WRITE_BLOCK) != 0U &&
            auxstore_try(AUXSTORE_KIND_DRM, 0U) == 0) {
                if (auxstore_backstore_blocks != 0UL)
                        return 0;
                /* Preserve a log-only drum when no disk swap exists. */
                drum_valid = 1U;
        }
        if (module_service_get(MODULE_SERVICE_DSK_READ_SECTOR) != 0U &&
            module_service_get(MODULE_SERVICE_DSK_WRITE_SECTOR) != 0U &&
            auxstore_try(AUXSTORE_KIND_DSK, 0U) == 0) {
                if (auxstore_backstore_blocks != 0UL || !drum_valid)
                        return 0;
        }
        if (drum_valid && auxstore_try(AUXSTORE_KIND_DRM, 0U) == 0)
                return 0;
        return -1;
}

/** Publish AUXSTORE BACKSTORE after all storage MINITs are installed. */
void
auxstore_post_minits(void)
{
        unsigned int selector;

        if (auxstore_kind == AUXSTORE_KIND_NONE ||
            auxstore_backstore_blocks == 0UL)
                return;
        selector = auxstore_unit;
        if (auxstore_kind == AUXSTORE_KIND_DRM)
                selector |= (unsigned int)FS_BACKING_DIRECT_DRM_TAG;
        device_range_configure(selector, auxstore_backstore_start,
            auxstore_backstore_blocks);
        backstore_blocks = auxstore_backstore_blocks;
}

/* Translate a region-relative block after validating its entire partition.
 * Avoid additions until the range check is complete: callers must never
 * accidentally cross from LOGSTORE into BACKSTORE or CACHESTORE. */
static int
auxstore_region_block(unsigned int region, kword_t first, kword_t *phys)
{
        kword_t start;
        kword_t count;

        if (auxstore_kind == AUXSTORE_KIND_NONE || phys == 0)
                return -1;
        switch (region) {
        case AUXSTORE_REGION_BACKSTORE:
                start = auxstore_backstore_start;
                count = auxstore_backstore_blocks;
                break;
        case AUXSTORE_REGION_LOGSTORE:
                start = auxstore_logstore_start;
                count = auxstore_logstore_blocks;
                break;
        case AUXSTORE_REGION_CACHE:
                start = auxstore_cache_start;
                count = auxstore_cache_blocks;
                break;
        default:
                return -1;
        }
        if (count == 0UL || first >= count)
                return -1;
        *phys = start + first;
        return 0;
}

/**
 * Read within the selected AUXSTORE region after translating its bounded
 * offset.
 */
int
auxstore_boot_region_read(unsigned int region, kword_t first, kword_t *buf)
{
        kword_t phys;

        if (buf == 0 || auxstore_region_block(region, first, &phys) != 0)
                return -1;
        return auxstore_phys_read(auxstore_kind, auxstore_unit, phys, buf);
}

/**
 * Write within the selected AUXSTORE region after translating its bounded
 * offset.
 */
int
auxstore_boot_region_write(unsigned int region, kword_t first,
    const kword_t *buf)
{
        kword_t phys;

        if (buf == 0 || auxstore_region_block(region, first, &phys) != 0)
                return -1;
        return auxstore_phys_write(auxstore_kind, auxstore_unit, phys, buf);
}
