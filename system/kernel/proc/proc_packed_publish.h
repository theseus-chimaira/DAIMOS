/* Staged registry publication after a prepared, transition-held eviction. */
#ifndef DAIMOS_PROC_PACKED_PUBLISH_H
#define DAIMOS_PROC_PACKED_PUBLISH_H
#include "proc_packed_release.h"

/* Must run before the eviction transaction releases TRANSITION. The
 * caller supplies a descriptor for an already allocated packed MM extent.
 * No state or registry word changes on validation/capacity failure.
 */
int proc_packed_publish(unsigned int slot,
    const struct proc_packed *prepared);
#endif
