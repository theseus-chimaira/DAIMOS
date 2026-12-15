/* Compact, separately owned process-storage lifecycle map.
 * Two bits per slot fit 18 slots per PDP-6 word. No permanent 256-slot table.
 */
#ifndef DAIMOS_PROC_STORAGE_MAP_H
#define DAIMOS_PROC_STORAGE_MAP_H

#include "proc_packed.h"

#define PROC_STMAP_SLOTS_WORD 18U
#define PROC_STORAGE_MAP_WORDS(slots) (((slots) + 17U) / 18U)

struct proc_storage_map {
        kword_t *words;
        unsigned int slots;
};

/* Initialized in the boot allocator; used by current storage lifecycle code. */
extern struct proc_storage_map proc_storage_runtime;

/* Caller owns an initially zero-filled WORDS array of the required size.
 * A zero word represents 18 RESIDENT states. No physical allocation here.
 */
int proc_storage_map_init(struct proc_storage_map *map,
    kword_t *words, unsigned int slots);
int proc_storage_get(const struct proc_storage_map *map,
    unsigned int slot);
/* Compare-and-exchange state, valid only under process lifecycle locking.
 * Return 0 on successful transition, -1 for stale or illegal state.
 */
int proc_storage_change(struct proc_storage_map *map,
    unsigned int slot, unsigned int old_state, unsigned int new_state);

#endif
