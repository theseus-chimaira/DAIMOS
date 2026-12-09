#include "dsh_heap.h"

/* One shared heap owns persistent variable payloads and temporary argv.
 * Reclaimed blocks are sorted and coalesced, protecting active payloads
 * when a nested evaluation finishes. Sizes are measured in PDP-10 words.
 * A live allocation has just one preceding size word. The first payload
 * word becomes the next pointer only after release. Every extent is at
 * least two words, so the free header always fits. No live payload is
 * inspected as a free link. Internal sizes/addresses fit signed int on
 * the native 36-bit target. Preserve public unsigned admission checks. */
struct dsh_heap_block {
        int words;
        struct dsh_heap_block *next;
};
static struct dsh_heap_block *dsh_heap_free_list;

static kword_t *
dsh_heap_get(unsigned int words, int optional)
{
        struct dsh_heap_block **link;
        struct dsh_heap_block *block;
        struct dsh_heap_block *tail;
        int need;
        int remain;
        kword_t at;

        /* Every caller requests at least one payload word. */
        if (words == 0U || words > 0777777U - 2U)
                return 0;
        need = words + 1U;
retry:
        link = &dsh_heap_free_list;
        while ((block = *link) != 0) {
                if (block->words >= need) {
                        remain = block->words - need;
                        if (remain > 1U) {
                                tail = (struct dsh_heap_block *)
                                    ((kword_t *)block + need);
                                tail->words = remain;
                                tail->next = block->next;
                                *link = tail;
                                block->words = need;
                        } else {
                                *link = block->next;
                        }
                        return (kword_t *)block + 1U;
                }
                link = &block->next;
        }
        at = dsys_brk(0UL);
        if (at == (kword_t)-1L || need > 0777777 - (int)at)
                return 0;
        /* Never ask the kernel for new physical pages for optional data.
         * A true BRK NOMEM can terminate the requester. Mandatory data
         * gets one chance to reclaim the cache before crossing a page.
         */
        if (need > (int)((0UL - at) & 01777UL)) {
                if (optional == 1)
                        return 0;
                if (optional == 0) {
                        dsh_history_discard();
                        optional = 2;
                        goto retry;
                }
        }
        if (dsys_brk(at + need) != at + need)
                return 0;
        block = (struct dsh_heap_block *)(unsigned long)at;
        block->words = need;
        return (kword_t *)block + 1U;
}

kword_t *
dsh_heap_alloc(unsigned int words)
{
        return dsh_heap_get(words, 0);
}

kword_t *
dsh_heap_try(unsigned int words)
{
        return dsh_heap_get(words, 1);
}

/* Grow a live allocation without relocating it. Use adjacent free
 * storage first; a terminal free span can also grow through BRK.
 * Do not change any metadata until the extension succeeds. */
int
dsh_heap_grow(kword_t *payload, unsigned int words)
{
        struct dsh_heap_block *block, *cur, *tail;
        struct dsh_heap_block **link;
        int need, span, remain, extra;
        int end;
        kword_t at;
        int reclaimed = 0;

        if (payload == 0 || words == 0U || words > 0777777U - 2U)
                return 0;
        block = (struct dsh_heap_block *)(payload - 1U);
        need = words + 1U;
        if (need <= block->words)
                return 1;
retry:
        link = &dsh_heap_free_list;
        end = (int)(unsigned long)((kword_t *)block + block->words);
        while ((cur = *link) != 0 && (int)(unsigned long)cur < end)
                link = &cur->next;
        span = block->words;
        if (cur != 0 && (int)(unsigned long)cur == end)
                span += cur->words;
        else
                cur = 0;
        if (span < need) {
                at = dsys_brk(0UL);
                extra = need - span;
                if (at != (kword_t)(unsigned long)((kword_t *)block + span) ||
                    extra > 0777777 - (int)at)
                        return 0;
                if (!reclaimed && extra > (int)((0UL - at) & 01777UL)) {
                        reclaimed = 1;
                        dsh_history_discard();
                        goto retry;
                }
                if (dsys_brk(at + extra) != at + extra)
                        return 0;
                span = need;
        }
        remain = span - need;
        if (cur != 0) {
                if (remain > 1U) {
                        /* Read the old link before replacing its storage. */
                        tail = (struct dsh_heap_block *)((kword_t *)block + need);
                        tail->next = cur->next;
                        tail->words = remain;
                        *link = tail;
                        span = need;
                } else
                        *link = cur->next;
        }
        block->words = span;
        return 1;
}

/* Return an unused suffix through the ordinary coalescing free path.
 * A one-word remainder cannot hold the free header. The live
 * prefix never moves, even when BRK shrink fails. */
void
dsh_heap_trim(kword_t *payload, unsigned int words)
{
        struct dsh_heap_block *block, *tail;
        int need, remain;

        if (payload == 0 || words == 0U || words > 0777777U - 2U)
                return;
        block = (struct dsh_heap_block *)(payload - 1U);
        need = words + 1U;
        if (need >= block->words)
                return;
        remain = block->words - need;
        if (remain <= 1U)
                return;
        tail = (struct dsh_heap_block *)((kword_t *)block + need);
        tail->words = remain;
        block->words = need;
        dsh_heap_free((kword_t *)tail + 1U);
}

void
dsh_heap_free(kword_t *payload)
{
        struct dsh_heap_block *block;
        struct dsh_heap_block *cur;
        struct dsh_heap_block **link;
        struct dsh_heap_block **prev_link;
        struct dsh_heap_block *prev;

        if (payload == 0)
                return;
        block = (struct dsh_heap_block *)(payload - 1U);
        prev = 0;
        prev_link = link = &dsh_heap_free_list;
        while ((cur = *link) != 0 && (int)(unsigned long)cur < (int)(unsigned long)block) {
                prev = cur;
                prev_link = link;
                link = &cur->next;
        }
        block->next = cur;
        if (cur != 0 && (kword_t *)block + block->words == (kword_t *)cur) {
                block->words += cur->words;
                block->next = cur->next;
        }
        if (prev != 0 && (kword_t *)prev + prev->words == (kword_t *)block) {
                prev->words += block->words;
                prev->next = block->next;
                block = prev;
                link = prev_link;
        } else {
                *link = block;
        }
        /* Unlink only after successful shrink. The link itself is below
         * the released range, and no released metadata is read again. */
        if (block->next == 0 &&
            (kword_t)(unsigned long)((kword_t *)block + block->words) ==
            dsys_brk(0UL) &&
            dsys_brk((kword_t)(unsigned long)block) ==
            (kword_t)(unsigned long)block)
                *link = 0;
}
