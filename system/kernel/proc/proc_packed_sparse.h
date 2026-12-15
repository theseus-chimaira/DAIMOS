/* Sparse packed-process descriptor table, capacity selected by caller. */
#ifndef DAIMOS_PROC_PACKED_SPARSE_H
#define DAIMOS_PROC_PACKED_SPARSE_H
#include "proc_packed_lifetime.h"

/* Three words per occupied entry: slot ID, encoded span, writable layout.
 * Zero slot means free. Entry addresses remain stable until explicit release.
 */
struct proc_packed_sparse_entry {
        kword_t slot;
        struct proc_packed descriptor;
};
struct proc_packed_sparse {
        struct proc_packed_sparse_entry *entries;
        unsigned int capacity;
};
int proc_packed_sparse_init(struct proc_packed_sparse *table,
    struct proc_packed_sparse_entry *entries, unsigned int capacity);
struct proc_packed *proc_packed_sparse_get(
    const struct proc_packed_sparse *table, unsigned int slot);
int proc_packed_sparse_publish(struct proc_packed_sparse *table,
    unsigned int slot, const struct proc_packed *prepared);
int proc_packed_sparse_discard(struct proc_packed_sparse *table,
    unsigned int slot);
#endif
