/** @file edcore_line_a7.c
 * @brief Instantiate the line-editor key dispatcher for packed seven-bit ASCII text.
 */
#include "edcore.h"
#include "u.h"
#define BITS 7
#define SLOTS 5
#define BASE 0
#define MAX_PRINT 0176
#define KEY edcore_a7_key
#define KEY_UNDO edcore_a7_key_undo
#define EDIT edcore_a7_edit
#define ERASE_RANGE edcore_a7_erase_range
#define REPLACE edcore_a7_replace
#define UNDO_SAVE edcore_a7_undo_save
#define UNDO_RESTORE edcore_a7_undo_restore
#include "edcore_line.inc"
