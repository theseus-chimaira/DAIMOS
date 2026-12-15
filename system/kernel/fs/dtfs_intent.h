#ifndef DAIMOS_DTFS_INTENT_H
#define DAIMOS_DTFS_INTENT_H

#include "dtfs_identity.h"

/* Durable native DTFS intent record in reserved RBN 0.
 * DTVOL: magic, nonzero 36-bit identity, complement check, state, seal.
 * CLEAN admission is subject to the existing exclusive provider lease
 * and trusted-operator media-retention policy. The remaining block is zero.
 */
#define DTFS_INTENT_MAGIC        0446466575400UL
#define DTFS_INTENT_STATE_WORD   3U
#define DTFS_INTENT_SEAL_WORD    4U
#define DTFS_INTENT_USED_WORDS   5U
#define DTFS_INTENT_DIRTY        0552255225522UL
#define DTFS_INTENT_SALT         0246134572610UL

/* Shared equations for host and native C producers/consumers. */
#define DTFS_ID_CHECK(id) ((~(DTFS_INTENT_MAGIC ^ (id))) & DTFS_ID_WORD_MASK)
#define DTFS_INTENT_SEAL(id,state) \
    ((~(DTFS_INTENT_MAGIC ^ (id) ^ (state) ^ DTFS_INTENT_SALT)) & DTFS_ID_WORD_MASK)

/* Native validator return ABI: 0=CLEAN, 1=WRITE_INTENT, -1=INVALID.
 * Old media records, including all-zero headers, are invalid.
 */
#define DTFS_INTENT_CLEAN_RESULT 0
#define DTFS_INTENT_DIRTY_RESULT 1
#define DTFS_INTENT_BAD_RESULT  (-1)

#endif
