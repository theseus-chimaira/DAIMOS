#ifndef DAIMOS_DSH_HEAP_H
#define DAIMOS_DSH_HEAP_H
#include "u.h"
kword_t *dsh_heap_alloc(unsigned int words);
/* Optional storage must not cause another APR page to be allocated. */
kword_t *dsh_heap_try(unsigned int words);
/* Extend a live block in place. Failure leaves its payload valid. */
int dsh_heap_grow(kword_t *payload, unsigned int words);
/* Release a live allocation suffix without moving its prefix. */
void dsh_heap_trim(kword_t *payload, unsigned int words);
void dsh_heap_free(kword_t *payload);
/* DSH supplies this allocation-free pressure hook (empty without history). */
void dsh_history_discard(void);
#endif
