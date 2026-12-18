/** @file dtfs_probe.c
 * @brief Read-only native DTFS directory and CLEAN identity probe using sequential raw DECtape reads.
 */
#include "dsys.h"
#include "dtfs_media.h"
#include "dtfs_intent.h"
#include "dtfs_probe.h"

/* Directory and identity are checked sequentially. */
static kword_t probe_block[DTFS_BLOCK_WORDS];

/* A native volume must have a complete CLEAN record. */
static int
native_identity_valid(const kword_t *record)
{
        unsigned int i;
        kword_t id = record[DTFS_ID_WORD];

        if (record[DTFS_ID_MAGIC_WORD] != DTFS_INTENT_MAGIC || id == 0UL ||
            record[DTFS_ID_CHECK_WORD] != DTFS_ID_CHECK(id) ||
            record[DTFS_INTENT_STATE_WORD] != 0UL ||
            record[DTFS_INTENT_SEAL_WORD] != DTFS_INTENT_SEAL(id, 0UL))
                return 0;
        for (i = DTFS_INTENT_USED_WORDS; i < DTFS_BLOCK_WORDS; ++i)
                if (record[i] != 0UL)
                        return 0;
        return 1;
}

/** @brief Extract the indexed five-bit owner field from the packed directory. */
static unsigned int
owner_at(const kword_t *dir, unsigned int base, unsigned int index)
{
        unsigned int rem;
        unsigned int shift;

        rem = index % 7U;
        shift = 31U - rem * 5U;
        return (unsigned int)((dir[base + index / 7U] >> shift) & 037UL);
}

/** @brief Check native magic and reserved owner tags at the directory and native tag positions. */
static int
native_valid(const kword_t *dir)
{
        unsigned int i;

        if (dir[DTFS_MAGIC_WORD] != DTFS_NATIVE_MAGIC ||
            owner_at(dir, 0U, 0U) != DTFS_OWNER_RESERVED ||
            owner_at(dir, 0U, DTFS_DIR_BLOCK) != DTFS_OWNER_RESERVED)
                return 0;
        for (i = DTFS_BLOCKS; i != DTFS_BLOCKS + 3U; ++i)
                if (owner_at(dir, 0U, i) != DTFS_OWNER_NATIVE_TAG)
                        return 0;
        return 1;
}

/** @brief Recognize a native DTFS unit only after validating directory and complete CLEAN identity record. */
int
dtfs_probe_unit(unsigned int unit)
{
        if (unit > 7U ||
            dsys_dtc_read_block(unit, DTFS_DIR_BLOCK, probe_block) != 0 ||
            !native_valid(probe_block) ||
            dsys_dtc_read_block(unit, DTFS_ID_BLOCK, probe_block) != 0 ||
            !native_identity_valid(probe_block))
                return -1;
        return SYS_DTFS_TYPE_NATIVE;
}
