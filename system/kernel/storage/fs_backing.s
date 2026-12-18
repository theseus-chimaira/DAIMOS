; fs_backing.s -- compact filesystem-independent backing dispatch.
;
; A backing descriptor contains packed read/write callback addresses, one
; adapter-private word, and the exported logical block count.  No filesystem
; or device policy lives here.

        .text
        .globl  fs_backing_read
        .globl  fs_backing_write
        .globl  kret_neg1
        .globl  mfsdev_d6set_reads
        .globl  mfsdev_d6set_writes
        .globl  mfsdev_storage_errors

; int fs_backing_read(backing, logical, block)
; Callback ABI: AC1=opaque, AC2=logical, AC3=block.
fs_backing_read:
        jumpe   1,kret_neg1
        jumpe   3,kret_neg1
        jumpl   2,kret_neg1
        caml    2,2(1)
        jrst    kret_neg1
        move    4,(1)
        hlrz    4,4
        jumpe   4,kret_neg1
        move    1,1(1)
        jrst    (4)

; int fs_backing_write(backing, logical, block)
fs_backing_write:
        jumpe   1,kret_neg1
        jumpe   3,kret_neg1
        jumpl   2,kret_neg1
        caml    2,2(1)
        jrst    kret_neg1
        move    4,(1)
        hrrz    4,4
        jumpe   4,kret_neg1
        move    1,1(1)
        jrst    (4)


; Root-storage bridge used while the boot root still exposes a singleton
; BLOCKSET service.  AC1 (backing opaque) is deliberately ignored; a future
; descriptor-backed adapter can consume it without changing filesystem code.
        .globl  fs_backing_root_read
        .globl  fs_backing_root_write
        .globl  fs_backing_root_read_jump
        .globl  fs_backing_root_write_jump
fs_backing_root_read:
        move    1,2
        move    2,3
; Call slot bound to the root logical read provider; count only successful
; reads.
fs_backing_root_read_jump:
        pushj   17,0
        jumpn   1,fs_backing_root_error
        aos     mfsdev_d6set_reads
        popj    17,

; Adapt the descriptor callback to the root logical write ABI; ignore
; opaque AC1.
fs_backing_root_write:
        move    1,2
        move    2,3
; Call slot bound to the root logical write provider; count only successful
; writes.
fs_backing_root_write_jump:
        pushj   17,0
        jumpn   1,fs_backing_root_error
        aos     mfsdev_d6set_writes
        popj    17,

fs_backing_root_error:
        ; Account a failed *logical* D6SET transfer, and return its error.
        ; This adapter has no public mount ID and must never decide which
        ; filesystem is fatal.  The actual D6FS read/write caller now uses
        ; the v1538 provider+mount root gate: a failed required ROOT I/O
        ; HALTs, while identical secondary I/O remains a local error.
        ; This replaces the obsolete v1513 permanent-media-loss policy.
        aos     mfsdev_storage_errors+4 ; D6SET0 logical backing failure
        popj    17,

; Direct-device bridge.  The opaque word packs selector,,base.  Plain
; selectors 0..3 retain the historical DSK270 ABI.  Selector bit 0400000
; chooses DRM236.  Bit 0200000 changes the low four selector bits from one unit
; number into a four-member mask and applies the same equal-size one-block
; INTERLEAVE policy as BLOCKSET.  Bit 0100000 marks only the boot root so the
; shared direct adapter can account D6SET logical I/O without counting
; unrelated secondary D6FS mounts.  No extra resident descriptor is needed.
;
; The DRM jumps default to failure and MINIT patches them only when the DRM236
; service is present, so an untrusted handoff cannot jump through address zero.
        .globl  fs_backing_direct_read
        .globl  fs_backing_direct_write
        .globl  fs_backing_direct_read_jump
        .globl  fs_backing_direct_write_jump
        .globl  fs_backing_direct_drm_read_jump
        .globl  fs_backing_direct_drm_write_jump
; Read via the packed direct-device or interleaved-set selector in AC1.
fs_backing_direct_read:
        setz    7,
        jrst    fs_backing_direct_io

; Write via the same physical mapper, selecting the write path in AC7.
fs_backing_direct_write:
        movei   7,1

; AC1=selector,,base, AC2=logical block, AC3=buffer, AC7=write flag.
fs_backing_direct_io:
        move    4,1
        hlrz    6,4                     ; preserve selector/device flags
        hrrz    4,4                     ; common physical base
fs_backing_direct_not_root:
        trnn    6,0200000               ; compact INTERLEAVE set?
        jrst    fs_backing_direct_single

        ; Count the present units in the four-bit member mask.
        move    0,6
        andi    0,017
        jumpe   0,kret_neg1
        setz    5,
fs_backing_direct_count:
        trne    0,1
        aoj     5,
        lsh     0,-1
        jumpn   0,fs_backing_direct_count

        ; Equal-size one-block interleave: quotient is member-relative block,
        ; remainder is the ordinal present member selected for this request.
        move    1,2
        setz    0,
        div     0,5
        move    2,0
        add     2,4
        move    0,6
        andi    0,017
        setz    5,                       ; physical unit index
fs_backing_direct_select:
        trnn    0,1
        jrst    fs_backing_direct_next
        sojl    1,fs_backing_direct_dispatch
fs_backing_direct_next:
        lsh     0,-1
        aoja    5,fs_backing_direct_select

fs_backing_direct_single:
        move    1,6
        andi    1,07
        add     2,4

fs_backing_direct_dispatch:
        ; Set mapping leaves the chosen physical unit in AC5; direct mapping
        ; leaves it in AC1.  The set tag distinguishes the two cases cheaply.
        trnn    6,0200000
        jrst    fs_backing_direct_have_unit
        move    1,5
fs_backing_direct_have_unit:
        trne    6,0100000               ; boot-root logical request?
        jrst    fs_backing_direct_root
        trne    6,0400000
        jrst    fs_backing_direct_drm
; MINIT-patched DSK read tail entry; reject I/O until bound.
fs_backing_direct_read_jump:
        jumpe   7,kret_neg1           ; KINIT patches RH to DSK read
; MINIT-patched DSK write tail entry; reject I/O until bound.
fs_backing_direct_write_jump:
        jrst    kret_neg1             ; KINIT patches RH to DSK write

; MINIT-patched DRM read tail entry for non-root requests; AC7 selects
; write.
fs_backing_direct_drm:
fs_backing_direct_drm_read_jump:
        jumpe   7,kret_neg1           ; KINIT patches RH to DRM read
; MINIT-patched DRM write tail entry, initially refusing requests.
fs_backing_direct_drm_write_jump:
        jrst    kret_neg1

; The root tag is the only case in which direct-device I/O also represents a
; logical D6SET request.  Call through the same patch slots so the physical
; driver retains its own accounting, then account the logical completion once.
fs_backing_direct_root:
        trne    6,0400000
        jrst    fs_backing_direct_root_drm
        jumpn   7,fs_backing_direct_root_write
        .globl  fs_backing_direct_root_read_call
; Call the bound DSK read bridge and return through root-only accounting.
fs_backing_direct_root_read_call:
        pushj   17,kret_neg1
        jrst    fs_backing_direct_root_done
fs_backing_direct_root_write:
        .globl  fs_backing_direct_root_write_call
; Call the bound DSK write bridge and return through root-only accounting.
fs_backing_direct_root_write_call:
        pushj   17,kret_neg1
        jrst    fs_backing_direct_root_done
fs_backing_direct_root_drm:
        jumpn   7,fs_backing_direct_root_drm_write
        .globl  fs_backing_direct_root_drm_read_call
; Call the bound DRM read bridge and return through root-only accounting.
fs_backing_direct_root_drm_read_call:
        pushj   17,kret_neg1
        jrst    fs_backing_direct_root_done
fs_backing_direct_root_drm_write:
        .globl  fs_backing_direct_root_drm_write_call
; Call the bound DRM write bridge and return through root-only accounting.
fs_backing_direct_root_drm_write_call:
        pushj   17,kret_neg1
fs_backing_direct_root_done:
        jumpn   1,fs_backing_root_error
        jumpe   7,fs_backing_direct_root_read_done
        aos     mfsdev_d6set_writes
        popj    17,
fs_backing_direct_root_read_done:
        aos     mfsdev_d6set_reads
        popj    17,
