/*
 * Word-aligned user-space heap allocator, process-break wrappers, integer
 * conversion and sorting helpers.
 */

#include "u.h"

#define LIBC_USER_ADDR_MASK 0777777UL

/* Small word-aligned allocator for the contiguous DAIMOS process VM.
 * malloc sizes are C character units; heap growth is performed in PDP-10
 * words and the kernel rounds only the physical VM extent to APR granularity. */
struct heap_block {
        unsigned int words;
        struct heap_block *next;
};

static struct heap_block *heap_free;

/* Round the heap block header size up to whole kword_t words. */
static unsigned int
heap_header_words(void)
{
        return (sizeof(struct heap_block) + sizeof(kword_t) - 1U) /
            sizeof(kword_t);
}

/* Round a size expressed in C character units up to whole kword_t words. */
static unsigned int
heap_data_words(unsigned int chars)
{
        return (chars + sizeof(kword_t) - 1U) / sizeof(kword_t);
}

/* Return the magnitude of the signed integer using conditional negation. */
int
abs(int value)
{
        return value < 0 ? -value : value;
}

/*
 * Parse optional sign and decimal digits after space, tab, LF or CR; return
 * zero for a null pointer.
 */
int
atoi(char *text)
{
        int sign;
        int value;

        if (text == 0)
                return 0;
        while (*text == ' ' || *text == '\t' || *text == '\n' ||
            *text == '\r')
                ++text;
        sign = 1;
        if (*text == '-') {
                sign = -1;
                ++text;
        } else if (*text == '+') {
                ++text;
        }
        value = 0;
        while (*text >= '0' && *text <= '9') {
                value = value * 10 + (*text - '0');
                ++text;
        }
        return sign * value;
}

/*
 * Set the process data break to a word address via dsys_brk; return zero on
 * success or -1.
 */
int
brk(void *address)
{
        kword_t word;

        word = (kword_t)(unsigned long)address;
        return dsys_brk(word) == word ? 0 : -1;
}

/*
 * Adjust the process break by a signed count of C character units, rounding
 * the magnitude up to whole words. Return the old break or (void *)-1.
 */
void *
sbrk(long increment)
{
        kword_t current;
        kword_t next;
        unsigned long chars;
        unsigned long words;

        current = dsys_brk(0UL);
        if (current == (kword_t)-1L)
                return (void *)-1L;
        if (increment >= 0) {
                chars = (unsigned long)increment;
                words = (chars + sizeof(kword_t) - 1UL) / sizeof(kword_t);
                if (words > LIBC_USER_ADDR_MASK - current)
                        return (void *)-1L;
                next = current + (kword_t)words;
        } else {
                chars = (unsigned long)(-increment);
                words = (chars + sizeof(kword_t) - 1UL) / sizeof(kword_t);
                if (words > current)
                        return (void *)-1L;
                next = current - (kword_t)words;
        }
        if (dsys_brk(next) != next)
                return (void *)-1L;
        return (void *)(unsigned long)current;
}

/*
 * Allocate word-aligned storage from an address-ordered free list,
 * splitting blocks or extending the process break; return null on failure.
 */
void *
malloc(unsigned int chars)
{
        struct heap_block **link;
        struct heap_block *block;
        struct heap_block *split;
        unsigned int header;
        unsigned int need;
        unsigned int remain;
        kword_t current;
        kword_t next;

        if (chars == 0U)
                chars = 1U;
        header = heap_header_words();
        if (chars > (~0U) - (sizeof(kword_t) - 1U))
                return 0;
        need = header + heap_data_words(chars);
        if (need < header || need > (~0U) - header)
                return 0;

        link = &heap_free;
        while ((block = *link) != 0) {
                if (block->words >= need) {
                        remain = block->words - need;
                        if (remain > header) {
                                split = (struct heap_block *)
                                    ((kword_t *)block + need);
                                split->words = remain;
                                split->next = block->next;
                                *link = split;
                                block->words = need;
                        } else {
                                *link = block->next;
                        }
                        block->next = 0;
                        return (void *)((kword_t *)block + header);
                }
                link = &block->next;
        }

        current = dsys_brk(0UL);
        if (current == (kword_t)-1L ||
            (kword_t)need > LIBC_USER_ADDR_MASK - current)
                return 0;
        next = current + (kword_t)need;
        if (dsys_brk(next) != next)
                return 0;
        block = (struct heap_block *)(unsigned long)current;
        block->words = need;
        block->next = 0;
        return (void *)((kword_t *)block + header);
}

/*
 * Return a non-null allocation to the address-ordered free list and
 * coalesce adjacent free blocks.
 */
void
free(void *ptr)
{
        struct heap_block *block;
        struct heap_block *cur;
        struct heap_block *prev;
        unsigned int header;

        if (ptr == 0)
                return;
        header = heap_header_words();
        block = (struct heap_block *)((kword_t *)ptr - header);
        prev = 0;
        cur = heap_free;
        while (cur != 0 && (unsigned long)cur < (unsigned long)block) {
                prev = cur;
                cur = cur->next;
        }
        block->next = cur;
        if (cur != 0 && (kword_t *)block + block->words == (kword_t *)cur) {
                block->words += cur->words;
                block->next = cur->next;
        }
        if (prev != 0 && (kword_t *)prev + prev->words == (kword_t *)block) {
                prev->words += block->words;
                prev->next = block->next;
        } else if (prev != 0) {
                prev->next = block;
        } else {
                heap_free = block;
        }
}

extern void *memset(void *, int, unsigned int);
extern void *memcpy(void *, void *, unsigned int);

/*
 * Check multiplication overflow, allocate count times size C character
 * units and clear the allocated bytes on success.
 */
void *
calloc(unsigned int count, unsigned int size)
{
        unsigned int chars;
        void *ptr;

        if (count != 0U && size > (~0U) / count)
                return 0;
        chars = count * size;
        ptr = malloc(chars);
        if (ptr != 0)
                (void)memset(ptr, 0, chars);
        return ptr;
}

/* Resize in place before copying: consume the immediately following free
 * block, or grow the process break when the allocation is at the top.
 * The free list is address ordered; no additional bookkeeping is needed.
 * On failure the original allocation and its contents remain intact. */
void *
realloc(void *ptr, unsigned int chars)
{
        struct heap_block *block;
        struct heap_block **link;
        struct heap_block *nextfree;
        struct heap_block *tail;
        void *newptr;
        unsigned int header;
        unsigned int need;
        unsigned int extra;
        unsigned int remain;
        unsigned int oldchars;
        kword_t current;

        if (ptr == 0)
                return malloc(chars);
        if (chars == 0U) {
                free(ptr);
                return 0;
        }
        header = heap_header_words();
        block = (struct heap_block *)((kword_t *)ptr - header);
        if (chars > (~0U) - (sizeof(kword_t) - 1U))
                return 0;
        need = header + heap_data_words(chars);
        if (need < header)
                return 0;
        oldchars = (block->words - header) * sizeof(kword_t);
        if (need <= block->words) {
                /* Return a sufficiently large tail to the allocator. */
                remain = block->words - need;
                if (remain > header) {
                        block->words = need;
                        tail = (struct heap_block *)((kword_t *)block + need);
                        tail->words = remain;
                        tail->next = 0;
                        free((kword_t *)tail + header);
                }
                return ptr;
        }
        extra = need - block->words;
        link = &heap_free;
        while ((nextfree = *link) != 0 && nextfree < block)
                link = &nextfree->next;
        if (nextfree == (struct heap_block *)((kword_t *)block + block->words)) {
                if (nextfree->words >= extra) {
                        remain = nextfree->words - extra;
                        if (remain > header) {
                                tail = (struct heap_block *)((kword_t *)nextfree + extra);
                                /* A one-word advance overlaps the old next
                                 * field. Preserve it before writing words. */
                                tail->next = nextfree->next;
                                tail->words = remain;
                                *link = tail;
                                block->words = need;
                        } else {
                                *link = nextfree->next;
                                block->words += nextfree->words;
                        }
                        return ptr;
                }
                /* A free neighbor reaches the break: grow it as one block. */
                current = dsys_brk(0UL);
                if ((kword_t *)nextfree + nextfree->words == (kword_t *)(unsigned long)current &&
                    (kword_t)(extra - nextfree->words) <= LIBC_USER_ADDR_MASK - current &&
                    dsys_brk(current + (kword_t)(extra - nextfree->words)) ==
                        current + (kword_t)(extra - nextfree->words)) {
                        *link = nextfree->next;
                        block->words = need;
                        return ptr;
                }
        } else {
                current = dsys_brk(0UL);
                if ((kword_t *)block + block->words == (kword_t *)(unsigned long)current &&
                    (kword_t)extra <= LIBC_USER_ADDR_MASK - current &&
                    dsys_brk(current + (kword_t)extra) == current + (kword_t)extra) {
                        block->words = need;
                        return ptr;
                }
        }
        newptr = malloc(chars);
        if (newptr == 0)
                return 0;
        (void)memcpy(newptr, ptr, oldchars);
        free(ptr);
        return newptr;
}

/* Exchange two elements byte by byte in C character units. */
static void
qsort_swap(unsigned char *a, unsigned char *b, unsigned int size)
{
        unsigned char c;

        while (size-- != 0U) {
                c = *a;
                *a++ = *b;
                *b++ = c;
        }
}

/* In-place heapsort avoids recursion and auxiliary heap consumption. */
void
qsort(void *base, unsigned int count, unsigned int size,
    int (*compare)(const void *, const void *))
{
        unsigned char *bytes;
        unsigned int start;
        unsigned int end;
        unsigned int root;
        unsigned int child;

        if (base == 0 || compare == 0 || count < 2U || size == 0U)
                return;
        bytes = (unsigned char *)base;
        start = count / 2U;
        end = count;
        for (;;) {
                if (start != 0U) {
                        --start;
                        root = start;
                } else {
                        if (--end == 0U)
                                return;
                        qsort_swap(bytes, bytes + end * size, size);
                        root = 0U;
                }
                for (;;) {
                        unsigned char *selected;
                        unsigned char *parent;

                        child = root * 2U + 1U;
                        if (child >= end)
                                break;
                        /* Reuse the selected child's address across both
                         * comparisons and the swap.  */
                        selected = bytes + child * size;
                        if (child + 1U < end) {
                                unsigned char *right = selected + size;
                                if (compare(selected, right) < 0) {
                                        ++child;
                                        selected = right;
                                }
                        }
                        parent = bytes + root * size;
                        if (compare(parent, selected) >= 0)
                                break;
                        qsort_swap(parent, selected, size);
                        root = child;
                }
        }
}
