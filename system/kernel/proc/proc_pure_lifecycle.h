/**
 * @file proc_pure_lifecycle.h
 * @brief Common preflight for an inactive PURE process RAM transaction.
 *
 * P1-E staging only; this header does not add a production KCORE object.
 * This check deliberately knows nothing about PDP-6 APR alignment, the
 * physical relocation base, the PURE prefix geometry, or the number of
 * machine-mapped segments. A later KA10 backend may use the same process
 * ownership preflight with a different retained writable region.
 *
 * The caller already owns PROC_TRANSITION and must separately guarantee
 * immutable executable backing, correct storage mode, no active executive
 * continuation, and exact physical MM ownership before publication.
 * v1610: a runnable nonresident target may be restored on slot 0; a
 * runnable process may NOT be dropped or restored on its own stack.
 * A passed preflight alone NEVER authorizes process reclamation.
 */
#ifndef DAIMOS_PURE_LIFE_H
#define DAIMOS_PURE_LIFE_H

#include "proc.h"
#include "proc_swap.h"
#include "proc_storage_map.h"
#include "vm.h"
#include "mm.h"

/*
 * v1610: distinguish drop from slot-0 wakeup without another process bit
 * or another per-CPU state word. The terminal contract is unchanged.
 * RUN is admissible ONLY for RESTORE, and only while slot 0 is active.
 * The restore caller must still verify PACKED mode and exact MM owner.
 */
#define PURE_LIFE_DROP     0U
#define PURE_LIFE_TERMINAL 1U
#define PURE_LIFE_RESTORE  2U

/* The shared preflight implementation is owned by proc_pure_ram.c. */

#endif
