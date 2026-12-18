; KCORE ABI and single authoritative backing store state.
; Each entry refuses requests until MINIT binds the corresponding SWAP export.
        .text
        .globl backstore_bitmap_words
        .globl backstore_init
        .globl backstore_alloc
        .globl backstore_free
        .globl backstore_verify_allocated
        .globl kret_neg1
; Return bitmap words required for the block count in AC1 via SWAP export
; 2.
backstore_bitmap_words: jrst kret_neg1
; Bind caller bitmap and pool size, reset usage and disable allocation via
; export 3.
backstore_init: jrst kret_neg1
; Allocate a contiguous run subject to the free reserve via SWAP export 4.
backstore_alloc: jrst kret_neg1
; Release a fully owned run via SWAP export 5; refuse invalid ownership.
backstore_free: jrst kret_neg1
; Check full run ownership even when new allocations are disabled (export
; 6).
backstore_verify_allocated: jrst kret_neg1
        .bss
        .globl backstore_bitmap
        .globl backstore_blocks
        .globl backstore_blocks_used
        .globl backstore_enabled
; Managed-core address of the one-bit-per-block allocation map.
backstore_bitmap: .block 1
; Total logical blocks in the configured backing pool.
backstore_blocks: .block 1
; Number of allocated blocks, shared by swap and other backing owners.
backstore_blocks_used: .block 1
; Gate new allocations; existing owners may still verify and release runs.
backstore_enabled: .block 1
