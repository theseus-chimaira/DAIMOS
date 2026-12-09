/**
 * @file exec.h
 * @brief DAIMOS DXR executable format and resident EXEC loader interface.
 *
 * DXR images contain a two-word base header, optional TX2 extension word, image
 * payload, and a two-bit relocation map. Compressed images require the TX2
 * extension; PURE images may retain file backing for swap/reload; RT_REQUIRED
 * reserves the single real-time owner slot while the image is active.
 *
 * v1469: privileged RUN/EXEC additionally accepts the restricted raw-MEMFS
 * XIP/PURE program profile after MRES certification and an exact MM pin.
 * This is not general shared text: PDP-6 APR cannot protect the mapped
 * file against user writes, so the certified image executes no STORE or
 * stack instructions, and argv/environment must be empty. VM teardown
 * releases the existing MEMFS reference instead of a PROCESS MM extent.
 */
#ifndef DAIMON_EXEC_H
#define DAIMON_EXEC_H

#include "proc.h"

#define EXEC_DXR_BASE_HDR_WORDS     2U
#define EXEC_DXR_EXT_HDR_WORDS      3U
#define EXEC_DXR_BSS_MASK           0077777U
#define EXEC_DXR_F_COMPRESSED       0100000U
#define EXEC_DXR_F_PURE             0200000U
#define EXEC_DXR_F_RT_REQUIRED      0400000U
#define EXEC_DXR_STACK_WORDS        02000U
#define EXEC_USER_ORIGIN            000020U
#define EXEC_DXR_MAX_IMAGE_WORDS    0300000U
#define EXEC_DXR_MAX_BSS_WORDS      EXEC_DXR_BSS_MASK
/* TX2 LH: bit 17 opts into mutable RAM compression, not file codec. */
#define EXEC_DXR_TX2_MUTABLE_V1976  0400000U
#define EXEC_DXR_TX2_TEXT_MASK_V1976 0377777U
#define EXEC_DXR_TEXT_TAG            0647022U /* SIXBIT /TX2/ */

#define EXEC_LOAD_OK                 0
#define EXEC_LOAD_RT_REQUIRED        1
#define EXEC_LOAD_NOMEM             -2
#define EXEC_REPLACE_FATAL          -2

/** Load and validate one DXR image into a process VM.
 * The PDP-6 register ABI additionally returns the logical entry in AC2
 * on success; a live descriptor retains its stable META and SCHED.
 */
int exec_load_process(struct proc *p, unsigned int owner,
    const kword_t *path);
/** Transactionally replace the current process image from an EXEC V1/V2 block. */
int exec_replace_current(const kword_t *block,
    unsigned int available_words, kword_t *entry_startup);

#endif
