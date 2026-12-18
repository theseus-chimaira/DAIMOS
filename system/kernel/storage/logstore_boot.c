/**
 * Boot-time LOGSTORE range configuration and bounded AUXSTORE or BLOCKSET
 * I/O.
 */
#include "logstore.h"
#include "blockset_boot.h"
#include "auxstore.h"

static kword_t logstore_boot_start;
static kword_t logstore_boot_count;

/** Record the selected range origin and length for subsequent boot I/O. */
void
logstore_boot_configure(kword_t start, kword_t blocks)
{
        logstore_boot_start = start;
        logstore_boot_count = blocks;
}

/** Return the configured range origin. */
kword_t
logstore_boot_start_block(void)
{
        return logstore_boot_start;
}

/** Return the configured length, zero when no range is available. */
kword_t
logstore_boot_blocks(void)
{
        return logstore_boot_count;
}

/**
 * Read a region-relative block from AUXSTORE when present, otherwise the
 * root BLOCKSET.
 */
int
logstore_boot_read(kword_t blockno, kword_t block[BLOCKSET_BLOCK_WORDS])
{
        if (blockno >= logstore_boot_count)
                return -1;
        if (auxstore_logstore_blocks != 0UL)
                return auxstore_boot_region_read(AUXSTORE_REGION_LOGSTORE,
                    blockno, block);
        return blockset_boot_read(logstore_boot_start + blockno, block);
}

/**
 * Write a region-relative block to AUXSTORE when present, otherwise the
 * root BLOCKSET.
 */
int
logstore_boot_write(kword_t blockno,
    const kword_t block[BLOCKSET_BLOCK_WORDS])
{
        if (blockno >= logstore_boot_count)
                return -1;
        if (auxstore_logstore_blocks != 0UL)
                return auxstore_boot_region_write(AUXSTORE_REGION_LOGSTORE,
                    blockno, block);
        return blockset_boot_write(logstore_boot_start + blockno, block);
}
