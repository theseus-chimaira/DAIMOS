#ifndef DAIMOS_PURE_ZERO_TAIL_H
#define DAIMOS_PURE_ZERO_TAIL_H

#include "proc_pure_ram_restore.h"

/* Inactive PACKED owner with no user extent. Bit 31 of the existing
 * credential word is unused by UID/GID/UMASK, backing identity or catch.
 * This is not a new storage mode or a compression codec. */
#define PROC_PURE_ZERO_TAIL ((kword_t)1UL << 31U)

/* Existing MM scanner, with no expected user extents. */
int proc_pure_no_user_owner(unsigned int slot);

#endif
