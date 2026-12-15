/* Inactive compact packed teardown. MM, not a duplicated span, is authority.
 * Caller holds process lifecycle exclusion and TRANSITION.
 */
#ifndef DAIMOS_PROC_PACKED_RELEASE_H
#define DAIMOS_PROC_PACKED_RELEASE_H
#include "proc_packed_boot.h"

int proc_packed_release(unsigned int slot);
#endif
