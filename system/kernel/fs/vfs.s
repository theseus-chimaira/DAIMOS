; vfs.s -- compact resident VFS primitives for PDP-6/PDP-10.
        .text
        .globl  file_table
        .globl  fs_namespace_epoch_v1936
        .globl  kret_zero
        .globl  kret_one
        .globl  kret_neg1
        .globl  kret_busy


; Compact namespace operations.  These use the permanent register-provider
; ABI directly and keep only values that must survive a provider call on the
; PDP-6 stack.
        .globl  vfs_mount_target_base
        .globl  vfs_mount_root_base
        .globl  vfs_mount_limit
        .globl  vfs_namespace_root
        .globl  mfsdev_lookup
        .globl  mfs_lookup_overlay_v20261210_16
        .globl  mfs_readdir_overlay_v20261210_16
        .globl  mfsproc_lookup
        .globl  pipe_fifo_mount_busy
        .globl  proc_swap_backing_busy
        .globl  proc_swap_mount_busy
        .globl  file_mount_busy_v1523

; int vfs_lookup(dir, name, nodep)
        .globl  vfs_lookup
vfs_lookup:
        jumpe   2,kret_neg1
        jumpe   3,kret_neg1
        camn    1,vfs_namespace_root
        jrst    vfs_lookup_overlay_v20261210_16
        camn    1,[030000000000]        ; /MONITOR
        jrst    vfs_lookup_overlay_v20261210_16
        jrst    vfs_lookup_provider
vfs_lookup_overlay_v20261210_16:
        push    17,1                   ; original dir for overlay miss
        pushj   17,mfs_lookup_overlay_v20261210_16
        jumpe   1,vfs_lookup_overlay_ok_v20261210_16
        pop     17,1
        jrst    vfs_lookup_provider
vfs_lookup_overlay_ok_v20261210_16:
        pop     17,0
        popj    17,

vfs_lookup_provider:
        push    17,1                   ; original directory
        push    17,3                   ; output pointer
        ldb     7,[POINT 6,1,5]
        cain    7,2
        jrst    vfs_lookup_device
        cain    7,3
        jrst    vfs_lookup_monitor_process
        movei   6,1                    ; FS_MRES_OP_LOOKUP
        pushj   17,fs_provider_reg_call
        jrst    vfs_lookup_return
vfs_lookup_device:
        pushj   17,mfsdev_lookup
        jrst    vfs_lookup_return
vfs_lookup_monitor_process:
        pushj   17,mfsproc_lookup
vfs_lookup_return:
        jumpn   1,vfs_lookup_pop
        pushj   17,vfs_inherit_mount_v20261210_23
        pushj   17,vfs_lookup_resolve_mount
        movem   4,(5)
vfs_lookup_pop:
        sub     17,kconst_2_2
        popj    17,

; Common successful provider result frame. At this call's entry the
; caller's output pointer is at -1, original vnode at -2. AC1 unchanged.
; AC4=result with inherited mount bits, AC5=output, AC6=scratch.
vfs_inherit_mount_v20261210_23:
        move    5,-1(17)
        move    4,(5)
        ldb     6,[POINT 6,-2(17),11]
        dpb     6,[POINT 6,4,11]
        popj    17,

; Mounted-target substitution is shared by the ordinary lookup path.
; AC4 = returned vnode, AC6/AC7 scratch. The loop uses MM-backed bases and
; KINIT's published slot count (four until unit inventory is validated).
vfs_lookup_resolve_mount:
        setz    6,
vfs_lookup_mount_loop:
        move    7,vfs_mount_target_base
        add     7,6
        move    7,(7)
        came    7,4
        jrst    vfs_lookup_mount_next
        move    7,vfs_mount_root_base
        add     7,6
        move    4,(7)
vfs_lookup_mount_next:
        addi    6,1
        camge   6,vfs_mount_limit
        jrst    vfs_lookup_mount_loop
        popj    17,

; int vfs_readdir(dir, off, ent)
        .globl  vfs_readdir
vfs_readdir:
        jumpe   3,kret_neg1
        camn    1,vfs_namespace_root
        jrst    mfs_readdir_overlay_v20261210_16
        camn    1,[030000000000]        ; /MONITOR
        jrst    mfs_readdir_overlay_v20261210_16
        jrst    vfs_readdir_raw

; Common parent lookup after mount-root crossing.  AC1=node, AC2=parentp.
vfs_parent_raw_asm:
        ldb     7,[POINT 6,1,5]
        caie    7,2
        cain    7,3
        jrst    mfs_parent_v20261210_16
        push    17,1                   ; original node for mount inheritance
        push    17,2                   ; parent output pointer
        setz    3,
        movei   6,4                    ; FS_MRES_OP_PARENT
        pushj   17,fs_provider_reg_call
vfs_parent_return:
        jumpn   1,vfs_parent_pop
        pushj   17,vfs_inherit_mount_v20261210_23
        movem   4,(5)
vfs_parent_pop:
        sub     17,kconst_2_2
        popj    17,
; int vfs_parent(node, parentp)
        .globl  vfs_parent
vfs_parent:
        jumpe   2,kret_neg1
        came    1,vfs_namespace_root
        jrst    vfs_parent_mount
        movem   1,(2)
        jrst    kret_zero
vfs_parent_mount:
        ; AC3 may hold the caller's name/output context. The mount slot
        ; resolver uses AC4, so extract directly into AC4.
        pushj   17,vfs_parent_resolve_slot
        jrst    vfs_parent_raw_asm

; Common mount-root boundary resolver for vfs_parent and vfs_parent_name.
; AC1 = vnode; AC4/AC5 scratch. Validate the public mount id here.
; The fixed-array addressing is isolated here, ready for the coordinated
; boot-sized slab cutover; AC2/AC3 (caller pointers) must remain untouched.
vfs_parent_resolve_slot:
        ldb     4,[POINT 6,1,11]
        sojl    4,vfs_parent_no_cross_v20261210_23
        caml    4,vfs_mount_limit
        popj    17,
        move    5,vfs_mount_root_base
        add     5,4
        move    5,(5)
        came    5,1
        popj    17,
        move    1,vfs_mount_target_base
        add     1,4
        move    1,(1)
vfs_parent_no_cross_v20261210_23:
        popj    17,

; int vfs_parent_name(node, parentp, namep)
; MonitorFS directories use this same component-name path as mounted providers,
; so getcwd needs no synthetic absolute-path formatter.
        .globl  vfs_parent_name
        .globl  mfs_parent_v20261210_16
        .globl  mfs_parent_name_v20261210_16
vfs_parent_name:
        jumpe   2,kret_neg1
        jumpe   3,kret_neg1
        camn    1,vfs_namespace_root
        jrst    kret_neg1
        pushj   17,vfs_parent_resolve_slot
vfs_parent_name_dispatch:
        ldb     7,[POINT 6,1,5]
        caie    7,2
        cain    7,3
        jrst    mfs_parent_name_v20261210_16
        push    17,1
        push    17,2
        movei   6,5                    ; FS_MRES_OP_PARENT_NAME
        pushj   17,fs_provider_reg_call
        jrst    vfs_parent_return

; Direct request-free mutation leaves.  The fifth C argument is at -1(17).
        .globl  fs_provider_reg_call
        .globl  kret_neg2
        .globl  vfs_create_op
        .globl  vfs_create
vfs_create:
        movei   5,6                    ; FS_MRES_OP_CREATE
        jrst    vfs_create_common
        .globl  vfs_mkfifo
vfs_mkfifo:
        ldb     5,[POINT 6,1,5]
        andi    5,075                  ; providers 4 and 6 both become 4
        caie    5,4
        jrst    kret_neg2
        ori     3,010000               ; private CREATE-as-FIFO marker
        movei   5,6                    ; reuse FS_MRES_OP_CREATE
        jrst    vfs_create_common
        .globl  vfs_mkdir
vfs_mkdir:
        movei   5,7                    ; FS_MRES_OP_MKDIR
vfs_create_common:
        move    6,file_table
        move    6,040(6)               ; u-area 066: UID/GID/UMASK word
        ldb     6,[POINT 9,6,26]       ; packed UMASK9
        andca   6,3                    ; mode &= ~umask
        push    17,4                   ; nodep as C arg 5
        move    4,6                    ; masked mode for request
        move    3,2
        move    2,1
        move    1,5
        pushj   17,vfs_create_op
        sub     17,kconst_1_1
        popj    17,

; int vfs_create_op(op, dir, name, mode, nodep)
vfs_create_op:
        skipn   5,-1(17)
        jrst    kret_neg1
        ldb     7,[POINT 6,2,5]
        caie    1,7                    ; MKDIR
        jrst    vfs_create_policy
        cain    7,5                    ; DTFS has no directories
        jrst    kret_neg2
vfs_create_policy:
        move    7,2
        pushj   17,vfs_readonly_probe_v20261211_26
        jumpn   0,kret_neg1
        move    6,1                    ; operation
        add     17,kconst_3_3
        movem   5,(17)                 ; caller nodep
        movem   2,-1(17)               ; dir for mount inheritance
        setzm   -2(17)                 ; provider result node
        ldb     7,[POINT 6,2,5]
        move    1,2                    ; provider a = dir
        move    2,3                    ; provider b = name
        move    3,4                    ; provider c = mode
        movei   4,-2(17)               ; provider d = result nodep
        jrst    vfs_create_dispatch_v445
vfs_create_dispatch_v445:
        cain    6,010                  ; SYMLINK request e is unused
        setz    5,
        pushj   17,fs_provider_reg_call
vfs_create_store_result:
        jumpn   1,vfs_create_done
        move    3,-2(17)
        ldb     4,[POINT 6,-1(17),11]
        dpb     4,[POINT 6,3,11]
        movem   3,@(17)                ; publish via stacked caller nodep
vfs_create_done:
        sub     17,kconst_3_3
        popj    17,

; int vfs_symlink(dir, name, counted_target, nodep)
        .globl  vfs_symlink
vfs_symlink:
        jumpe   4,kret_neg1
        push    17,4                   ; fifth argument: output vnode
        move    4,3                    ; fourth argument: counted target
        move    3,2                    ; third argument: leaf name
        move    2,1                    ; second argument: parent vnode
        movei   1,010                  ; FS_MRES_OP_SYMLINK
        pushj   17,vfs_create_op
        sub     17,kconst_1_1
        popj    17,

; int vfs_rename(olddir, oldname, newdir, newname)
        .globl  vfs_rename
vfs_rename:
        move    7,1
        pushj   17,vfs_readonly_probe_v20261211_26
        jumpn   0,kret_neg1
        move    7,3
        pushj   17,vfs_readonly_probe_v20261211_26
        jumpn   0,kret_neg1
        ; Namespace identity is provider[35:30], mount[29:24].
        ; Compare both fields at once, excluding local kind and index.
        move    7,1
        xor     7,3
        tdne    7,[0777700000000]
        jrst    kret_neg1
        ldb     7,[POINT 6,1,5]       ; provider ABI: AC7 must not retain XOR
        movei   6,012                  ; FS_MRES_OP_RENAME
        jrst    fs_provider_reg_call

        .globl  vfs_name_valid
; int vfs_name_valid(const struct vfs_name *name)
; Common filesystem namespace rule: non-empty SIXBIT names fit VFS_NAME_WORDS.
vfs_name_valid:
        jumpe   1,kret_zero
        move    2,(1)
        jumple  2,kret_zero
        caile   2,030                    ; VFS_NAME_MAX_CHARS = 24
        jrst    kret_zero
        jrst    kret_one

; int vfs_name_words_equal(const kword_t *a, const kword_t *b,
;     unsigned int count)
; Shared canonical VFS-name word comparison.  Callers use four words for a
; packed on-media name and five for a complete struct vfs_name.
        .globl  vfs_name_words_equal
vfs_name_words_equal:
        jumpe   3,vfs_name_words_equal_yes
vfs_name_words_equal_loop:
        move    4,(1)
        came    4,(2)
        jrst    kret_zero
        aoj     1,
        aoj     2,
        sojg    3,vfs_name_words_equal_loop
vfs_name_words_equal_yes:
        jrst    kret_one

; void vfs_name_from_words(const kword_t *src, struct vfs_name *dst)
; Copy one canonical four-word packed SIXBIT name and derive its character
; count.  Filesystem providers use this when materializing names from media.
        .globl  vfs_name_from_words
vfs_name_from_words:
        push    17,1                    ; source words
        push    17,2                    ; destination vfs_name
        movei   2,030
        pushj   17,vfs_sixbit_name_chars
        move    4,1                    ; derived character count
        move    1,-1(17)
        move    2,(17)
        movei   5,1(2)
        hrl     5,1
        blt     5,4(2)
        movem   4,(2)
        sub     17,kconst_2_2
        popj    17,

; int vfs_name_is6(const struct vfs_name *name, kword_t word,
;     unsigned int chars)
        .globl  vfs_name_is6
vfs_name_is6:
        ; Current callers always pass a valid vfs_name pointer.
        camn    3,(1)
        came    2,1(1)
        jrst    kret_zero
        jrst    kret_one

; unsigned int vfs_sixbit_name_chars(words, maxchars)
; Return the last nonzero character position in a packed SIXBIT name.
        .globl  vfs_sixbit_name_chars
vfs_sixbit_name_chars:
        jumpe   1,kret_zero
        jumpe   2,kret_zero
        caile   2,030                    ; VFS names are at most 24 chars
        jrst    kret_zero
        move    3,[POINT 6,0]
        hrr     3,1
        setz    4,                       ; last nonzero position
        setz    5,                       ; current position
vfs_name_chars_loop:
        ildb    6,3
        addi    5,1
        jumpe   6,vfs_name_chars_next
        move    4,5
vfs_name_chars_next:
        came    5,2
        jrst    vfs_name_chars_loop
        move    1,4
        popj    17,


; MRES-backed VFS leaf operations.  AC6 carries the FS_MRES operation and AC7
; the dynamic provider.  Tail-calling the resident register bridge avoids an
; executive programmed-operator trap while retaining the compact request-free
; ABI and the movable-provider indirection.
        .globl  mfsdev_readdir
        .globl  mfsproc_readdir
        .globl  mfsdev_stat
        .globl  mfsproc_stat

        .globl  vfs_readdir_raw
vfs_readdir_raw:
        ldb     7,[POINT 6,1,5]
        cain    7,2
        jrst    mfsdev_readdir
        cain    7,3
        jrst    mfsproc_readdir
        movei   6,2                    ; FS_MRES_OP_READDIR
        jrst    fs_provider_reg_call

        .globl  vfs_stat
vfs_stat:
        ; Providers without persistent ownership are root-owned by default.
        setzm   4(2)
        setzm   5(2)
        setzm   6(2)                    ; mtime unknown unless provider supplies it
        ldb     7,[POINT 6,1,5]
        cain    7,2
        jrst    mfsdev_stat
        cain    7,3
        jrst    mfsproc_stat
        movei   6,3                    ; FS_MRES_OP_STAT
        jrst    fs_provider_reg_call

        .globl  vfs_unlink
vfs_unlink:
        movei   6,11                   ; FS_MRES_OP_UNLINK
        jrst    vfs_mutate2

        .globl  vfs_truncate
vfs_truncate:
        movei   6,13                   ; FS_MRES_OP_TRUNCATE
        jrst    vfs_write_frame_v20261211_26

        .globl  vfs_chmod
vfs_chmod:
        movei   6,14                   ; FS_MRES_OP_CHMOD
vfs_mutate2:
vfs_mutate3:
        move    7,1
        pushj   17,vfs_readonly_probe_v20261211_26
        jumpn   0,kret_neg1
        ldb     7,[POINT 6,1,5]
        jrst    fs_provider_reg_call

; CHMOD is the compact common setattr provider slot.  Ordinary modes are <=07777;
; private commands carry provider-independent values in AC3:
;   AC2 0100000 = CHOWN, AC3 = UID9,,GID9
;   AC2 0100001 = UTIME, AC3 = TIME36.
; Providers that cannot represent an attribute reject the private command.
        .globl  vfs_chown
        .globl  vfs_utime
vfs_chown:
        caile   2,0777
        jrst    kret_neg1
        caile   3,0777
        jrst    kret_neg1
        lsh     2,011
        ior     3,2
        movei   2,0100000
        jrst    vfs_setattr
vfs_utime:
        move    3,2
        movei   2,0100001
vfs_setattr:
        jrst    vfs_chmod              ; same provider operation and frame

        .globl  vfs_read_words
        .globl  pipe_read_words
vfs_read_words:
        hlrz    7,1
        cain    7,070001               ; PIPE_PROVIDER, PIPE_KIND_STREAM
        jrst    pipe_read_words
        lsh     7,-014                 ; provider
        cain    7,3
        jrst    mfsproc_read_words
        jrst    vfs_read_words_provider
vfs_read_words_provider:
        movei   6,15                   ; FS_MRES_OP_READ_WORDS
        jrst    fs_provider_reg_call

        .globl  vfs_write_words
        .globl  pipe_write_words
vfs_write_words:
        hlrz    7,1
        cain    7,070001               ; PIPE_PROVIDER, PIPE_KIND_STREAM
        jrst    pipe_write_words
        movei   6,16                   ; FS_MRES_OP_WRITE_WORDS
vfs_write_frame_v20261211_26:
        push    17,1
        push    17,2
        push    17,3
        push    17,4
vfs_write_guard_v449:
        pushj   17,vfs_readonly
        jumpn   1,vfs_write_words_ro
        move    1,-3(17)
        pushj   17,proc_swap_backing_busy
        jumpn   1,vfs_write_words_ro
        pop     17,4
        pop     17,3
        pop     17,2
        pop     17,1
        ldb     7,[POINT 6,1,5]
        jrst    fs_provider_reg_call
vfs_write_words_ro:
        sub     17,kconst_4_4
        jrst    kret_neg1

        .globl  vfs_sync
vfs_sync:
        ldb     7,[POINT 6,1,5]
        cail    7,5                    ; DTFS_PROVIDER
        cail    7,7                    ; one past D6FS_PROVIDER
        jrst    kret_zero
        movei   6,17                   ; FS_MRES_OP_SYNC
        jrst    fs_provider_reg_call

; One 128-word filesystem transfer workspace.  Filesystem providers serialize
; through the resident VFS entry path, so D6FS and DTFS must not each reserve
; a private full-block transfer buffer.
        .bss
        .globl  fs_block_workspace
fs_block_workspace:
        .block  0200
        .text

; Character I/O is stream/device-only.  Regular files are word streams.
; A PIPE is also a stream: READCHAR/WRITECHAR transfer one full native
; word (the caller's character value), using the same queue and wakeups
; as READ_WORDS/WRITE_WORDS. No byte packing or extra RAM is needed.
        .globl  mfsproc_read_words
        .globl  mfsdev_readchar

; int vfs_readchar(vnode_t node, kword_t off, unsigned int *chp)
        .globl  vfs_readchar
vfs_readchar:
        jumpe   3,kret_neg1
        hlrz    4,1
        caie    4,070001               ; native PIPE stream vnode
        jrst    vfs_readchar_device_v901
        movei   4,1                    ; one complete 36-bit word
        jrst    pipe_read_words
vfs_readchar_device_v901:
        ldb     4,[POINT 6,1,5]
        cain    4,2
        jrst    mfsdev_readchar
        jrst    kret_neg1

; int vfs_writechar(vnode_t node, kword_t off, unsigned int ch)
        .globl  vfs_writechar
vfs_writechar:
        hlrz    4,1
        caie    4,070001               ; native PIPE stream vnode
        jrst    vfs_writechar_device_v901
        push    17,3                   ; one-word character source
        movei   3,(17)
        movei   4,1
        pushj   17,pipe_write_words
        sub     17,kconst_1_1
        caie    1,1                    ; WRITECHAR returns zero, not count
        jrst    kret_neg1
        jrst    kret_zero
vfs_writechar_device_v901:
        ldb     4,[POINT 6,1,5]
        caie    4,2
        jrst    kret_neg1
        ldb     4,[POINT 6,1,17]
        caie    4,2
        jrst    kret_neg1
        jrst    kret_busy          ; VFS_DEVICE_IO = -3

; Compact 36-bit policy supports up to 26 mounts without adding RAM:
; bits 0..25: RO bitmap, bits 26..30: public SWAP owner (0 = free),
; bits 31..35: public LOGSTORE owner (0 = free). No unused policy bits.
; Exclusive reservation owners replace two 26-bit masks because exactly one
; mount may own each type.  Keep this one word in the dead MonitorFS input
; counter slot; no extra MM allocation or resident arrays are necessary.
        .globl  vfs_readonly
vfs_readonly:
        move    2,0                    ; old public ABI: AC2/3 scratch
        move    3,7
        move    7,1
        pushj   17,vfs_readonly_probe_v20261211_26
        move    1,0
        move    7,3
        move    0,2
        popj    17,

; Internal leaf: AC7=vnode; AC0=readonly result, AC7 scratch.
; All request registers AC1..6 survive, including a full-width scalar.
; Same absent/unpublished mount semantics as the public query.
vfs_readonly_probe_v20261211_26:
        ldb     7,[POINT 6,7,11]
        sojl    7,vfs_readonly_clear_v20261211_26
        caml    7,vfs_mount_limit
        jrst    vfs_readonly_clear_v20261211_26
vfs_readonly_slot:
        add     7,vfs_mount_root_base
        skipn   (7)
        jrst    vfs_readonly_clear_v20261211_26
        sub     7,vfs_mount_root_base
        movn    7,7
        move    0,vfs_mount_policy
        lsh     0,0(7)
        andi    0,1
        popj    17,
vfs_readonly_clear_v20261211_26:
        setz    0,
        popj    17,

; int vfs_storage_release(mount, flags)
; Clear selected active reservation ownership for exactly one mounted instance.
        .globl  vfs_storage_release
vfs_storage_release:
        move    4,1                     ; save public mount ID
        sojl    1,kret_neg1       ; public mount id -> zero-based slot
        caml    1,vfs_mount_limit
        jrst    kret_neg1
        trne    2,0777357              ; only SWAP(020) | LOGSTORE(0400)
        jrst    kret_neg1
        jumpe   2,kret_zero
        trnn    2,020
        jrst    vfs_storage_release_log_check
        ldb     5,[POINT 5,vfs_mount_policy,9]
        came    5,4                    ; only actual owner may release
        jrst    kret_neg1
vfs_storage_release_log_check:
        trnn    2,0400
        jrst    vfs_storage_release_clear
        ldb     5,[POINT 5,vfs_mount_policy,4]
        came    5,4
        jrst    kret_neg1
vfs_storage_release_clear:
        setz    5,
        trne    2,020
        dpb     5,[POINT 5,vfs_mount_policy,9]
        trne    2,0400
        dpb     5,[POINT 5,vfs_mount_policy,4]
        jrst    kret_zero

; int vfs_mount(target, provider, kind, index, flags, rootp)
; int vfs_mount_prevalidated(target, provider, kind, index, flags, rootp)
;
; Runtime provider MOUNT_UNIT calls are already serialized.  Their syscall
; front-end validates the target directory before entering that lock, then
; uses the prevalidated entry below so vfs_mount does not recursively invoke
; another provider (and deadlock on the same serialization word).
        .globl  vfs_mount
        .globl  vfs_mount_prevalidated
vfs_mount:
        setz    0,                       ; validate nonzero target below
        jrst    vfs_mount_common
vfs_mount_prevalidated:
        movei   0,1                     ; caller already validated target
vfs_mount_common:
        skipn   -2(17)                  ; rootp
        jrst    kret_neg1
        jumpe   2,kret_neg1
        cail    2,0
        cail    2,0100                  ; provider <= 077
        jrst    kret_neg1
        cail    3,0
        cail    3,0100                  ; local kind <= 077
        jrst    kret_neg1
        cail    4,0
        caml    4,[01000000]            ; index <= 0777777
        jrst    kret_neg1
        move    5,-1(17)                ; flags
        trne    5,0777356              ; RDONLY(1), SWAP(020), LOGSTORE(0400)
        jrst    kret_neg1
        trnn    5,020
        jrst    vfs_mount_check_log_owner
        ldb     6,[POINT 5,vfs_mount_policy,9]
        jumpn   6,kret_neg1
vfs_mount_check_log_owner:
        trnn    5,0400
        jrst    vfs_mount_owner_checked
        ldb     6,[POINT 5,vfs_mount_policy,4]
        jumpn   6,kret_neg1
vfs_mount_owner_checked:
        jumpn   1,vfs_mount_nonroot_target
        skipe   vfs_namespace_root
        jrst    kret_neg1
        jrst    vfs_mount_find

vfs_mount_nonroot_target:
        jumpn   0,vfs_mount_find
vfs_mount_check_target:
        ; Preserve the four register arguments around vfs_stat().
        push    17,1
        push    17,2
        push    17,3
        push    17,4
        add     17,kconst_7_7               ; seven-word struct vfs_stat
        movei   2,-6(17)
        move    1,-012(17)
        pushj   17,vfs_stat
        jumpn   1,vfs_mount_stat_fail
        move    6,-6(17)                ; st.type
        movei   0,1
        hrli    0,-012(17)
        blt     0,4
        sub     17,kconst_13_13
        caie    6,1                     ; VFS_TYPE_DIR
        jrst    kret_neg1
        jrst    vfs_mount_find
vfs_mount_stat_fail:
        sub     17,kconst_13_13
        jrst    kret_neg1

vfs_mount_find:
        pushj   17,vfs_mount_find_slot
        jumpn   0,kret_neg1
        jrst    vfs_mount_found

; Find an unoccupied mount slot while rejecting an already mounted target.
; AC1 = target, AC7 = resulting slot, AC0 = status (0/-1); AC6 scratch.
; The target/root tables are MM-backed. KINIT still publishes capacity four
; until its hardware inventory and root membership are validated.
vfs_mount_find_slot:
        setz    7,
vfs_mount_find_loop:
        move    6,vfs_mount_root_base
        add     6,7
        skipn   (6)
        jrst    vfs_mount_find_free
        move    6,vfs_mount_target_base
        add     6,7
        move    6,(6)
        camn    6,1
        jrst    vfs_mount_find_full
        addi    7,1
        camge   7,vfs_mount_limit
        jrst    vfs_mount_find_loop
vfs_mount_find_full:
        seto    0,
        popj    17,
vfs_mount_find_free:
        setz    0,
        popj    17,

vfs_mount_found:
        ; v1560: a previously refused MM cleanup must not lose its exact
        ; retained DTFS scratch base when this public slot is recycled.
        ; The existing shared auxiliary slab stores D6FS reader ownership
        ; on D6FS slots and DTFS intent scratch on DTFS slots; no new RAM.
        caie    2,5                     ; DTFS_PROVIDER
        jrst    vfs_mount_aux_checked_v1560
        push    17,1                    ; preserve target vnode
        move    1,7                     ; exact zero-based selected slot
        pushj   17,vfs_dtfs_aux_empty_v1560
        move    6,1                     ; preserve status across pop
        pop     17,1
        jumpn   6,kret_neg1
vfs_mount_aux_checked_v1560:
        ; root = provider:6 | mount/kind:12 | index:18.
        move    5,4
        dpb     2,[POINT 6,5,5]
        dpb     3,[POINT 6,5,17]
        movei   6,1(7)
        dpb     6,[POINT 6,5,11]
        move    0,-1(17)               ; packed VFS_MOUNT_* flags
        pushj   17,vfs_mount_publish_slot
        move    6,-2(17)
        movem   5,(6)
        jumpn   1,kret_zero
        movem   5,vfs_namespace_root
        jrst    kret_zero

; Publish one validated slot and its policy without touching provider state.
; AC1 = target, AC5 = mounted root, AC7 = slot, AC0 = packed flags.
; The caller holds the same serialization as the former inline publication.
vfs_mount_publish_slot:
        aosn    fs_namespace_epoch_v1936
        setom   fs_namespace_epoch_v1936
        move    6,vfs_mount_target_base
        add     6,7
        movem   1,(6)
        move    6,vfs_mount_root_base
        add     6,7
        movem   5,(6)
        move    6,0
        andi    6,1                     ; only RDONLY uses a slot bitmap
        lsh     6,0(7)
        iorm    6,vfs_mount_policy
        movei   6,1(7)                  ; public mount ID is owner token
        trne    0,020
        dpb     6,[POINT 5,vfs_mount_policy,9]
        trne    0,0400
        dpb     6,[POINT 5,vfs_mount_policy,4]
        popj    17,

; int vfs_remount(node)
; Kernel/storage-internal D6FS remount.  Callers supply a D6FS vnode; the
; provider selects the mount context and changes VFS policy only after media
; publication succeeds.
        .globl  vfs_remount
vfs_remount:
        movei   6,024                   ; FS_MRES_OP_D6FS_REMOUNT
        movei   7,6                      ; D6FS_PROVIDER
        jrst    fs_provider_reg_call

; int vfs_remount_to(node, flags)
; Internal explicit-target wrapper around the historical state toggle.
; Accept only RDONLY (1) or RW (0).  Repeating an already satisfied request
; does not publish another superblock.  This is not a public recovery bypass:
; userspace permission, exclusive fsck and media revalidation still belong
; at the future syscall boundary.
        .globl  vfs_remount_to
vfs_remount_to:
        caile   2,1
        jrst    kret_neg1
        ldb     3,[POINT 6,1,5]
        caie    3,6                     ; D6FS provider only
        jrst    kret_neg1
        push    17,1                     ; preserve node across readonly query
        push    17,2                     ; requested RO bit
        pushj   17,vfs_readonly
        camn    1,(17)                  ; already in requested state
        jrst    vfs_remount_to_done
        move    1,-1(17)
        pushj   17,vfs_remount
vfs_remount_to_done:
        sub     17,kconst_2_2
        popj    17,

; Publish CLEAN for a writable D6FS namespace root during orderly HALT.
; Never toggle an already read-only root: REMOUNT would mark it DIRTY.
; Any publication failure must abort HALT so the disk is not misreported.
        .globl  vfs_shutdown_root
vfs_shutdown_root:
        move    1,vfs_namespace_root
        jumpe   1,kret_zero
        ldb     7,[POINT 6,1,5]         ; provider number
        caie    7,6                     ; only D6FS has dirty media state
        jrst    kret_zero
        ldb     2,[POINT 6,1,11]        ; mount id
        sojl    2,kret_neg1
        caml    2,vfs_mount_limit
        jrst    kret_neg1
        movei   4,1
        lsh     4,0(2)
        tdne    4,vfs_mount_policy      ; already read-only/CLEAN
        jrst    kret_zero
        pushj   17,vfs_sync             ; synchronous write barrier
        jumpn   1,kret_neg1
        move    1,vfs_namespace_root
        jrst    vfs_remount             ; flip DIRTY -> CLEAN atomically

; int vfs_unmount(root)
        .globl  vfs_unmount
vfs_unmount:
        ; Non-root media can disappear temporarily.  A failed transfer or
        ; sync must not silently clear the mount, provider ownership, or
        ; cached namespace state; explicit recovery/revalidation precedes
        ; reuse after media replacement (v1513 policy).
        ldb     2,[POINT 6,1,11]
        sojl    2,kret_neg1
        caml    2,vfs_mount_limit
        jrst    kret_neg1
vfs_unmount_slot:
        move    3,vfs_mount_root_base
        add     3,2
        move    3,(3)
        came    3,1
        jrst    kret_neg1
        movei   4,1(2)                 ; public mount owner token
        ldb     5,[POINT 5,vfs_mount_policy,9]
        camn    5,4
        jrst    kret_neg1
        ldb     5,[POINT 5,vfs_mount_policy,4]
        camn    5,4
        jrst    kret_neg1
        push    17,[0]                  ; v1562 quiescence acquired (0/1)
        push    17,1                    ; root
        push    17,2                    ; slot
        movei   1,1(2)                  ; public mount id is slot + 1
        pushj   17,vfs_unmount_owner_check_v1523
        jumpn   1,vfs_unmount_fail
        ; After this owner scan there is no scheduler yield before the
        ; admission bit is published. Subsequent provider I/O may sleep;
        ; the v1562 barrier forbids new DTFS FILE/cwd and provider users.
        move    1,(17)                  ; zero-based mount slot
        pushj   17,vfs_dtfs_quiesce_begin_v1562
        jumpl   1,vfs_unmount_fail
        movem   1,-2(17)               ; 1 DTFS V2, 2 D6FS
        caie    1,2
        jrst    vfs_unmount_sync_v1931
        ; D6FS has synchronous writes. PREPARE drains the provider lease,
        ; proves media and performs the final owner check before free.
        move    1,-1(17)
        movei   3,6
        jrst    vfs_unmount_prepare
vfs_unmount_sync_v1931:
        move    1,-1(17)
        pushj   17,vfs_sync
        jumpn   1,vfs_unmount_fail
        move    2,(17)
        move    1,-1(17)
        ldb     3,[POINT 6,1,5]        ; vnode provider number
        cain    3,4                     ; MEMFS_PROVIDER
        jrst    vfs_unmount_prepare
        caie    3,6                     ; D6FS_PROVIDER
        jrst    vfs_unmount_after_prepare
vfs_unmount_prepare:
        movei   6,020                   ; FS_MRES_OP_PREPARE_UNMOUNT
        move    7,3
        pushj   17,fs_provider_reg_call
        jumpn   1,vfs_unmount_fail
        move    2,-2(17)
        caie    2,2
        jrst    vfs_unmount_other_v1931
        ; D6FS has already checked owners and released its reader
        ; while admission is closed. No further fallible step.
        jrst    vfs_unmount_quiesce_done_v1562
vfs_unmount_other_v1931:
        move    2,(17)
        move    1,-1(17)
vfs_unmount_after_prepare:
        ; SYNC and D6FS/MEMFS PREPARE may sleep. An independent process
        ; could open a FILE or chdir while the first check was suspended.
        ; Recheck all ownership immediately before retirement, after the
        ; last possibly sleeping provider call; no new allocation or I/O
        ; occurs between this check and the slot's final retirement.
        move    2,(17)
        movei   1,1(2)
        pushj   17,vfs_unmount_owner_check_v1523
        jumpn   1,vfs_unmount_fail
        ; No sleeping provider step follows the final owner check. DTFS
        ; cannot retire while an exact MM scratch extent remains pinned or
        ; owned following a refused physical intent transaction. D6FS uses
        ; this same provider-private slot for its reader and is unaffected.
        move    3,-1(17)               ; saved mounted root
        ldb     3,[POINT 6,3,5]
        caie    3,5                     ; DTFS only
        jrst    vfs_unmount_aux_done_v1560
        move    1,(17)                  ; saved zero-based slot
        pushj   17,vfs_dtfs_aux_empty_v1560
        jumpn   1,vfs_unmount_fail
vfs_unmount_aux_done_v1560:
        ; v1566: only an already-armed writable DTVOL2 needs the final
        ; physical CLEAN. v1572 admits OPERATOR-TRUST V2 RW, so
        ; today's admitted RO/CLEAN volumes skip this path entirely.
        ; The V2 owner bit MUST remain held across the provider call,
        ; which can sleep during MM and raw Type-551 read/write/readback.
        ; Exact root, 72-bit ID, RW policy and pinned MM owner are checked
        ; by the private DTFS MRES leaf before/after physical I/O.
        skipn   -2(17)
        jrst    vfs_unmount_quiesce_done_v1562
        move    1,dtfs_media_base
        add     1,(17)                  ; zero-based original mount slot
        move    3,(1)
        trnn    3,0040000              ; only prior physical INTENT_ARMED
        jrst    vfs_unmount_seal_done_v1566
        move    1,(17)                  ; original exact slot
        move    2,-1(17)               ; original published root
        movei   6,027                   ; private DTFS SEAL_CLEAN_V1566
        movei   7,5                     ; DTFS_PROVIDER
        pushj   17,fs_provider_reg_call
        jumpn   1,vfs_unmount_fail
        ; A successful return must have consumed ARMED and cleared only
        ; its own temporary WRITE_UNCERTAIN marker. Never trust a false
        ; provider success with either bit still set: keep the mount
        ; published and, on WR_UNCERTAIN, retain the exclusive barrier.
        move    1,dtfs_media_base
        add     1,(17)
        move    3,(1)
        trne    3,0640000              ; RD_SUSPECT | WR_UNCERT | ARMED
        jrst    vfs_unmount_fail
        ; Seal I/O slept while the barrier was held. Never retire from
        ; the PRE-seal owner/MM result. Recheck the complete owner set
        ; and exact retained MM handle AFTER the physical readback.
        move    1,(17)
        pushj   17,vfs_dtfs_owner_aux_v20261210_15
        jumpn   1,vfs_unmount_fail
vfs_unmount_seal_done_v1566:
        move    1,(17)
        move    2,-1(17)
        pushj   17,vfs_dtfs_quiesce_end_v1562
        jumpn   1,vfs_unmount_fail
vfs_unmount_quiesce_done_v1562:
        move    2,(17)
        move    1,-1(17)
        came    1,vfs_namespace_root
        jrst    vfs_unmount_unlock
        move    3,vfs_mount_target_base
        add     3,2
        move    3,(3)
        movem   3,vfs_namespace_root
vfs_unmount_unlock:
        movei   1,1(2)
        pushj   17,file_unlock_mount
        move    2,(17)
        pushj   17,vfs_mount_retire_slot
        move    3,-2(17)
        caie    3,2
        jrst    vfs_unmount_return_v1931
        ; The D6FS barrier outlives reader deletion and root publication.
        move    3,dtfs_media_base
        add     3,(17)
        setzm   (3)
vfs_unmount_return_v1931:
        sub     17,kconst_3_3
        jrst    kret_zero

; Retire exactly one unmounted slot. The caller has completed all unmount
; preparation, sync, busy checks, and open-file unlocks before entering here.
; AC2 = zero-based slot, AC3 scratch. Keep all cleanup in one place so the
; dynamic tables can be cleared together in the eventual cutover.
vfs_mount_retire_slot:
        aosn    fs_namespace_epoch_v1936
        setom   fs_namespace_epoch_v1936
        move    3,vfs_mount_target_base
        add     3,2
        setzm   (3)
        move    3,vfs_mount_root_base
        add     3,2
        setzm   (3)
        movei   3,1
        lsh     3,0(2)
        andcam  3,vfs_mount_policy     ; other owners cannot be retired here
        popj    17,
vfs_unmount_fail:
        ; A failed CLEAN operation may have physically written ANY prefix
        ; of RBN0. The v1566 owned clean wrapper publishes WRITE_UNCERTAIN
        ; BEFORE attempting physical I/O. Never clear our barrier or
        ; retire/unlock that still-published mount when the sticky bit is
        ; set; the explicit poisoned-volume path must decide its fate.
        ; If the MM lease failed before I/O (no poison), restore only our
        ; own temporary barrier so an ordinary later retry is possible.
        skipn   -2(17)
        jrst    vfs_unmount_fail_done_v1562
        move    1,dtfs_media_base
        add     1,(17)
        move    3,(1)
        move    4,-2(17)
        cain    4,2
        jrst    vfs_unmount_abort_v1931
        trne    3,0400000              ; DTFS partial/ambiguous CLEAN
        jrst    vfs_unmount_fail_done_v1562
vfs_unmount_abort_v1931:
        move    1,(17)
        move    2,-1(17)
        pushj   17,vfs_dtfs_quiesce_end_v1562
vfs_unmount_fail_done_v1562:
        sub     17,kconst_3_3
        jrst    kret_neg1

; AC1=public mount ID. The underlying PIPE and process-swap checkers may
; clobber AC2 (the old code accidentally derived slot+2 after PIPE).
; Preserve the actual public ID once, use it for all three owner classes,
; and return nonzero without disturbing their resources on refusal.
        .globl  vfs_unmount_owner_check_v1523
vfs_unmount_owner_check_v1523:
        push    17,010
        move    010,1
        pushj   17,pipe_fifo_mount_busy
        jumpn   1,vfs_unmount_owner_return_v1523
        move    1,010
        pushj   17,proc_swap_mount_busy
        jumpn   1,vfs_unmount_owner_return_v1523
        move    1,010
        pushj   17,file_mount_busy_v1523
vfs_unmount_owner_return_v1523:
        pop     17,010
        popj    17,

; Exact DTFS owner and scratch check. AC1=zero-based slot. Neither
; check sleeps; retain the slot across the shared owner scan.
vfs_dtfs_owner_aux_v20261210_15:
        push    17,1
        addi    1,1
        pushj   17,vfs_unmount_owner_check_v1523
        jumpn   1,vfs_dtfs_owner_aux_fail_v20261210_15
        pop     17,1
        jrst    vfs_dtfs_aux_empty_v1560
vfs_dtfs_owner_aux_fail_v20261210_15:
        sub     17,kconst_1_1
        popj    17,

; v1560: exact provider-private MM ownership barrier for DTFS. D6FS
; shares the physically same one-word-per-slot slab for reader extents,
; but calls this helper ONLY for DTFS mounts. AC1 is zero-based mount
; slot. Return 0 if its retained intent MM base is zero; -1 otherwise,
; including missing slab or invalid slot. AC2..AC5 and AC7 preserved;
; AC6 scratch. Never free, clear, transfer, or guess an MM owner here.
        .globl  vfs_mount_aux_base_v1560
        .globl  vfs_dtfs_aux_empty_v1560
vfs_dtfs_aux_empty_v1560:
        jumpl   1,kret_neg1
        caml    1,vfs_mount_limit
        jrst    kret_neg1
        skipn   6,vfs_mount_aux_base_v1560
        jrst    kret_neg1
        add     6,1
        skipn   (6)
        jrst    kret_zero
        jrst    kret_neg1

; v1562: mount-owner publication guard for a DTFS vnode or packed FILE
; descriptor. FILE metadata bits overlap its provider field, so strip the
; same bits as file_node_from_fd before examining provider and mount ID.
; No sleep between checking the barrier and storing a new FILE/cwd owner.
; Even with no active barrier, reject retired/recycled DTFS mount IDs: a
; provider operation suspended before unmount must not publish a stale FD.
; AC1=vnode or packed descriptor, returns 0 or -1; AC2..AC5 preserved.
        .globl  vfs_dtfs_owner_admit_v1562
vfs_dtfs_owner_admit_v1562:
        push    17,2
        push    17,3
        push    17,4
        push    17,5
        move    2,1
        tlz     2,700070
        ldb     1,[POINT 6,2,5]
        caie    1,5
        cain    1,6
        jrst    vfs_owner_disk_tape_v1931
        jrst    vfs_dtfs_owner_allow_v1562
vfs_owner_disk_tape_v1931:
        push    17,1                    ; requested provider
        ldb     1,[POINT 6,2,11]
        subi    1,1
        pushj   17,vfs_slot_media_v20261210_15
        pop     17,2
        jumple  1,vfs_dtfs_owner_refuse_v1562
        came    5,2
        jrst    vfs_dtfs_owner_refuse_v1562
        trne    3,0020000               ; exclusive admission barrier
        jrst    vfs_dtfs_owner_refuse_v1562
vfs_dtfs_owner_allow_v1562:
        setz    1,
        jrst    vfs_dtfs_owner_done_v1562
vfs_dtfs_owner_refuse_v1562:
        seto    1,
vfs_dtfs_owner_done_v1562:
        pop     17,5
        pop     17,4
        pop     17,3
        pop     17,2
        popj    17,

; Shared checked media-slot lookup. AC1=zero-based slot. Return -1 for
; malformed or unpublished media, 0 for other mounted providers,
; 1 for DTFS, 2 for D6FS. AC4=exact published root, AC5=provider;
; for DTFS/D6FS AC2=media word address and AC3=its current value.
; AC6/7 and preserved registers are untouched. No allocation or yield.
vfs_slot_media_v20261210_15:
        jumpl   1,kret_neg1
        caml    1,vfs_mount_limit
        jrst    kret_neg1
        skipn   2,vfs_mount_root_base
        jrst    kret_neg1
        add     2,1
        skipn   4,(2)
        jrst    kret_neg1
        ldb     5,[POINT 6,4,5]
        caie    5,5
        cain    5,6
        jrst    vfs_slot_disk_tape_v20261210_15
        jrst    kret_zero
vfs_slot_disk_tape_v20261210_15:
        ldb     3,[POINT 6,4,11]
        subi    3,1
        came    3,1
        jrst    kret_neg1
        skipn   2,dtfs_media_base
        jrst    kret_neg1
        add     2,1
        move    3,(2)
        movei   1,-4(5)
        popj    17,

; v1562: acquire a temporary per-mount V2 owner-admission barrier before
; VFS SYNC can sleep. AC1=zero-based slot; returns 1 if acquired, 0 if
; non-DTFS/legacy, -1 if refused. The caller already checked all owners
; without yielding. Neither this helper nor its MM-owner check sleeps.
; Preserve AC2..AC6 and all callee-saved registers.
        .globl  vfs_dtfs_quiesce_begin_v1562
vfs_dtfs_quiesce_begin_v1562:
        push    17,2
        push    17,3
        push    17,4
        push    17,5
        push    17,6
        push    17,1                    ; exact slot for MM check
        pushj   17,vfs_slot_media_v20261210_15
        jumpl   1,vfs_dtfs_quiesce_bad_v1562
        jumpe   1,vfs_dtfs_quiesce_legacy_v1562
        caie    1,2
        jrst    vfs_quiesce_dtfs_v1931
        ; Only healthy or read-suspect D6FS can attempt ordinary
        ; retirement. Poisoned media needs administrative recovery.
        caile   3,1
        jrst    vfs_dtfs_quiesce_bad_v1562
        jumpl   3,vfs_dtfs_quiesce_bad_v1562
        tro     3,0020000
        movem   3,(2)
        movei   1,2
        jrst    vfs_dtfs_quiesce_done_v1562
vfs_quiesce_dtfs_v1931:
        trnn    3,0100000              ; DTVOL1/legacy need no seal
        jrst    vfs_dtfs_quiesce_legacy_v1562
        trne    3,0620000              ; suspect, uncertain or sealing
        jrst    vfs_dtfs_quiesce_bad_v1562
        move    1,(17)
        pushj   17,vfs_dtfs_aux_empty_v1560
        jumpn   1,vfs_dtfs_quiesce_bad_v1562
        ; AUX_EMPTY preserves AC2; reload the exact media word.
        move    3,(2)
        ; The serialized no-yield segment guarantees no owner was added
        ; since the last checked VFS owner scan. Recheck media anyway.
        trnn    3,0100000
        jrst    vfs_dtfs_quiesce_bad_v1562
        trne    3,0620000
        jrst    vfs_dtfs_quiesce_bad_v1562
        tro     3,0020000
        movem   3,(2)
        movei   1,1
        jrst    vfs_dtfs_quiesce_done_v1562
vfs_dtfs_quiesce_legacy_v1562:
        setz    1,
        jrst    vfs_dtfs_quiesce_done_v1562
vfs_dtfs_quiesce_bad_v1562:
        seto    1,
vfs_dtfs_quiesce_done_v1562:
        sub     17,kconst_1_1
        pop     17,6
        pop     17,5
        pop     17,4
        pop     17,3
        pop     17,2
        popj    17,

; Release only the barrier on the same original published mount. This
; stage has no physical CLEAN operation: abort after a failed SYNC is safe.
; Future CLEAN/uncertain-write handling must not blindly call this abort.
; AC1=zero-based slot, AC2=original root vnode. Return 0/-1.
        .globl  vfs_dtfs_quiesce_end_v1562
vfs_dtfs_quiesce_end_v1562:
        push    17,2
        push    17,3
        push    17,4
        push    17,5
        pushj   17,vfs_slot_media_v20261210_15
        jumple  1,vfs_dtfs_quiesce_end_bad_v1562
        came    4,-3(17)               ; exact original root
        jrst    vfs_dtfs_quiesce_end_bad_v1562
        cain    1,2
        jrst    vfs_quiesce_end_barrier_v1931
        trnn    3,0100000
        jrst    vfs_dtfs_quiesce_end_bad_v1562
vfs_quiesce_end_barrier_v1931:
        trnn    3,0020000
        jrst    vfs_dtfs_quiesce_end_bad_v1562
        trz     3,0020000
        movem   3,(2)
        setz    1,
        jrst    vfs_dtfs_quiesce_end_done_v1562
vfs_dtfs_quiesce_end_bad_v1562:
        seto    1,
vfs_dtfs_quiesce_end_done_v1562:
        pop     17,5
        pop     17,4
        pop     17,3
        pop     17,2
        popj    17,

; Validate a zero-based, currently published non-root DTFS/D6FS mount slot
; that has definitively entered sticky WRITE_UNCERTAIN. Never use this
; for READ_SUSPECT or clean volumes; matching a 72-bit volume ID is not
; proof of repaired data after an interrupted physical block write.
; Return 0 only for the still-mounted, explicitly discardable slot.
; AC1=slot; success returns AC2=media address, AC3=state,
; AC6=published root, AC7=provider. AC10..AC13 preserved.
        .globl  dtfs_media_base
        .globl  tsfs_file_shape_base
        .globl  tsfs_extent_media_base
        .globl  vfs_dtfs_poisoned_slot_v1531
vfs_dtfs_poisoned_slot_v1531:
        push    17,1                    ; preserve slot for critical owner
        pushj   17,vfs_slot_media_v20261210_15
        pop     17,6
        jumple  1,kret_neg1
        camn    4,vfs_namespace_root
        jrst    kret_neg1              ; never discard selected root
vfs_poison_provider_v1939:
        move    7,5                    ; provider
        movei   6,1(6)                 ; public owner token
        ldb     5,[POINT 5,vfs_mount_policy,9]
        camn    5,6
        jrst    kret_neg1
        ldb     5,[POINT 5,vfs_mount_policy,4]
        camn    5,6
        jrst    kret_neg1
        move    6,4                    ; exact root for caller
        cain    7,6
        jrst    vfs_d6fs_poison_v1939
        trnn    3,0400000              ; sticky WRITE_UNCERTAIN, not read
        jrst    kret_neg1
        trne    3,030                   ; native DTFS only, no foreign mode
        jrst    kret_neg1
        jrst    vfs_poison_slabs_v1939
vfs_d6fs_poison_v1939:
        move    4,3
        trz     4,0020000               ; temporary barrier is independent
        caie    4,2
        cain    4,3
        jrst    vfs_poison_slabs_v1939
        jrst    kret_neg1
vfs_poison_slabs_v1939:
        skipn   tsfs_file_shape_base
        jrst    kret_neg1
        skipn   tsfs_extent_media_base
        jrst    kret_neg1
        jrst    kret_zero

; v1575 operator-trust discard, NOT media replacement or repair:
; root deliberately abandons a poisoned noncritical DTFS mount only
; when every FILE, cwd, PIPE, swap and MM owner has been released.
; An exclusive provider call waits for existing DTFS operations and
; invalidates clean cached directory/data, without accessing the reel.
; Recheck poison, root and all owners AFTER the possible lease wait.
; The operator quarantines the damaged reel; a subsequent MOUNT must
; independently authenticate physical media. DTVOL2/DIRTY is refused.
; No automatic repair or resurrection of an abandoned physical reel.
; From the last owner check through retirement no code may sleep/I/O.
; AC1=zero-based MM slot; 0 on retired, -1 on any denial.
        .globl  vfs_dtfs_discard_slot_v1531
vfs_dtfs_discard_slot_v1531:
        push    17,010
        move    010,1
        pushj   17,vfs_dtfs_poisoned_slot_v1531
        jumpn   1,vfs_dtfs_discard_bad_v1531
        cain    7,6
        jrst    vfs_d6fs_discard_v1939
        move    1,010
        pushj   17,vfs_dtfs_owner_aux_v20261210_15
        jumpn   1,vfs_dtfs_discard_bad_v1531
        move    1,010                   ; zero-based poisoned slot
        movei   6,026                   ; private DTFS DISCARD_DRAIN
        movei   7,5
        pushj   17,fs_provider_reg_call
        jumpn   1,vfs_dtfs_discard_bad_v1531
        move    1,010
        pushj   17,vfs_dtfs_poisoned_slot_v1531
        jumpn   1,vfs_dtfs_discard_bad_v1531
        caie    7,5                     ; DTFS drain cannot retire D6FS
        jrst    vfs_dtfs_discard_bad_v1531
        move    1,010
        pushj   17,vfs_dtfs_owner_aux_v20261210_15
        jumpn   1,vfs_dtfs_discard_bad_v1531
vfs_poison_retire_v1939:
        movei   1,1(010)
        pushj   17,file_unlock_mount
        move    2,010
        pushj   17,vfs_mount_retire_slot
        move    3,dtfs_media_base
        add     3,010
        setzm   (3)
        move    3,tsfs_file_shape_base
        add     3,010
        setzm   (3)
        move    3,tsfs_extent_media_base
        add     3,010
        setzm   (3)
        pop     17,010
        jrst    kret_zero
vfs_dtfs_discard_bad_v1531:
        pop     17,010
        jrst    kret_neg1

; D6FS administrative retirement: own the existing admission barrier
; before the potentially sleeping lease wait. Provider validates exact
; root and poison again, checks owners and frees the reader under lease.
; On success there is no further fallible or sleeping operation.
vfs_d6fs_discard_v1939:
        trne    3,0020000               ; do not borrow another barrier
        jrst    vfs_dtfs_discard_bad_v1531
        push    17,6                    ; exact original root
        movei   1,1(010)
        pushj   17,vfs_unmount_owner_check_v1523
        jumpn   1,vfs_d6fs_discard_refuse_v1939
        move    2,dtfs_media_base
        add     2,010
        movei   3,0020000
        iorm    3,(2)
        move    1,(17)
        movei   6,033                   ; private D6FS discard, no media I/O
        movei   7,6
        pushj   17,fs_provider_reg_call
        jumpn   1,vfs_d6fs_discard_abort_v1939
        pop     17,6
        jrst    vfs_poison_retire_v1939
vfs_d6fs_discard_abort_v1939:
        move    1,010
        move    2,(17)
        pushj   17,vfs_dtfs_quiesce_end_v1562
vfs_d6fs_discard_refuse_v1939:
        pop     17,6
        jrst    vfs_dtfs_discard_bad_v1531

        .data
; KINIT publishes both bases after MRES installation and before the first
; root mount. No mount table exists before that point: permanent fallback
; arrays previously reserved eight words but are not used in this phase.
vfs_mount_target_base:
        .word   0
vfs_mount_root_base:
        .word   0
; Remains four until KINIT computes a validated unit inventory and publishes
; the resulting 1..26 capacity with all six MM-backed arrays.
vfs_mount_limit:
        .word   4
        .bss
        .text
