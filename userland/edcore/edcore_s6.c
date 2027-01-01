/** @file edcore_s6.c
 * @brief Instantiate packed SIXBIT editing, range replacement and undo primitives.
 */
#include "edcore.h"
#define BITS 6U
#define SLOTS 6U
#define PAD 0U
#define EDIT edcore_s6_edit
#define ERASE_RANGE edcore_s6_erase_range
#define REPLACE edcore_s6_replace
#define UNDO_SAVE edcore_s6_undo_save
#define UNDO_RESTORE edcore_s6_undo_restore
#include "edcore_packed.inc"
