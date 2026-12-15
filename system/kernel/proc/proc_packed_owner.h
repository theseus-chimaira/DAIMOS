/* Shared packed lifecycle for either v36 descriptor layout. Inactive until
 * KINIT allocates and publishes the selected layout and process paths use it.
 */
#ifndef DAIMOS_PROC_PACKED_OWNER_H
#define DAIMOS_PROC_PACKED_OWNER_H
#include "proc_packed_layout.h"

int proc_packed_owner_lookup(struct proc_packed_layout *layout,
    unsigned int slot, struct proc_packed *descriptor);
int proc_packed_owner_publish(struct proc_packed_layout *layout,
    unsigned int slot, const struct proc_packed *prepared);
/* Called with lifecycle exclusion and PROC_TRANSITION held. On failure the
 * MM allocation, storage state and layout must remain unchanged. */
int proc_packed_owner_discard(struct proc_packed_layout *layout,
    unsigned int slot);
#endif
