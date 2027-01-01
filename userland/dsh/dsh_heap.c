/*
 * Shared native word heap for persistent shell state and temporary records,
 * with address-ordered coalescing free storage.
 */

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

/* The initial EXEC stack occupies the top 02000 words of the rounded
 * VM.  The linker publishes the exclusive BSS end; the gap before that
 * stack is private, zero-filled RAM already owned by this process.
 * DSH exclusively owns BRK, so the first allocation observes its floor.
 * Reuse this gap as the lower extent without reserving any BSS words. */
#if DSH_MINIMAL_PROFILE || defined(DSH_HEAP_PADDING)
extern kword_t dsh_heap_padding[];
#else
#define DSH_RESERVE_WORDS 904U
static kword_t dsh_heap_reserve[DSH_RESERVE_WORDS];
#endif
static unsigned int dsh_heap_initialized;

/*
 * Initialize the free list once from the verified VM gap or the
 * static reserve for layouts without an end marker.
 */
static void
dsh_heap_init(void)
{
        struct dsh_heap_block *block;
        if(!dsh_heap_initialized) {
#if DSH_MINIMAL_PROFILE || defined(DSH_HEAP_PADDING)
                kword_t floor = dsys_brk(0UL);
                kword_t start = (kword_t)(unsigned long)dsh_heap_padding;
                if (floor != (kword_t)-1L && floor >= 02000UL &&
                    floor - 02000UL >= start + 2UL) {
                        block = (struct dsh_heap_block *)dsh_heap_padding;
                        block->words = (int)(floor - 02000UL - start);
                        block->next = 0;
                        dsh_heap_free_list = block;
                }
#else
                block=(struct dsh_heap_block *)dsh_heap_reserve;
                block->words=DSH_RESERVE_WORDS;
                block->next=0;
                dsh_heap_free_list=block;
#endif
                dsh_heap_initialized=1U;
        }
}

/* Both callers already queried the current break. */
static int
dsh_heap_extend(kword_t at,int words)
{
        if (at == (kword_t)-1L || words > 0777777 - (int)at)
                return 0;
        return dsys_brk(at + words) == at + words;
}

#if DSH_ENABLE_HISTORY
/*
 * Allocate a word payload; optional history cannot require a new page,
 * while mandatory requests may reclaim history.
 */
static kword_t *
dsh_heap_get(unsigned int words, int optional)
#else
/*
 * Allocate a bounded word payload, reusing a free extent or extending BRK;
 * mandatory allocations may reclaim history when enabled.
 */
kword_t *
dsh_heap_alloc(unsigned int words)
#endif
{
        struct dsh_heap_block **link;
        struct dsh_heap_block *block;
        int need,remain;
        kword_t at;
        if(words==0U || words>0777777U-2U) return 0;
        need=words+1U;
        dsh_heap_init();
#if DSH_ENABLE_HISTORY
retry:
#endif
        link=&dsh_heap_free_list;
        while((block=*link)!=0) {
                if(block->words>=need) {
                        remain=block->words-need;
                        if(remain>1) {
                                struct dsh_heap_block *tail;
                                tail=(struct dsh_heap_block *)((kword_t *)block+need);
                                tail->words=remain;
                                tail->next=block->next;
                                *link=tail;
                                block->words=need;
                        } else *link=block->next;
                        return (kword_t *)block+1U;
                }
                link=&block->next;
        }
        at = dsys_brk(0UL);
#if DSH_ENABLE_HISTORY
        /* Preserve the original optional-history page admission rule. */
        if (at == (kword_t)-1L || need > 0777777 - (int)at)
                return 0;
        if (need > (int)((0UL - at) & 01777UL)) {
                if (optional == 1)
                        return 0;
                if (optional == 0) {
                        dsh_history_discard();
                        optional = 2;
                        goto retry;
                }
        }
#endif
        if (!dsh_heap_extend(at,need))
                return 0;
        block = (struct dsh_heap_block *)(unsigned long)at;
        block->words = need;
        return (kword_t *)block + 1U;
}

#if DSH_ENABLE_HISTORY
/*
 * Allocate a bounded word payload, reusing a free extent or extending BRK;
 * mandatory allocations may reclaim history when enabled.
 */
kword_t *
dsh_heap_alloc(unsigned int words)
{
        return dsh_heap_get(words, 0);
}

/*
 * Attempt an optional history allocation without crossing a new page when
 * free storage is insufficient.
 */
kword_t *
dsh_heap_try(unsigned int words)
{
        return dsh_heap_get(words, 1);
}
#endif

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
#if DSH_ENABLE_HISTORY
        int reclaimed = 0;
#endif

        if (payload == 0 || words == 0U || words > 0777777U - 2U)
                return 0;
        block = (struct dsh_heap_block *)(payload - 1U);
        need = words + 1U;
        if (need <= block->words)
                return 1;
#if DSH_ENABLE_HISTORY
retry:
#endif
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
#if DSH_ENABLE_HISTORY
                if (!reclaimed && at != (kword_t)-1L &&
                    at == (kword_t)(unsigned long)((kword_t *)block + span) &&
                    extra > (int)((0UL - at) & 01777UL)) {
                        dsh_history_discard();
                        reclaimed = 1;
                        goto retry;
                }
#endif
                if (at != (kword_t)(unsigned long)((kword_t *)block + span) ||
                    !dsh_heap_extend(at,extra))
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
dsh_heap_free(kword_t *payload)
{
        struct dsh_heap_block *block;
        struct dsh_heap_block *cur;
        struct dsh_heap_block **link;
        int at;

        if (payload == 0)
                return;
        block = (struct dsh_heap_block *)(payload - 1U);
        at = (int)(unsigned long)block;
        link = &dsh_heap_free_list;
        /* Valid live extents do not overlap any free extent.
         * Stop at the left adjacent extent, if present, rather
         * than retaining two links and a previous block. */
        while ((cur = *link) != 0 &&
            (int)(unsigned long)cur + cur->words < at)
                link = &cur->next;
        if (cur != 0 && (int)(unsigned long)cur + cur->words == at) {
                cur->words += block->words;
                block = cur;
                cur = cur->next;
        }
        if (cur != 0 && (kword_t *)block + block->words == (kword_t *)cur) {
                block->words += cur->words;
                cur=cur->next;
        }
        block->next=cur;
        *link=block;
        /* Unlink only after successful shrink. The link itself is below
         * the released range, and no released metadata is read again. */
        if (block->next == 0 &&
            (kword_t)(unsigned long)((kword_t *)block + block->words) ==
            dsys_brk(0UL) &&
            dsys_brk((kword_t)(unsigned long)block) ==
            (kword_t)(unsigned long)block)
                *link = 0;
}
