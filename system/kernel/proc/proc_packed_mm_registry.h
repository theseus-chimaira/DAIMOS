/* MM-authoritative packed-process descriptor lookup (inactive experiment).
 * One layout word per occupied entry; MM provides extent base and length.
 */
#ifndef DAIMOS_PROC_PACKED_MM_REGISTRY_H
#define DAIMOS_PROC_PACKED_MM_REGISTRY_H
#include "proc_storage_map.h"

struct proc_packed_mm_entry {
        kword_t slot;
        kword_t layout;
};

struct proc_packed_mm_registry {
        struct proc_packed_mm_entry *entries;
        unsigned int capacity;
};

int proc_packed_mm_init(struct proc_packed_mm_registry *registry,
    struct proc_packed_mm_entry *entries, unsigned int capacity);
/* Returns a snapshot, not a pointer into MM's movable descriptor array. */
int proc_packed_mm_lookup(const struct proc_packed_mm_registry *registry,
    unsigned int slot, struct proc_packed *result);
int proc_packed_mm_publish(struct proc_packed_mm_registry *registry,
    unsigned int slot, const struct proc_packed *prepared);
int proc_packed_mm_discard(struct proc_packed_mm_registry *registry,
    unsigned int slot);
#endif
