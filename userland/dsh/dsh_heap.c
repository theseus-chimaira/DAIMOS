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

/* Use otherwise unmapped-to-objects words before the aligned stack.
 * Separate lists keep BRK ownership and the existing dynamic observer
 * independent of the reserve. The first header is always nonzero
 * after initialization, even when the reserve is completely occupied. */
#define DSH_RESERVE_V276_WORDS 680U
static kword_t dsh_heap_reserve_v276[DSH_RESERVE_V276_WORDS];
static struct dsh_heap_block *dsh_heap_reserve_head_v276;

static struct dsh_heap_block **
dsh_heap_list_v276(const struct dsh_heap_block *block)
{
        unsigned long at=(unsigned long)block;
        return at>=(unsigned long)dsh_heap_reserve_v276 &&
            at<(unsigned long)(dsh_heap_reserve_v276+DSH_RESERVE_V276_WORDS) ?
            &dsh_heap_reserve_head_v276 : &dsh_heap_free_list;
}

static inline kword_t *
dsh_heap_take_v276(struct dsh_heap_block **link,int need)
{
        struct dsh_heap_block *block;
        int remain;
        while ((block = *link) != 0) {
                if (block->words >= need) {
                        remain = block->words - need;
                        if (remain > 1) {
                                block->words = remain;
                                block = (struct dsh_heap_block *)
                                    ((kword_t *)block + remain);
                                block->words = need;
                        } else *link = block->next;
                        return (kword_t *)block + 1U;
                }
                link = &block->next;
        }
        return 0;
}

kword_t *
dsh_heap_alloc(unsigned int words)
{
        struct dsh_heap_block *block;
        kword_t *p;
        int need;
        kword_t at;
        if (words == 0U || words > 0777777U - 2U) return 0;
        need=words+1U;
        if (!dsh_heap_reserve_v276[0]) {
                block=(struct dsh_heap_block *)dsh_heap_reserve_v276;
                block->words=DSH_RESERVE_V276_WORDS;
                block->next=0;
                dsh_heap_reserve_head_v276=block;
        }
        p=dsh_heap_take_v276(&dsh_heap_reserve_head_v276,need);
        if(p) return p;
        p=dsh_heap_take_v276(&dsh_heap_free_list,need);
        if(p) return p;
        at = dsys_brk(0UL);
        if (at == (kword_t)-1L || need > 0777777 - (int)at)
                return 0;
        if (dsys_brk(at + need) != at + need)
                return 0;
        block = (struct dsh_heap_block *)(unsigned long)at;
        block->words = need;
        return (kword_t *)block + 1U;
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

        if (payload == 0 || words == 0U || words > 0777777U - 2U)
                return 0;
        block = (struct dsh_heap_block *)(payload - 1U);
        need = words + 1U;
        if (need <= block->words)
                return 1;
        link = dsh_heap_list_v276(block);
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
        prev_link = link = dsh_heap_list_v276(block);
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
