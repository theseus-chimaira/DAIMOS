/** @file edcore_line_s6.c
 * @brief Instantiate the line-editor key dispatcher for packed SIXBIT text.
 */
#include "edcore.h"
#include "u.h"
#define BITS 6
#define SLOTS 6
#define BASE 040
#define MAX_PRINT 0137
#define KEY edcore_s6_key
#define KEY_UNDO edcore_s6_key_undo
#define EDIT edcore_s6_edit
#define ERASE_RANGE edcore_s6_erase_range
#define REPLACE edcore_s6_replace
#define UNDO_SAVE edcore_s6_undo_save
#define UNDO_RESTORE edcore_s6_undo_restore
#include "edcore_line.inc"
