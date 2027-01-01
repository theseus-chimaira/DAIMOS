/** @file edcore_s6_transform.c
 * @brief Optional bulk SIXBIT splice.
 * Keep these out of interactive editors that only need single edits.
 */
#include "edcore.h"
#define BITS 6U
#define SLOTS 6U
#define PAD 0U
#define SPLICE edcore_s6_splice
#include "edcore_splice.inc"
