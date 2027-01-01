/** @file edcore_a7.c
 * @brief Instantiate packed seven-bit ASCII editing, range replacement and undo primitives.
 */
#include "edcore.h"
#define BITS 7U
#define SLOTS 5U
#define PAD 1U
#define EDIT edcore_a7_edit
#define ERASE_RANGE edcore_a7_erase_range
#define SPLICE edcore_a7_splice
#define REPLACE edcore_a7_replace
#define UNDO_SAVE edcore_a7_undo_save
#define UNDO_RESTORE edcore_a7_undo_restore
#include "edcore_packed.inc"
#include "edcore_splice.inc"
