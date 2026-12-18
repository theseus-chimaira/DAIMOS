; memfs_runtime.s -- compact resident MEMFS primitives for PDP-6/PDP-10.
        .text
        .globl  vfs_name_valid
        .globl  fs_copy_words
        .globl  memfs_data_ensure
        .globl  memfs_data_dirty
        .globl  memfs_xip_is_pinned
        .globl  memfs_xip_any_pinned
        .globl  kret_zero
        .globl  kret_neg1
        .globl  kret_neg2
        .globl  proc_swap_backing_busy
        .globl  proc_swap_mount_busy
        .globl  vfs_mount_root_base
        .globl  vfs_mount_limit

; The runtime MEMFS is a singleton. Provider-local vnodes may omit
; the public mount field, so obtain the canonical mounted root before
; comparing backing owners. Zero means no published MEMFS mount.
; AC1..3 scratch; no I/O or scheduling.
memfs_owner_root:
        skipn   2,vfs_mount_root_base
        jrst    kret_zero
        move    3,vfs_mount_limit
        jumpe   3,kret_zero
memfs_owner_root_scan:
        move    1,(2)
        ldb     0,[POINT 6,1,5]
        caie    0,4
        jrst    memfs_owner_root_next
        popj    17,
memfs_owner_root_next:
        aoj     2,
        sojg    3,memfs_owner_root_scan
        jrst    kret_zero

; AC2 is the exact candidate vnode. Preserve the C request registers
; and return busy in AC0. Only the singleton can have VFS PURE owners.
memfs_owner_guard:
        push    17,1
        push    17,2
        push    17,3
        pushj   17,memfs_owner_root
        jumpe   1,memfs_owner_guard_done
        hrr     1,-1(17)
        pushj   17,proc_swap_backing_busy
memfs_owner_guard_done:
        move    0,1
        pop     17,3
        pop     17,2
        pop     17,1
        popj    17,


; int memfs_read_words(const struct memfs *fs, vnode_t node,
;     unsigned int off, kword_t *buf, unsigned int nwords)
        .globl  memfs_read_words
memfs_read_words:
        add     17,[5,,5]
        movei   0,-4(17)
        hrli    0,010
        blt     0,(17)
        jumpe   4,memfs_read_fail
        move    010,1           ; fs
        move    012,3           ; offset
        move    013,4           ; destination
        move    014,-6(17)      ; fifth C argument: requested words
        pushj   17,memfs_slot   ; AC5=np, AC6=meta
        jumpl   1,memfs_read_fail
        move    011,1           ; slot for possible fault-in
        ldb     1,[POINT 3,5(5),20]
        caie    1,2             ; regular file
        jrst    memfs_read_fail
        hrrz    6,6(5)          ; stored words
        jumpl   012,memfs_read_zero ; unsigned offset exceeds RH18 length
        caml    012,6           ; offset < stored words
        jrst    memfs_read_zero
        sub     6,012           ; available words
        jumpl   014,memfs_read_count
        camle   6,014
        move    6,014
memfs_read_count:
        move    014,6           ; final count survives fault-in
        move    1,010
        move    2,011
        pushj   17,memfs_data_ensure
        jumpn   1,memfs_read_fail
        move    5,011
        imuli   5,7
        add     5,(010)
        hlrz    2,6(5)
        ; File data is always demand-backed mutable storage.  The historical
        ; IMAGE source mode had no producer in the runtime namespace and kept
        ; one dead MEMFS state word plus branches in every read.
        add     2,012
        move    1,2             ; source
        move    2,013           ; destination
        move    3,014           ; count
        pushj   17,fs_copy_words
        move    1,014
        jrst    memfs_read_return
memfs_read_zero:
        setz    1,
        jrst    memfs_read_return
memfs_read_fail:
        seto    1,
memfs_read_return:
        movei   0,010
        hrli    0,-4(17)
        blt     0,014
        sub     17,[5,,5]
        popj    17,

; int memfs_write_words(struct memfs *fs, vnode_t node,
;     unsigned int off, const kword_t *buf, unsigned int nwords)
        .globl  memfs_write_words
        .globl  memfs_xip_admit
        .globl  memfs_xip_safe_admit
        .globl  memfs_xip_owns_base
        .globl  memfs_xip_unpin_base
memfs_write_words:
        pushj   17,memfs_owner_guard
        jumpn   0,kret_neg1
        add     17,[6,,6]
        movei   0,-5(17)
        hrli    0,010
        blt     0,(17)
        jumpe   4,memfs_write_fail
        move    010,1           ; fs
        move    012,3           ; offset
        move    013,4           ; source
        move    014,-7(17)      ; fifth C argument: requested words
        pushj   17,memfs_slot   ; AC5=np, AC6=meta
        jumpl   1,memfs_write_fail
        move    011,1           ; slot
        move    1,011
        pushj   17,memfs_xip_is_pinned
        jumpn   1,memfs_write_fail  ; bypassing resize must not alter XIP
        ldb     4,[POINT 3,5(5),20]
        caie    4,2             ; regular file
        jrst    memfs_write_fail
        trnn    6,4             ; writable
        jrst    memfs_write_fail

        ; O_APPEND sentinel is resolved from the current MEMFS file size
        ; after slot validation, never from an OPEN-time snapshot.  MEMFS
        ; operations execute in the non-preemptible resident provider path.
        camn    012,[-1]
        jrst    memfs_write_at_eof
        jrst    memfs_write_offset_ready
memfs_write_at_eof:
        hrrz    012,6(5)
memfs_write_offset_ready:

; Compute need = off+nwords and reject 36-bit unsigned wrap.
        move    015,014
        add     015,012         ; need
        move    1,015
        tlc     1,0400000
        move    4,012
        tlc     4,0400000
        camge   1,4             ; need >= off (unsigned) => no overflow
        jrst    memfs_write_fail
memfs_write_need_ok:
        hrrz    4,6(5)          ; current word count
        jumpl   015,memfs_write_grow
        camg    015,4
        jrst    memfs_write_ready
memfs_write_grow:
        move    1,010
        move    2,011
        move    3,015           ; new word count
        pushj   17,memfs_resize
        jumpn   1,memfs_write_fail

memfs_write_ready:
        move    1,010
        move    2,011
        pushj   17,memfs_data_ensure
        jumpn   1,memfs_write_fail
        move    1,011
        pushj   17,memfs_data_dirty
        jumpn   1,memfs_write_fail     ; backing record still owned on error
        move    5,011
        imuli   5,7
        add     5,(010)         ; np
        hlrz    6,6(5)
        ; Mutable data words are direct physical addresses.
        add     6,012           ; + off
        move    1,013           ; source
        move    2,6             ; destination
        move    3,014           ; count
        pushj   17,fs_copy_words
        move    1,010
        move    2,011
        pushj   17,memfs_touch_slot
        move    1,014
        jrst    memfs_write_return
memfs_write_fail:
        seto    1,
memfs_write_return:
        movei   0,010
        hrli    0,-5(17)
        blt     0,015
        sub     17,[6,,6]
        popj    17,

; int memfs_slot(const struct memfs *fs, vnode_t node)
; Return the validated slot directly, or -1.  On success AC5=np, AC6=meta.
        .globl  memfs_slot
memfs_slot:
        jumpe   1,kret_neg1
        hlrz    4,2
        andi    4,0770077
        caie    4,040001               ; provider 4, node kind 1
        jrst    kret_neg1
        hrrz    4,2
        caile   4,077
        jrst    kret_neg1
        move    5,4
        imuli   5,7
        add     5,(1)
        move    6,5(5)
        trnn    6,1
        jrst    kret_neg1
        move    1,4
        popj    17,

; int memfs_find_child(const struct memfs *fs, unsigned int parent,
;     const struct vfs_name *name)
; Return the child slot directly, or -1.
        .globl  memfs_find_child
memfs_find_child:
        push    17,010                  ; name survives name comparison
        move    010,3
        move    7,1                     ; fs; helper leaves AC7 alone
        move    0,2                     ; parent
        move    5,(7)
        addi    5,7                     ; slot 1
        movei   6,1
memfs_find_child_loop:
        caile   6,077
        jrst    memfs_find_child_fail
        move    4,5(5)
        trnn    4,1
        jrst    memfs_find_child_next
        hlrz    4,4
        came    4,0
        jrst    memfs_find_child_next
        move    1,5
        move    2,010
        movei   3,5                    ; chars + four packed SIXBIT words
        pushj   17,vfs_name_words_equal
        jumpn   1,memfs_find_child_found
memfs_find_child_next:
        addi    5,7
        aoja    6,memfs_find_child_loop
memfs_find_child_found:
        move    1,6
        jrst    memfs_find_child_done
memfs_find_child_fail:
        seto    1,
memfs_find_child_done:
        jrst    memfs_restore1

; Validate one writable parent directory and look up NAME beneath it.
; AC1=fs, AC2=directory vnode, AC3=name.  Return AC1=child slot or -1 when
; absent, AC2=validated parent slot.  Invalid names/parents return -2 so CREATE
; can distinguish a valid absent child from an invalid mutation context.
memfs_mutation_child:
        move    7,1
        move    0,2
        move    1,3
        pushj   17,vfs_name_valid
        jumpe   1,kret_neg2
        move    1,7
        move    2,0
        pushj   17,memfs_slot
        jumpl   1,kret_neg2
        move    2,1
        ldb     4,[POINT 3,5(5),20]
        caie    4,1
        jrst    kret_neg2
        trnn    6,4
        jrst    kret_neg2
        move    1,7
        pushj   17,memfs_find_child
        move    2,0                    ; find_child preserves parent slot in AC0
        popj    17,

; void memfs_clear_node(struct memfs_node *np)
        .globl  memfs_clear_node
memfs_clear_node:
        movei   2,7
        jrst    fs_zero_words

; Compact namespace/mutation operations.  The slot helpers above return
; their result directly, avoiding the stack temporaries emitted by C.
        .globl  memfs_lookup
memfs_lookup:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        move    010,1                   ; fs
        move    011,2                   ; dir
        move    012,3                   ; name
        move    013,4                   ; nodep
        jumpe   013,memfs_restore4_fail
        move    1,012
        pushj   17,vfs_name_valid
        jumpe   1,memfs_restore4_fail
        move    1,010
        move    2,011
        pushj   17,memfs_slot
        jumpl   1,memfs_restore4_fail
        move    2,1                     ; parent slot
        ldb     4,[POINT 3,5(5),20]
        caie    4,1
        jrst    memfs_restore4_fail
        move    1,010
        move    3,012
        pushj   17,memfs_find_child
        jumpl   1,memfs_restore4_fail
        hrrz    1,1
        tlo     1,040001
        movem   1,(013)
memfs_restore4_zero:
        setz    1,
        jrst    memfs_restore4
memfs_restore4_fail:
        seto    1,
        jrst    memfs_restore4

; Dynamic metadata follows nodes/backing descriptors.  OWNER uses one direct
; word per node at nodes+01000 (low 18 bits are UID9,,GID9); MTIME uses one
; TIME36 word per node at nodes+01100.  The whole area remains 01200 words.
; memfs_touch_slot(fs, slot) updates one node/directory mtime.
memfs_touch_slot:
        move    5,(1)
        addi    5,01100
        add     5,2
        push    17,5                     ; AC5 is caller-scratch for C fallback
        .globl  clkbind_mfr0
; Clock binding for updating the modification time of the selected node.
clkbind_mfr0:
        pushj   17,wall_time36
        pop     17,5                     ; restore destination across gateway
        movem   1,(5)
        popj    17,

        .globl  memfs_create
; Create a regular MEMFS node through the common validated new-node path.
memfs_create:
        movei   5,2                     ; VFS_TYPE_REG
        jrst    memfs_new_node
        .globl  memfs_mkfifo
; Create a FIFO node through the common validated new-node path.
memfs_mkfifo:
        movei   5,7                     ; VFS_TYPE_FIFO
        jrst    memfs_new_node
        .globl  memfs_mkdir
; Create a directory through the common validated new-node path.
memfs_mkdir:
        movei   5,1                     ; VFS_TYPE_DIR
memfs_new_node:
        move    7,-1(17)                ; C arg 5: nodep
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        push    17,014
        push    17,015
        move    010,1                   ; fs
        move    011,2                   ; dir, then parent slot
        move    012,3                   ; name
        move    013,4                   ; mode
        move    014,7                   ; nodep
        move    015,5                   ; type
        jumpe   010,memfs_new_fail
        jumpe   014,memfs_new_fail
        move    1,010
        move    2,011
        move    3,012
        pushj   17,memfs_mutation_child
        camn    1,[-1]
        jrst    memfs_new_parent_ok     ; valid parent, no duplicate child
        jrst    memfs_new_fail
memfs_new_parent_ok:
        move    011,2                   ; parent slot
        move    3,(010)
        addi    3,7                     ; slot 1
        movei   4,1
memfs_new_free_loop:
        caile   4,077
        jrst    memfs_new_fail
        move    5,5(3)
        trnn    5,1
        jrst    memfs_new_free_found
        addi    3,7
        aoja    4,memfs_new_free_loop
memfs_new_free_found:
        move    7,4                     ; new slot
        move    6,7
        imuli   6,7
        add     6,(010)                 ; np
        move    1,6
        pushj   17,memfs_clear_node
        move    1,6
        hrl     1,012
        blt     1,4(6)                  ; five-word name
        hrlz    3,011                   ; parent in high half
        iori    3,5                     ; USED|WRITABLE
        movem   3,5(6)
        move    4,015
        dpb     4,[POINT 3,5(6),20]     ; type
        move    4,013
        dpb     4,[POINT 12,5(6),32]    ; mode
        setzm   6(6)                     ; no data allocation yet
        hrrz    1,7
        tlo     1,040001
        movem   1,(014)
        pushj   17,vfs_current_owner
        move    3,(010)
        addi    3,01000
        add     3,7
        movem   1,(3)
        move    1,010
        move    2,7
        pushj   17,memfs_touch_slot
        move    1,010
        move    2,011
        pushj   17,memfs_touch_slot
        setz    1,
        jrst    memfs_new_done
memfs_new_fail:
        seto    1,
memfs_new_done:
        jrst    memfs_restore6

        .globl  memfs_unlink
; Resolve a child, check ownership and absence of children, release regular
; file data and clear its node metadata.
memfs_unlink:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        move    010,1                   ; fs
        move    011,2                   ; dir, then parent
        move    012,3                   ; name
        jumpe   010,memfs_restore4_fail
        move    1,010
        move    2,011
        move    3,012
        pushj   17,memfs_mutation_child
        jumpl   1,memfs_restore4_fail
        move    011,2                   ; parent slot
        move    013,1                   ; victim slot
        move    2,013                   ; guard the resolved child index
        pushj   17,memfs_owner_guard
        jumpn   0,memfs_restore4_fail
        move    3,(010)
        addi    3,7                     ; slot 1
        movei   4,1
memfs_unlink_child_loop:
        caile   4,077
        jrst    memfs_unlink_no_children
        move    5,5(3)
        trnn    5,1
        jrst    memfs_unlink_child_next
        hlrz    5,5
        camn    5,013
        jrst    memfs_restore4_fail
memfs_unlink_child_next:
        addi    3,7
        aoja    4,memfs_unlink_child_loop
memfs_unlink_no_children:
        move    4,013
        imuli   4,7
        add     4,(010)
        ldb     5,[POINT 3,5(4),20]
        caie    5,2
        jrst    memfs_unlink_clear
        move    1,010
        move    2,013
        movei   3,0
        pushj   17,memfs_resize
        jumpn   1,memfs_restore4_fail
memfs_unlink_clear:
        move    1,013
        imuli   1,7
        add     1,(010)
        pushj   17,memfs_clear_node
        move    4,(010)
        addi    4,01000
        add     4,013
        setzm   (4)                     ; clear owner
        addi    4,0100
        setzm   (4)                     ; clear mtime
        move    1,010
        move    2,011
        pushj   17,memfs_touch_slot
        jrst    memfs_restore4_zero

        .globl  memfs_rename
; Resolve source and unused destination, reject directory cycles, and
; update the node's name and parent.
memfs_rename:
        move    7,-1(17)                ; C arg 5: newname
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        push    17,014
        push    17,015
        push    17,016
        move    010,1                   ; fs
        move    011,2                   ; olddir, later victim slot
        move    012,3                   ; oldname
        move    013,4                   ; newdir
        move    014,7                   ; newname
        jumpe   010,memfs_rename_fail
        move    1,010
        move    2,011
        move    3,012
        pushj   17,memfs_mutation_child
        jumpl   1,memfs_rename_fail
        move    015,2                   ; old parent
        move    011,1                   ; victim slot
        move    1,010
        move    2,013
        move    3,014
        pushj   17,memfs_mutation_child
        camn    1,[-1]
        jrst    memfs_rename_target_ok  ; valid parent, destination absent
        jrst    memfs_rename_fail
memfs_rename_target_ok:
        move    016,2                   ; new parent
        move    4,011
        imuli   4,7
        add     4,(010)                 ; victim np
        ldb     5,[POINT 3,5(4),20]
        caie    5,1
        jrst    memfs_rename_apply
        ; Prevent moving a directory below itself.
        move    7,016
memfs_rename_up:
        camn    7,011
        jrst    memfs_rename_fail
        jumpe   7,memfs_rename_apply
        caile   7,077
        jrst    memfs_rename_fail
        move    5,7
        imuli   5,7
        add     5,(010)
        move    6,5(5)
        trnn    6,1
        jrst    memfs_rename_fail
        hlrz    7,6
        jrst    memfs_rename_up
memfs_rename_apply:
        move    4,011
        imuli   4,7
        add     4,(010)
        hrlm    016,5(4)
        move    1,4
        hrl     1,014
        blt     1,4(4)
        move    1,010
        move    2,015
        pushj   17,memfs_touch_slot
        move    2,016
        camn    2,015
        jrst    memfs_rename_touch_done
        move    1,010
        pushj   17,memfs_touch_slot
memfs_rename_touch_done:
        setz    1,
        jrst    memfs_rename_done
memfs_rename_fail:
        seto    1,
memfs_rename_done:
memfs_restore7:
        pop     17,016
memfs_restore6:
        pop     17,015
memfs_restore5:
        pop     17,014
memfs_restore4:
        pop     17,013
memfs_restore3:
        pop     17,012
memfs_restore2:
        pop     17,011
memfs_restore1:
        pop     17,010
        popj    17,

        .globl  memfs_chmod
; Apply mode, owner or time changes to a writable validated node, refusing
; changes while XIP metadata is pinned.
memfs_chmod:
        jumpe   1,kret_neg1
        move    7,1                     ; fs
        move    0,4                     ; private value; memfs_slot clobbers AC4
        pushj   17,memfs_slot           ; command remains in AC3
        jumpl   1,kret_neg1
        trnn    6,4
        jrst    kret_neg1
        ; A pinned raw XIP extent has stable code bytes but must also have
        ; stable executable metadata.  CHMOD, CHOWN and UTIME share this
        ; entry: changing any of them would invalidate the provenance that
        ; was certified when the XIP pin was acquired. Preserve both the
        ; validated slot (AC1, needed by CHOWN/UTIME) and command (AC3)
        ; across the existing four-entry pin probe. No new state is needed.
        push    17,1
        push    17,3
        pushj   17,memfs_xip_is_pinned
        move    4,1                     ; probe result, AC4 no longer needed
        pop     17,3
        pop     17,1
        jumpn   4,kret_neg1
        caile   3,07777
        jrst    memfs_setattr
        dpb     3,[POINT 12,5(5),32]
        jrst    kret_zero
memfs_setattr:
        subi    3,0100000               ; CHOWN=0, UTIME=1
        caile   3,1
        jrst    kret_neg1
        lsh     3,6                     ; select 01000 or 01100 table
        addi    3,01000
        add     3,(7)
        add     3,1                     ; validated slot
        movem   0,(3)
        jrst    kret_zero

        .globl  memfs_truncate_words
; Check the owner guard and regular-file type, resize the file and update
; its modification time.
memfs_truncate_words:
        pushj   17,memfs_owner_guard
        jumpn   0,kret_neg1
        push    17,1                     ; fs
        push    17,0                     ; slot placeholder
        pushj   17,memfs_slot           ; words remain in AC3
        jumpl   1,memfs_truncate_fail
        movem   1,(17)                   ; slot
        ldb     4,[POINT 3,5(5),20]
        caie    4,2
        jrst    memfs_truncate_fail
        move    2,(17)
        move    1,-1(17)
        pushj   17,memfs_resize
        jumpn   1,memfs_truncate_fail
        move    1,-1(17)
        move    2,(17)
        pushj   17,memfs_touch_slot
        setz    1,
        jrst    memfs_truncate_done
memfs_truncate_fail:
        seto    1,
memfs_truncate_done:
        sub     17,kconst_2_2
        popj    17,

; int memfs_readdir(const struct memfs *fs, vnode_t dir,
;     unsigned int off, struct vfs_dirent *ent)
        .globl  memfs_readdir
memfs_readdir:
        jumpe   4,kret_neg1
        move    0,4                     ; memfs_slot clobbers AC4
        move    7,1
        pushj   17,memfs_slot
        jumpl   1,kret_neg1
        move    2,1                     ; parent slot
        move    1,7                     ; restore fs
        move    4,0                     ; restore ent
        ldb     0,[POINT 3,5(5),20]
        caie    0,1                     ; directory
        jrst    kret_neg1

        move    5,(1)
        addi    5,7                     ; slot 1
        movei   6,1
        movei   0,0                     ; matching-entry ordinal
memfs_readdir_loop:
        caile   6,077
        jrst    kret_zero
        move    7,5(5)
        trnn    7,1
        jrst    memfs_readdir_next
        hlrz    7,7
        came    7,2
        jrst    memfs_readdir_next
        camn    0,3
        jrst    memfs_readdir_found
        addi    0,1
memfs_readdir_next:
        addi    5,7
        aoja    6,memfs_readdir_loop
memfs_readdir_found:
        move    0,5
        hrl     0,5
        hrr     0,4
        blt     0,4(4)                  ; copy five-word name
        ldb     0,[POINT 3,5(5),20]
        movem   0,5(4)
        jrst    kret_one

; int memfs_stat(const struct memfs *fs, vnode_t node,
;     struct vfs_stat *st)
        .globl  memfs_stat
memfs_stat:
        jumpe   3,kret_neg1
        move    7,1                     ; fs
        pushj   17,memfs_slot
        jumpl   1,kret_neg1
        move    6,1                     ; slot
        ldb     4,[POINT 3,5(5),20]
        movem   4,(3)
        ldb     4,[POINT 12,5(5),32]
        movem   4,1(3)
        setzm   2(3)                    ; reserved
        hrrz    4,6(5)
        movem   4,3(3)
        move    4,(7)
        addi    4,01000
        add     4,6
        move    1,(4)                   ; compact UID9,,GID9 owner
        move    5,1
        lsh     5,-011
        andi    5,0777
        movem   5,4(3)                  ; uid
        andi    1,0777
        movem   1,5(3)                  ; gid
        move    4,0100(4)               ; mtime follows owner table
        movem   4,6(3)                  ; mtime
        jrst    kret_zero

; int memfs_parent(const struct memfs *fs, vnode_t node,
;     vnode_t *parentp, struct vfs_name *namep)
        .globl  memfs_parent
memfs_parent:
        jumpe   3,kret_neg1
        move    0,4                     ; memfs_slot clobbers AC4
        move    7,1
        pushj   17,memfs_slot
        jumpl   1,kret_neg1
        move    2,5                     ; preserve child np
        move    1,7                     ; restore fs
        move    4,0                     ; restore optional namep
        hlrz    5,6                     ; parent slot
        caile   5,077
        jrst    kret_neg1
        move    7,5
        imuli   7,7
        add     7,(1)
        move    0,5(7)
        trnn    0,1
        jrst    kret_neg1
        hrrz    0,5
        tlo     0,040001
        movem   0,(3)
        jumpe   4,memfs_parent_ok
        move    0,2
        hrl     0,2
        hrr     0,4
        blt     0,4(4)                  ; copy child name
memfs_parent_ok:
        jrst    kret_zero

; Singleton resident MEMFS state.  A MEMFS MRES represents exactly one mounted
; in-memory filesystem; carrying a context pointer through a C switch was dead
; generality.
        .bss
        .globl  memfs_mres_fs
; Three-word singleton MEMFS state: node extent address, data capacity and
; logical words used.
memfs_mres_fs:
        .block  3
        .text

        .globl  vfs_name_words_equal
        .globl  fs_zero_words
        .globl  fs_mres_context_vector_dispatch
        .globl  mm_alloc
        .globl  mm_free
        .globl  memfs_data_init
        .globl  memfs_data_destroy
        .globl  memfs_snapshot_mount
        .globl  vfs_current_owner
        .globl  wall_time36
        .globl  vfs_mount
        .globl  memfs_mres_dispatch
        .globl  memfs_lookup
        .globl  memfs_create
        .globl  memfs_mkdir
        .globl  memfs_unlink
        .globl  memfs_rename
        .globl  memfs_chmod
        .globl  memfs_truncate_words
        .globl  memfs_read_words
        .globl  memfs_write_words

; Create the singleton MEMFS instance on demand.
;
; Namespace nodes remain one compact allocation.  Mutable file data is
; demand-allocated by memfs_data in a bounded number of MM chunks; its free
; lists live inside free chunk storage.  Growth may relocate the affected file
; but never compacts unrelated files, and a completely free chunk returns to MM.
;
; AC1 = already-resolved mount-point vnode
; AC2 = total words to allocate
; AC3 = MEMFS mount-policy flags; bit 0002 requests persistent backing.
;
; 64 seven-word nodes consume 0700 words, followed by 0100 backing words,
; 0100 direct UID9,GID9 owner words, and 0100 mtime words.  The metadata area
; is rounded to five 0200-word blocks (01200 words) for snapshot I/O.
; Dynamic owner 011 is reserved for the singleton MEMFS allocation.
memfs_mres_mount:
        skipe   memfs_mres_fs
        jrst    kret_neg1          ; singleton already instantiated
        trne    3,07775
        jrst    kret_neg1          ; reject unknown policy bits
        cail    2,02000
        jrst    memfs_mres_mount_size_ok
        jrst    kret_neg1
memfs_mres_mount_size_ok:
        push    17,1                    ; target vnode
        push    17,2                    ; total words
        push    17,3                    ; mount policy flags
        push    17,[0]                  ; allocation base
        movei   5,(17)
        push    17,5                    ; fifth mm_alloc arg: basep
        movei   1,01200                 ; block-aligned namespace metadata
        movei   2,3                     ; MM_TYPE_KERNEL_DYNAMIC
        movei   3,011                   ; MEMFS_MM_OWNER
        setz    4,                      ; MM_ALLOC_LOW
        pushj   17,mm_alloc
        sub     17,kconst_1_1
        jumpn   1,memfs_mres_mount_bad

        move    1,(17)
        movei   2,01200
        pushj   17,fs_zero_words
        move    5,(17)
        move    6,[0107775]             ; DIR, mode 0777, USED|WRITABLE
        movem   6,5(5)                  ; root-node meta

        movem   5,memfs_mres_fs
        move    6,-2(17)                ; requested total-word ceiling
        subi    6,0700                  ; preserve old data-capacity semantics
        movem   6,memfs_mres_fs+1
        setzm   memfs_mres_fs+2         ; logical file words in use
        .globl  clkbind_mfr1
; Clock binding for the initial root modification time before snapshot
; restoration.
clkbind_mfr1:
        pushj   17,wall_time36
        move    5,memfs_mres_fs
        movem   1,01100(5)              ; fresh root mtime; restore may replace it
        movei   1,memfs_mres_fs
        move    2,6
        pushj   17,memfs_data_init

        movei   1,memfs_mres_fs
        move    2,-1(17)
        pushj   17,memfs_snapshot_mount
        ; v1485: a corrupt snapshot must not retain the unpublished
        ; 01200-word namespace extent and a stale singleton record.
        jumpn   1,memfs_mres_mount_cleanup

        push    17,[0]                  ; mounted-root scratch
        movei   6,(17)
        push    17,6                    ; sixth arg: rootp
        push    17,[0]                  ; fifth arg: VFS_MOUNT_RW
        move    1,-6(17)                ; target vnode
        movei   2,4                     ; MEMFS_PROVIDER
        movei   3,1                     ; MEMFS_KIND_NODE
        setz    4,                      ; root node slot
        pushj   17,vfs_mount
        sub     17,kconst_3_3
        jumpe   1,memfs_mres_mount_done

memfs_mres_mount_cleanup:
        ; Free the allocation before clearing its ownership record.
        ; On MM refusal retain the record rather than orphaning RAM.
        move    1,(17)
        movei   2,3
        movei   3,011
        pushj   17,mm_free
        jumpn   1,memfs_mres_mount_bad
        movei   1,memfs_mres_fs
        movei   2,3
        pushj   17,fs_zero_words
        seto    1,
        jrst    memfs_mres_mount_done
memfs_mres_mount_bad:
        seto    1,
memfs_mres_mount_done:
        sub     17,kconst_4_4
        popj    17,

; Release all demand data and the namespace allocation when VFS unmounts MEMFS.  VFS has already
; rejected active FIFO users and synchronized the provider before this call,
; so no live vnode may retain storage after the allocations are returned.
memfs_mres_prepare_unmount:
        push    17,1                    ; context across reference check
        pushj   17,memfs_owner_root
        jumpe   1,memfs_unmount_xip
        ldb     1,[POINT 6,1,11]
        pushj   17,proc_swap_mount_busy
        jumpn   1,memfs_mres_unmount_pinned
memfs_unmount_xip:
        pushj   17,memfs_xip_any_pinned
        jumpn   1,memfs_mres_unmount_pinned
        pop     17,1
        push    17,1                    ; struct memfs * context
        pushj   17,memfs_data_destroy   ; release demand-allocated data chunks
        jumpn   1,memfs_mres_unmount_bad ; preflight refused; VFS still owns it
        move    1,(17)
        move    1,(1)                   ; namespace allocation base
        jumpe   1,memfs_mres_unmount_bad
        movei   2,3                     ; MM_TYPE_KERNEL_DYNAMIC
        movei   3,011                   ; MEMFS_MM_OWNER
        pushj   17,mm_free
        jumpn   1,memfs_mres_unmount_bad
        move    1,(17)
        ; v1476: memfs_mres_fs is exactly three MRES words.  Clearing
        ; five corrupted the next two BSS words (or adjacent module core)
        ; on every successful unmount, including after a refused retry.
        movei   2,3
        pushj   17,fs_zero_words
        sub     17,kconst_1_1
        jrst    kret_zero
memfs_mres_unmount_bad:
        sub     17,kconst_1_1
        jrst    kret_neg1
memfs_mres_unmount_pinned:
        sub     17,kconst_1_1
        jrst    kret_neg1

; MEMINFO calls this exported entry directly; overwrite request a/b.
        .globl  memfs_mres_usage
memfs_mres_usage:
        move    2,memfs_mres_fs+2       ; used_words
        movem   2,1(1)
        move    2,memfs_mres_fs+1       ; pool_words
        movem   2,2(1)
        jrst    kret_zero

; Shutdown hook.  Snapshot publication is added behind this entry; until a
; persistent mount is active this is intentionally a zero-cost provider no-op.
        .globl  memfs_mres_shutdown
memfs_mres_shutdown:
        jrst    memfs_snapshot_shutdown

; CREATE op multiplexes regular files and FIFO nodes so FIFO support costs
; no additional permanent provider-vector slot.  Bit 010000 is outside the
; twelve-bit mode and is private to vfs_mkfifo().
memfs_mres_create:
        trnn    4,010000
        jrst    memfs_create
        andi    4,07777
        jrst    memfs_mkfifo

; Route MEMFS mount, space and private XIP requests, or dispatch ordinary
; operations with the singleton context.
memfs_mres_dispatch:
memfs_mres_reg_dispatch:
        cain    6,031                   ; pinned XIP physical-base query
        jrst    memfs_xip_owns_base
        cain    6,030                   ; strict raw XIP no-write admit
        jrst    memfs_mres_xip_safe_admit
        caie    6,023                   ; 19 decimal: MEMFS_MOUNT
        jrst    memfs_mres_not_mount
        jrst    memfs_mres_mount
memfs_mres_not_mount:
        cain    6,027                   ; private XIP image admit, no VFS slot
        jrst    memfs_mres_xip_admit
        cain    6,026                   ; private VM XIP release (22 decimal)
        jrst    memfs_mres_xip_release
        cain    6,025                   ; FS_MRES_OP_SPACE
        jrst    memfs_mres_space
        move    7,[memfs_mres_vector]
        movei   0,memfs_mres_fs
        jrst    fs_mres_context_vector_dispatch

; AC1=vnode, AC2=&base, AC3=&entry. All validation/pinning stays inside
; movable MEMFS; only a separately trusted caller may use this private
; operation to construct a process mapping. Return 0 or -1.
memfs_mres_xip_admit:
        move    4,3
        move    3,2
        move    2,1
        movei   1,memfs_mres_fs
        jrst    memfs_xip_admit

; Identical argument ABI to the format-only operation.  Certification
; belongs to MEMFS while its private MM pin and file contents are stable.
memfs_mres_xip_safe_admit:
        move    4,3
        move    3,2
        move    2,1
        movei   1,memfs_mres_fs
        jrst    memfs_xip_safe_admit

; AC1=physical base. Return 1 if this XIP reference was released, 0 if
; not owned, -4 if an owned pin could not be released. The -1 result is
; reserved for an absent MRES provider: VM teardown may use its normal
; MM_TYPE_PROCESS fallback only for that absence or a non-XIP base.
; An owned XIP pin refusal must never be retried as a process MM free.
; No new MRES vector or ownership word.
memfs_mres_xip_release:
        push    17,1
        pushj   17,memfs_xip_owns_base
        jumpe   1,memfs_mres_xip_not_owned
        move    1,(17)
        pushj   17,memfs_xip_unpin_base
        jumpn   1,memfs_mres_xip_error
        movei   1,1
        jrst    memfs_mres_xip_release_done
memfs_mres_xip_not_owned:
        setz    1,
        jrst    memfs_mres_xip_release_done
memfs_mres_xip_error:
        movni   1,4                    ; owned XIP error, not missing provider
memfs_mres_xip_release_done:
        sub     17,[1,,1]
        popj    17,

; SPACE returns total/used logical data words in AC1/AC2.
memfs_mres_space:
        skipn   memfs_mres_fs
        jrst    kret_neg1
        move    1,memfs_mres_fs+1
        move    2,memfs_mres_fs+2
        popj    17,

        .data
memfs_mres_vector:
        .word   memfs_lookup,,memfs_readdir
        .word   memfs_stat,,memfs_parent
        .word   memfs_parent,,memfs_mres_create
        .word   memfs_mkdir,,0
        .word   memfs_unlink,,memfs_rename
        .word   memfs_truncate_words,,memfs_chmod
        .word   memfs_read_words,,memfs_write_words
        .word   kret_zero,,memfs_mres_prepare_unmount
        .text
