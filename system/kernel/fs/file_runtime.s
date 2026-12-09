; FILE descriptors and cwd live in the current process's stable u-area.
; file_table is a one-word KCORE pointer to its 16-entry descriptor table;
; cwd occupies the word immediately before the table.
        .globl  file_table

        .text
; file_runtime.s -- compact resident FILE/path primitives for PDP-6/PDP-10.
        .text

; int file_check_access(vnode_t node, unsigned int need)
; KCC builds a large save frame around the short stat/access sequence.  Keep
; the policy itself in C (file_access_stat) and replace only this target-side
; wrapper.  The eighth stack word preserves NEED across the seven-word vfs_stat().
        .globl  file_check_access
        .globl  file_access_stat
        .globl  file_open
        .globl  file_lookup_path
        .globl  file_parent_path
        .globl  vfs_stat
        .globl  vfs_create
        .globl  vfs_truncate
        .globl  pipe_fifo_open
        .globl  proc_swap_backing_busy
        .globl  file_new_fd
        .globl  file_table
; Every descriptor contains its entire six-bit mount ID. A single mask
; reconstructs the canonical vnode without accessing other process words.
        .globl  file_node_from_fd
file_node_from_fd:
        move    1,(1)
        tlz     1,700070              ; retain all six mount bits
        popj    17,

file_check_access:
        caile   2,7
        jrst    kret_neg1
        add     17,kconst_10_10
        movem   2,-7(17)
        movei   2,-6(17)               ; seven-word struct vfs_stat
        pushj   17,vfs_stat
        jumpn   1,file_check_access_stat_bad
        movei   1,-6(17)
        move    2,-7(17)
        pushj   17,file_access_stat
        jumpn   1,file_check_access_perm_bad
        jrst    file_check_access_done
file_check_access_stat_bad:
        movni   1,2
        jrst    file_check_access_done
file_check_access_perm_bad:
        movni   1,3
file_check_access_done:
        sub     17,kconst_10_10
        popj    17,

; int file_access_stat(const struct vfs_stat *st, unsigned int need)
        .globl  proc_table
        .globl  proc_current_slot
file_access_stat:
        pushj   17,file_current_cred
        hlrz    7,6
        jumpe   7,kret_zero
        move    5,1(1)
        came    7,4(1)
        jrst    file_access_group
        lsh     5,-6
        jrst    file_access_test
file_access_group:
        hrrz    6,6
        came    6,5(1)
        jrst    file_access_test
        lsh     5,-3
file_access_test:
        and     5,2
        came    5,2
        jrst    kret_neg1
        jrst    kret_zero

; Return current uid,,gid in AC6, or zero for bootstrap/no-uarea context.
; AC2..AC4 are preserved so short privilege checks do not need to spill normal
; syscall arguments.  AC5..AC7 are caller-scratch in these resident wrappers.
file_current_cred:
        skipn   5,proc_table
        jrst    file_current_cred_zero
        skipn   6,proc_current_slot
        jrst    file_current_cred_zero
        imuli   6,3
        add     6,5
        move    7,(6)
        trnn    7,0400000
        jrst    file_current_cred_zero
        hlrz    7,7
        move    6,066(7)
        and     6,[000777000777]        ; UID9,,GID9, not future FD extension bits
        popj    17,

file_current_cred_zero:
        setz    6,
        popj    17,

; int file_open(const kword_t *path, unsigned int flags)
; Compact PDP-6 spelling of the C policy.  AC10 keeps PATH, AC11 FLAGS,
; AC12 the allocated fd and AC13 its struct file pointer.  The 14-word local
; record contains node, parent dir, five-word leaf name, and seven-word stat.
file_open:
        push    17,10
        push    17,11
        push    17,12
        push    17,13
        move    10,1
        move    11,2
        add     17,[016,,016]

        movei   2,-015(17)             ; node
        move    1,10
        pushj   17,file_lookup_path
        jumpe   1,file_open_stat

        trnn    11,010                 ; FILE_O_CREAT
        jrst    file_open_fail
        movei   3,-013(17)             ; leaf
        movei   2,-014(17)             ; parent dir
        move    1,10
        pushj   17,file_parent_path
        jumpn   1,file_open_fail
        move    1,-014(17)
        pushj   17,file_parent_write_access_v367
        jumpn   1,file_open_fail
        move    1,-014(17)
        movei   2,-013(17)
        movei   3,0666
        movei   4,-015(17)
        pushj   17,vfs_create
        jumpn   1,file_open_fail

file_open_stat:
        move    1,-015(17)
        movei   2,-6(17)
        pushj   17,vfs_stat
        jumpn   1,file_open_fail

        setz    12,                    ; requested access mask
        trne    11,1                   ; FILE_O_READ
        tro     12,4
        trne    11,022                 ; WRITE or TRUNC requires write access
        tro     12,2
file_open_access:
        movei   1,-6(17)
        move    2,12
        pushj   17,file_access_stat
        jumpn   1,file_open_fail

        trnn    11,020
        jrst    file_open_newfd
        move    1,-6(17)               ; st.type
        caie    1,2                    ; VFS_TYPE_REG
        jrst    file_open_newfd
        move    1,-015(17)
        setz    2,
        pushj   17,vfs_truncate
        jumpn   1,file_open_fail

file_open_newfd:
        move    3,-6(17)               ; VFS type is already 1 for DIR
        caie    3,1                    ; other types have no DIR marker
        setz    3,
file_open_newfd_call:
        move    1,-015(17)
        move    2,11
        pushj   17,file_new_fd
        jumpl   1,file_open_return
        move    12,1
        move    13,1
        ash     13,1
        add     13,file_table

        move    1,-6(17)
        caie    1,7                    ; VFS_TYPE_FIFO
        jrst    file_open_regular
        move    1,-015(17)
        move    2,(13)
        pushj   17,pipe_fifo_open
        jumpe   1,file_open_fifo_fail
        move    2,(13)
        and     2,[700070000000]      ; retain only descriptor metadata
        ior     1,2
        movem   1,(13)
        setzm   1(13)
        jrst    file_open_success        ; share descriptor publication

file_open_fifo_fail:
        setzm   (13)
        setzm   1(13)
        seto    1,
        jrst    file_open_return

file_open_regular:
        move    1,-6(17)
        caie    1,2                    ; VFS_TYPE_REG
        jrst    file_open_append
        movsi   1,010                  ; FILE_META_REGULAR
        iorm    1,(13)
        ; Existing local descriptors for this vnode share FLOCK mode.
        ; This scan is paid only by regular OPEN, never READ/WRITE.
        move    4,(13)
        and     4,[077707777777]
        move    2,file_table
        movei   3,020
file_open_lock_scan_v417:
        camn    2,13
        jrst    file_open_lock_next_v417
        move    5,(2)
        move    6,5
        and     6,[077707777777]
        came    6,4
        jrst    file_open_lock_next_v417
        tlnn    5,000030
        jrst    file_open_lock_next_v417
        and     5,[000030000000]
        move    6,(13)
        tlz     6,000030
        ior     6,5
        movem   6,(13)
        jrst    file_open_append
file_open_lock_next_v417:
        addi    2,2
        sojg    3,file_open_lock_scan_v417
file_open_append:
        trnn    11,4                   ; FILE_O_APPEND
        jrst    file_open_success
        ; A regular file already has a nonzero state in LH 000030.
        ; Reuse the otherwise exclusive DIR bit for descriptor append.
        move    1,(13)
        tlnn    1,000030               ; only regular files
        jrst    file_open_append_offset
        tlo     1,100000               ; FILE_META_APPEND
        movem   1,(13)
file_open_append_offset:
        move    1,-3(17)               ; st.size_words
        movem   1,1(13)
file_open_success:
        move    1,12
        jrst    file_open_return

file_open_fail:
        seto    1,
file_open_return:
        sub     17,[016,,016]
        pop     17,13
        pop     17,12
        pop     17,11
        pop     17,10
        popj    17,

; kword_t vfs_current_owner(void)
; Return one compact 18-bit UID9,,GID9 value in AC1.  Keeping this conversion
; here gives D6FS, MEMFS, and mount-owned filesystems one credential source.
        .globl  vfs_current_owner
vfs_current_owner:
        pushj   17,file_current_cred
        hlrz    1,6
        andi    1,0777
        lsh     1,011
        hrrz    2,6
        andi    2,0777
        ior     1,2
        popj    17,

; int file_check_root(void)
        .globl  file_check_root
file_check_root:
        pushj   17,file_current_cred
        hlrz    1,6
        jumpe   1,kret_zero
        jrst    kret_neg1

; int file_check_owner(vnode_t node)
        .globl  file_check_owner
file_check_owner:
        add     17,kconst_7_7
        movei   2,-6(17)
        pushj   17,vfs_stat
        jumpn   1,file_owner_done       ; vfs_stat already returns -1
        pushj   17,file_current_cred
        hlrz    6,6
        jumpe   6,file_owner_done       ; AC1 is still zero
        camn    6,-2(17)                ; owner match keeps AC1 zero
        jrst    file_owner_done
        seto    1,
file_owner_done:
        sub     17,kconst_7_7
        popj    17,

        .globl  file_path_char
        .globl  vfs_name_char
; unsigned int file_path_char(path, pos)
; unsigned int vfs_name_char(name, pos) -- identical packed 36-bit layout
; pos is bounded by FILE_PATH_MAX_CHARS, so signed IDIVI is sufficient and
; avoids constructing a 72-bit unsigned dividend for DIVI.
vfs_name_char:
file_path_char:
        idivi   2,6
        move    4,3
        muli    4,6
        trne    4,1
        tloa    5,0400000
        tlz     5,0400000
        add     1,2
        move    1,1(1)
        move    4,5
        subi    4,036
        lsh     1,0(4)
        andi    1,077
        popj    17,

        .globl  file_path_setchar
        .globl  vfs_name_setchar
; void file_path_setchar(path, pos, ch)
; void vfs_name_setchar(name, pos, ch) -- same packed character field
vfs_name_setchar:
file_path_setchar:
        idivi   2,6
        move    5,3
        muli    5,6
        trne    5,1
        tloa    6,0400000
        tlz     6,0400000
        movei   4,036
        sub     4,6
        movei   5,077
        lsh     5,0(4)
        add     1,2
        andca   5,1(1)
        andi    3,077
        lsh     3,0(4)
        ior     5,3
        movem   5,1(1)
        popj    17,

        .globl  kret_zero
        .globl  kret_one
        .globl  kret_neg1
        .globl  vfs_readchar
        .globl  vfs_writechar
        .globl  pipe_add_ref
        .globl  pipe_close_ref
        .globl  pipe_fifo_detach
        .globl  lpt_putchar_jump
        .globl  lpt_write_s6rec_call
        .globl  tty_write_s6rec_call
        .globl  tty_read_s6rec_call
        .globl  ttydpy_putchar_call
        .globl  ttydpy_getchar_call
        .globl  dpy_close_words_call
        .globl  dpy_write_words_call
        .globl  wcnsls_read_words_call
        .globl  wcnsls_write_words_call
        .globl  ptr_read_words_call
        .globl  ptp_write_words_call
        .globl  cr_read_words_call
        .globl  cp_write_words_call

; int file_readchar(int fd)
; Validate the descriptor exactly as the C wrapper did, then advance the
; character offset only after a successful one-character VFS transfer.
        .globl  file_readchar
file_readchar:
        push    17,010
        push    17,011
        setz    011,
        push    17,0                   ; one-word character result
        pushj   17,file_find
        jumpe   1,file_readchar_fail
        move    3,(1)
        tlnn    3,100000               ; directory or regular O_APPEND
        jrst    file_readchar_notdir
        tlnn    3,000030               ; only state=0 means directory
        jrst    file_readchar_fail
file_readchar_notdir:
        tlnn    3,400000               ; FILE_META_READ
        jrst    file_readchar_fail
        move    010,1
        pushj   17,file_cursor_lock_v142
        move    011,1
        jumpe   011,file_readchar_fail
        move    1,010
        move    1,010
        pushj   17,file_node_from_fd
        move    2,(011)
        movei   3,(17)
        pushj   17,vfs_readchar
        came    1,[-3]                 ; VFS_DEVICE_IO
        jrst    file_readchar_result
        move    1,010
        pushj   17,file_node_from_fd
        camn    1,[020002000000]       ; MonitorFS device view CTY0 IO endpoint
        jrst    file_readchar_cty
        camn    1,[020002000023]       ; TTYDPY0: CTY0 input + DPY0 output
        jrst    file_readchar_ttydpy
        seto    1,                     ; other device streams are unsupported
        jrst    file_readchar_done
file_readchar_ttydpy:
ttydpy_getchar_call:
        pushj   17,kret_neg1
        jrst    file_readchar_done
file_readchar_cty:
        move    1,[-3]
        jrst    file_readchar_done
file_readchar_result:
        jumpg   1,file_readchar_ok
        jumpe   1,file_readchar_eof
        seto    1,                     ; other VFS errors -> -1
        jrst    file_readchar_done
file_readchar_eof:
        hrroi   1,0777776              ; EOF -> -2
        jrst    file_readchar_done
file_readchar_ok:
        aos     (011)
        move    1,(17)
file_readchar_done:
        pushj   17,file_cursor_unlock_v142
        sub     17,kconst_1_1
        pop     17,011
        pop     17,010
        popj    17,
file_readchar_fail:
        seto    1,
        jrst    file_readchar_done

; int file_writechar(int fd, unsigned int ch)
        .globl  file_writechar
file_writechar:
        push    17,010
        push    17,011
        setz    011,
        push    17,2
        pushj   17,file_find
        jumpe   1,file_writechar_fail
        move    4,(1)
        tlnn    4,100000
        jrst    file_writechar_notdir
        tlnn    4,000030               ; regular O_APPEND is not directory
        jrst    file_writechar_fail
file_writechar_notdir:
        tlnn    4,200000               ; FILE_META_WRITE
        jrst    file_writechar_fail
        move    010,1
        pushj   17,file_cursor_lock_v142
        move    011,1
        jumpe   011,file_writechar_fail
        move    1,010
        move    1,010
        pushj   17,file_node_from_fd
        move    3,(17)
        move    2,(011)
        pushj   17,vfs_writechar
        came    1,[-3]
        jrst    file_writechar_result
        move    1,010
        pushj   17,file_node_from_fd
        camn    1,[020002000000]
        jrst    file_writechar_cty
        camn    1,[020002000022]       ; MonitorFS device view LPT0 IO endpoint
        jrst    file_writechar_lpt
        camn    1,[020002000023]       ; TTYDPY0
        jrst    file_writechar_ttydpy
        seto    1,
        jrst    file_writechar_done
file_writechar_ttydpy:
        move    1,(17)                 ; original character
ttydpy_putchar_call:
        pushj   17,kret_neg1
        jrst    file_writechar_done
file_writechar_lpt:
        move    1,(17)                 ; original character
        pushj   17,lpt_putchar_jump
        jrst    file_writechar_done
file_writechar_cty:
        move    1,[-3]
        jrst    file_writechar_done
file_writechar_result:
        jumpn   1,file_writechar_done
        aos     (011)
file_writechar_done:
        pushj   17,file_cursor_unlock_v142
        pop     17,2                    ; restore input character
        pop     17,011
        pop     17,010
        popj    17,
file_writechar_fail:
        seto    1,
        jrst    file_writechar_done

; int file_close(int fd)
; Mask the packed descriptor bits only at the VFS boundary.
        .globl  file_close
file_close:
        pushj   17,file_find
        jumpe   1,kret_neg1
        ; The entry helper also closes descriptors belonging to another
        ; process. It never reads or changes the global file_table pointer.
        .globl  file_close_entry_v865
file_close_entry_v865:
        push    17,010
        move    010,1
        move    2,(1)                  ; packed descriptor for pipe refs
        move    1,010
        pushj   17,file_node_from_fd
        camn    1,[020002000010]       ; DPY0 owns a persistent raw list
        jrst    file_close_dpy
        move    3,1
        hlrz    3,3
        caie    3,070001               ; PIPE provider, mount 0, kind 1
        jrst    file_close_vfs
        pushj   17,pipe_close_ref
        jrst    file_close_finish
file_close_dpy:
        ; Zero-word WRITE_WORDS stops the active raw list and frees its extent.
        ; Unlike VFS_SYNC (a no-op for devices), this result must reach
        ; file_close_finish: a failed MM release retains the descriptor.
        setz    1,
        setz    2,
dpy_close_words_call:
        pushj   17,kret_zero           ; absent DPY has no owned list
        jrst    file_close_finish
file_close_vfs:
        pushj   17,vfs_sync
file_close_finish:
        jumpn   1,file_close_done
        move    1,010
        pushj   17,file_cursor_drop_v142
        jumpn   1,file_close_done
        setzm   (010)
        setz    1,
file_close_done:
        pop     17,010
        popj    17,
file_close_fail:
        seto    1,
        jrst    file_close_done

; Root explicitly abandons ONE poisoned DTFS/D6FS FILE descriptor without a
; writeback. Ordinary CLOSE is still fail-closed and never uses this code.
; No hardware I/O, mounted-slot recycle, PIPE release or implicit repair
; occurs here. Discarding the last reference is the administrator's own
; destructive decision; VFS refuses to retire the mount until *every*
; other process's stable-uarea cwd/FILE and swap/PIPE owner is gone.
; AC1=FD; root privilege checked by the syscall entry.
        .globl  vfs_dtfs_poisoned_slot_v1531
        .globl  file_dtfs_abandon_fd_v1531
file_dtfs_abandon_fd_v1531:
        pushj   17,file_find
        jumpe   1,kret_neg1
        push    17,1                     ; exact live FILE entry
        pushj   17,file_node_from_fd
        ldb     2,[POINT 6,1,5]         ; provider
        caie    2,5
        cain    2,6
        jrst    file_poison_provider_v1939
        jrst    file_dtfs_abandon_bad_v1531
file_poison_provider_v1939:
        ldb     1,[POINT 6,1,11]        ; full six-bit mount ID
        sojl    1,file_dtfs_abandon_bad_v1531
        pushj   17,vfs_dtfs_poisoned_slot_v1531
        jumpn   1,file_dtfs_abandon_bad_v1531
        move    1,(17)
        pushj   17,file_node_from_fd
        ldb     1,[POINT 6,1,5]
        came    1,7                     ; stale provider is not this mount
        jrst    file_dtfs_abandon_bad_v1531
        move    1,(17)
        pushj   17,file_cursor_drop_v142
        jumpn   1,file_dtfs_abandon_bad_v1531
        pop     17,2
        setzm   (2)                     ; no stale packed vnode/lock bits
        setzm   1(2)                    ; clear seek position with descriptor
        jrst    kret_zero
file_dtfs_abandon_bad_v1531:
        pop     17,2
        jrst    kret_neg1

; int file_dup(int fd)
; A duplicate has the same vnode, access and lock state. Unmarked FILEs
; copy the full offset; an explicitly promoted FILE retains its cursor.
        .globl  file_dup
file_dup:
        pushj   17,file_find
        jumpe   1,kret_neg1
        move    2,file_table
        movei   3,0                    ; returned descriptor
        movei   4,020                  ; FILE_NFILE = 16
file_dup_scan:
        skipn   (2)
        jrst    file_dup_store
        addi    2,2
        addi    3,1
        sojg    4,file_dup_scan
        jrst    kret_neg1
file_dup_store:
        ; Both words include the entire vnode and descriptor metadata.
        push    17,3                    ; preserve new fd across pipe call
        pushj   17,file_clone_descriptor_v361
        pop     17,3
file_dup_return:
        move    1,3
        popj    17,

; int file_dup2(int oldfd, int newfd)
; Validate both descriptors before changing NEWFD.  If NEWFD is open, close it
; first; file_close leaves the descriptor intact when its sync fails.  OLD/NEW
; equality is a no-op, except the explicit high-bit self-promotion request.
; Descriptor copying intentionally matches file_dup().
        .globl  file_dup2
file_dup2:
        trne    2,0400000
        jrst    file_dup2_share_v142
        caile   2,017                   ; FILE_FD_MAX
        jrst    kret_neg1
        push    17,1                    ; old fd
        push    17,2                    ; new fd
        pushj   17,file_find
        jumpe   1,file_dup2_bad
        move    2,-1(17)                ; old fd
        came    2,(17)                  ; old == new?
        jrst    file_dup2_replace
        move    1,(17)
        jrst    file_dup2_done
file_dup2_share_v142:
        caile   2,0400017
        jrst    kret_neg1
        andi    2,017
        came    1,2
        jrst    kret_neg1
        push    17,1
        pushj   17,file_find
        jumpe   1,file_dup2_share_bad_v142
        pushj   17,file_share_cursor_v142
        jumpn   1,file_dup2_share_bad_v142
        pop     17,1
        popj    17,
file_dup2_share_bad_v142:
        pop     17,2
        jrst    kret_neg1
file_dup2_replace:
        move    2,(17)
        lsh     2,1
        add     2,file_table
        skipn   (2)
        jrst    file_dup2_copy
        move    1,(17)
        pushj   17,file_close
        jumpn   1,file_dup2_bad
file_dup2_copy:
        move    1,-1(17)
        pushj   17,file_find
        jumpe   1,file_dup2_bad         ; cannot fail after validation
        move    2,(17)
        lsh     2,1
        add     2,file_table
        pushj   17,file_clone_descriptor_v361
file_dup2_no_pipe:
        move    1,(17)
        jrst    file_dup2_done
file_dup2_bad:
        seto    1,
file_dup2_done:
        pop     17,2
        pop     17,2
        popj    17,

 ; Shared FILE pair cloning: AC1 source descriptor pointer, AC2 destination.
 ; The helpers below consume AC1/AC2/AC4 and can clobber AC3, AC6, AC7.
 ; Preserve destination in AC2 for pipe reference accounting; callers preserve
 ; any live fd index across the call.
file_clone_descriptor_v361:
        move    4,2
        hrl     4,1
        blt     4,1(2)
        move    4,(2)
        tlnn    4,040
        jrst    file_clone_pipe_v142
        move    4,1(2)
        aos     1(4)
file_clone_pipe_v142:
        move    1,2
        pushj   17,file_node_from_fd
        hlrz    1,1
        caie    1,070001               ; PIPE provider
        popj    17,
        move    1,(2)
        jrst    pipe_add_ref           ; tail-call; preserves existing ABI

; Process-local vnode-wide advisory FLOCK; separate OPENs share lock state.
        .globl  file_lock
file_lock:
        push    17,2                    ; file_find may clobber operation
        pushj   17,file_find
        pop     17,2
        jumpe   1,kret_neg1
        move    4,(1)                   ; selected packed node/state
        tlnn    4,000030                ; regular state is nonzero
        jrst    kret_neg1
        caige   2,1                    ; SHARED..UNLOCK are 1..3
        jrst    kret_neg1
        caile   2,3
        jrst    kret_neg1
        move    6,file_lock_modes-1(2)
file_lock_update:
        move    2,file_table
        movei   3,020
file_lock_update_loop:
        move    4,(2)
        move    7,4
        xor     7,(1)
        tdne    7,[077707777777]       ; all provider/kind/mount/index bits
        jrst    file_lock_update_next
        tlz     4,000030                ; replace regular/lock state
        ior     4,6
        movem   4,(2)
file_lock_update_next:
        addi    2,2
        sojg    3,file_lock_update_loop
        jrst    kret_zero

file_lock_modes:
        .long   000020000000            ; VFS_LOCK_SHARED
        .long   000030000000            ; VFS_LOCK_EXCLUSIVE
        .long   000010000000            ; UNLOCK -> regular, unlocked

; void file_unlock_mount(unsigned int mount_id)
; Clear regular/lock state for the specified full six-bit mount ID.
        .globl  file_unlock_mount
file_unlock_mount:
        move    2,file_table
        movei   3,020                  ; FILE_NFILE = 16
file_unlock_mount_loop:
        skipn   4,(2)
        jrst    file_unlock_mount_next
        ldb     5,[POINT 6,4,11]       ; retain packed word in AC4
        came    5,1
        jrst    file_unlock_mount_next
        tlz     4,000030
        movem   4,(2)
file_unlock_mount_next:
        addi    2,2
        sojg    3,file_unlock_mount_loop
        popj    17,

; int file_mount_busy_v1523(unsigned int mount_id)
;
; A mount slot must not be retired while ANY stable process u-area still
; contains an open FILE descriptor or cwd referring to it. Checking only
; file_table (the current process) is insufficient: other runnable and
; swapped processes retain their u-areas and may later access an old vnode
; after this slot has been assigned to a different volume. The existing
; process table's u-area ownership bit and physical base are authoritative.
;
; No new registration tables, reference counters or allocated words. Do
; not follow user VM bases: swapped processes also retain their u-area.
; Caller holds the VFS/provider serialization; no sleep or I/O in this scan.
; Preserve AC10..AC13 as required by the KCORE register ABI.
        .globl  proc_high_slot
        .globl  file_mount_busy_v1523
file_mount_busy_v1523:
        push    17,010
        push    17,011
        push    17,012
        push    17,013
        move    010,1                   ; public mount ID 1..63
        skipn   012,proc_table
        jrst    file_mount_busy_no_v1523
        move    013,proc_high_slot      ; exclusive upper slot
        setz    011,                    ; process slot
file_mount_busy_proc_v1523:
        caml    011,013
        jrst    file_mount_busy_no_v1523
        move    2,(012)                 ; meta = uarea base,,flags
        trnn    2,0400000              ; PROC_F_UAREA
        jrst    file_mount_busy_next_v1523
        hlrz    3,2                     ; stable physical u-area
        jumpe   3,file_mount_busy_next_v1523
        move    4,025(3)               ; PROC_FILE_CWD_OFFSET
        jumpe   4,file_mount_busy_fd_setup_v1523
        ldb     5,[POINT 6,4,11]       ; full public mount ID
        camn    5,010
        jrst    file_mount_busy_yes_v1523
file_mount_busy_fd_setup_v1523:
        movei   6,026(3)               ; PROC_FILE_TABLE_OFFSET
        movei   7,020                  ; FILE_NFILE, 16 entries
file_mount_busy_fd_v1523:
        skipn   4,(6)                  ; only occupied FILE entries
        jrst    file_mount_busy_fd_next_v1523
        ldb     5,[POINT 6,4,11]       ; vnode mount, not metadata bits
        camn    5,010
        jrst    file_mount_busy_yes_v1523
file_mount_busy_fd_next_v1523:
        addi    6,2                    ; two-word FILE entry
        sojg    7,file_mount_busy_fd_v1523
file_mount_busy_next_v1523:
        addi    012,3                  ; three-word process descriptor
        aoja    011,file_mount_busy_proc_v1523
file_mount_busy_yes_v1523:
        movei   1,1
        jrst    file_mount_busy_done_v1523
file_mount_busy_no_v1523:
        setz    1,
file_mount_busy_done_v1523:
        pop     17,013
        pop     17,012
        pop     17,011
        pop     17,010
        popj    17,

/* Close selected live descriptors in a stable u-area. Called only after
 * successful EXEC image replacement; absent descriptors are harmless.
 * First provider failure is returned to the irreversible fatal-close path. */
        .globl  file_close_mask_v117
file_close_mask_v117:
        push    17,010
        push    17,011
        move    011,1                  ; validated sixteen-bit mask
        move    010,file_table         ; stable even across provider sleep
        jumpe   011,file_close_mask_ok_v117
file_close_mask_loop_v117:
        trnn    011,1
        jrst    file_close_mask_next_v117
        skipn   (010)
        jrst    file_close_mask_next_v117
        move    1,010
        pushj   17,file_close_entry_v865
        jumpn   1,file_close_mask_done_v117
file_close_mask_next_v117:
        addi    010,2
        lsh     011,-1
        jumpn   011,file_close_mask_loop_v117
file_close_mask_ok_v117:
        setz    1,
file_close_mask_done_v117:
        pop     17,011
        pop     17,010
        popj    17,

; int file_close_all(void): zero if all entries closed, -1 if any failed.
        .globl  file_close_all
file_close_all:
        move    1,file_table
        ; Close a specific stable u-area descriptor table. A provider may
        ; sleep; never substitute its pointer into the current process's
        ; global file_table while another process can be scheduled.
        .globl  file_close_all_at_v865
file_close_all_at_v865:
        push    17,010
        push    17,011
        push    17,012
        push    17,[0]                 ; v888 first failed FD/provider result
        movei   010,020                ; FILE_NFILE
        move    011,1
        setz    012,                    ; remember any failed close
file_close_all_loop:
        skipn   (011)
        jrst    file_close_all_next
        move    1,011                  ; explicit descriptor entry
        pushj   17,file_close_entry_v865
        jumpe   1,file_close_all_next
        jumpn   012,file_close_all_failed_v888
        ; Preserve the FIRST actual provider error, not a guess based
        ; on surviving descriptors. LH: 040|FD, RH: signed return.
        movei   4,020
        sub     4,010
        hrl     4,4                    ; keep FD in LH before RH error
        tlo     4,040
        hrr     4,1
        movem   4,(17)
file_close_all_failed_v888:
        seto    012,                    ; keep failed entry for later retry
file_close_all_next:
        addi    011,2
        sojg    010,file_close_all_loop
        ; On the private fatal-close continuation only, retain an
        ; error witness in otherwise-unused u-area word 067. It is
        ; overwritten by the separate post-VM finalizer marker later.
        move    4,-042(011)            ; FDCTL at FILE table -2 words
        trnn    4,04                   ; PROC_FATAL_CLOSE_BIT
        jrst    file_close_all_no_witness_v888
        move    4,(17)
        movem   4,1(011)               ; FILE table+041 = u-area 067
file_close_all_no_witness_v888:
        pop     17,4
        move    1,012                   ; report failure after closing others
        pop     17,012
        pop     17,011
        pop     17,010
        popj    17,

; Shared bulk-word I/O validation.  AC5 carries the requested FILE_META bit
; in LH; READ uses the sign bit, which also selects the read device dispatch.
; The common frame/result path removes duplicated descriptor validation without
; adding a subroutine call to ordinary bulk I/O.
; int file_read_words(int fd, kword_t *buf, unsigned int nwords)
        .globl  file_read_words
file_read_words:
        movsi   5,400000                ; FILE_META_READ; negative selects read
        jrst    file_words_save_args_v376

; int file_write_words(int fd, const kword_t *buf, unsigned int nwords)
        .globl  file_write_words
file_write_words:
        movsi   5,200000                ; FILE_META_WRITE
file_words_save_args_v376:
        push    17,010
        push    17,011
        setz    011,
        push    17,2                    ; buf
        push    17,3                    ; nwords
file_words_common:
        pushj   17,file_find
        jumpe   1,file_words_fail
        skipn   -1(17)                  ; buf
        jrst    file_words_fail
        move    4,(1)
        tlnn    4,100000
        jrst    file_words_notdir
        tlnn    4,000030               ; only state=0 is a directory
        jrst    file_words_fail
file_words_notdir:
        tdnn    4,5                     ; requested READ/WRITE permission
        jrst    file_words_fail
        ; Explicit record mode is admitted only on a writable regular
        ; D6FS O_APPEND descriptor; no fallback to another provider.
        skipge  5
        jrst    file_words_lock_v172
        move    0,(17)
        tlne    0,2
        jrst    file_record_check_v172
file_words_lock_v172:
        move    010,1
        pushj   17,file_cursor_lock_v142
        move    011,1
        jumpe   011,file_words_fail
        move    1,010
        pushj   17,file_node_from_fd
        ; All bulk-I/O paths share the same arguments, including provider
        ; fallbacks: AC0 vnode, AC1 buffer, AC2 count.
        move    0,1
        move    1,-1(17)
        move    2,(17)
        jumpl   5,file_read_words_dispatch
        tlne    2,2
        jrst    file_words_provider_common_v377

        camn    0,[020002000003]        ; PTP0
        jrst    file_write_words_ptp
        camn    0,[020002000005]        ; CP0
        jrst    file_write_words_cp
        camn    0,[020002000022]        ; LPT0
        jrst    file_write_words_lpt
        camn    0,[020002000010]        ; DPY0 native display program
        jrst    file_write_words_dpy
        camn    0,[020002000012]        ; WCNSLS raw device-0420 operations
        jrst    file_write_words_wcnsls
        camn    0,[020002000000]        ; CTY0 controlling-TTY proxy
        jrst    file_write_words_tty
file_words_provider_common_v377:
        move    3,1
        move    4,2
        move    1,0
        move    2,(011)
        jumpl   5,file_words_provider_read_v377
        ; D6FS provider serializes the entire write.  Offset -1 asks that
        ; provider to resolve EOF under its lock, not at OPEN time.
        move    5,(010)
        tlnn    5,100000               ; DIR bit reused for regular APPEND
        jrst    file_write_regular_pos
        tlnn    5,000030               ; directories cannot append
        jrst    file_write_regular_pos
        ldb     5,[POINT 6,1,5]
        cain    5,6                     ; D6FS provider
        jrst    file_write_append_provider
        caie    5,4                     ; MEMFS provider
        jrst    file_write_regular_pos
file_write_append_provider:
        seto    2,
file_write_regular_pos:
        pushj   17,vfs_write_words
        jrst    file_words_append_result
file_write_words_tty:
tty_write_s6rec_call:
        pushj   17,kret_neg1
        jrst    file_words_result
file_write_words_ptp:
ptp_write_words_call:
        pushj   17,kret_neg1
        jrst    file_words_result
file_write_words_cp:
cp_write_words_call:
        pushj   17,kret_neg1
        jrst    file_words_result
file_write_words_lpt:
lpt_write_s6rec_call:
        pushj   17,kret_neg1
        jrst    file_words_result
file_write_words_dpy:
dpy_write_words_call:
        pushj   17,kret_neg1
        jrst    file_words_result
file_write_words_wcnsls:
wcnsls_write_words_call:
        pushj   17,kret_neg1
        jrst    file_words_result

file_read_words_dispatch:
        camn    0,[020002000002]        ; PTR0
        jrst    file_read_words_ptr
        camn    0,[020002000004]        ; CR0
        jrst    file_read_words_cr
        camn    0,[020002000000]        ; CTY0 controlling-TTY proxy
        jrst    file_read_words_tty
        camn    0,[020002000012]        ; WCNSLS raw DATAI samples
        jrst    file_read_words_wcnsls
        jrst    file_words_provider_common_v377
file_words_provider_read_v377:
        pushj   17,vfs_read_words
        jrst    file_words_result
file_read_words_tty:
tty_read_s6rec_call:
        pushj   17,kret_neg1
        jrst    file_words_result
file_read_words_ptr:
ptr_read_words_call:
        pushj   17,kret_neg1
        jrst    file_words_result
file_read_words_cr:
cr_read_words_call:
        pushj   17,kret_neg1
        jrst    file_words_result
file_read_words_wcnsls:
wcnsls_read_words_call:
        pushj   17,kret_neg1

file_words_append_result:
        jumple  1,file_words_done
        ; Append descriptors need an updated seek position after a D6FS
        ; provider-side EOF reservation.  Do not advance the stale offset
        ; captured at OPEN.  The provider has already completed its write.
        move    4,(010)
        tlnn    4,100000               ; FILE_META_APPEND or directory
        jrst    file_words_advance
        tlnn    4,000030               ; only regular append qualifies
        jrst    file_words_advance
        ; The packed DIR/APPEND bit overlaps the on-vnode provider field;
        ; decode only after removing all descriptor metadata bits.
        move    5,4
        tlz     5,700070
        ldb     5,[POINT 6,5,5]
        cain    5,6                     ; D6FS
        jrst    file_words_append_provider
        caie    5,4                     ; MEMFS
        jrst    file_words_advance
file_words_append_provider:
        push    17,1                    ; preserve transferred word count
        add     17,kconst_7_7
        move    1,010
        pushj   17,file_node_from_fd
        movei   2,-6(17)
        pushj   17,vfs_stat
        jumpn   1,file_words_append_stat_done
        move    2,-3(17)               ; current st.size_words
        movem   2,(011)
file_words_append_stat_done:
        sub     17,kconst_7_7
        pop     17,1
        jrst    file_words_done
file_words_advance:
file_words_result:
        jumple  1,file_words_done
        addm    1,(011)
file_words_done:
        pushj   17,file_cursor_unlock_v142
        sub     17,kconst_2_2
        pop     17,011
        pop     17,010
        popj    17,
file_words_fail:
        seto    1,
        jrst    file_words_done

file_record_check_v172:
        hlrz    0,(17)
        caie    0,2
        jrst    file_words_fail
        hrrz    0,(17)
        jumpe   0,file_words_fail
        caile   0,037
        jrst    file_words_fail
        tlnn    4,100000
        jrst    file_words_fail
        tlnn    4,000030
        jrst    file_words_fail
        move    0,4
        tlz     0,700070
        ldb     0,[POINT 6,0,5]
        caie    0,6
        jrst    file_words_fail
        jrst    file_words_lock_v172

; Patched by TTY MINIT when the logical-terminal MRES is installed.
lpt_putchar_jump:
        jrst    kret_neg1

; int file_readdir(int fd, struct vfs_dirent *ent)
        .globl  file_readdir
file_readdir:
        push    17,010
        push    17,2                    ; ent
        pushj   17,file_find
        jumpe   1,file_readdir_fail
        skipn   (17)                    ; ent
        jrst    file_readdir_fail
        move    4,(1)
        tlnn    4,100000                ; FILE_META_DIR
        jrst    file_readdir_fail
        tlne    4,000030                ; regular O_APPEND is not directory
        jrst    file_readdir_fail
        move    010,1
        move    1,010
        pushj   17,file_node_from_fd
        move    2,1(010)
        move    3,(17)
        pushj   17,vfs_readdir
        jumple  1,file_readdir_done
        aos     1(010)
file_readdir_done:
        sub     17,kconst_1_1
        pop     17,010
        popj    17,
file_readdir_fail:
        seto    1,
        jrst    file_readdir_done

; int file_component(const kword_t *path, unsigned int *posp,
;     struct vfs_name *name)
;
; Packed paths and VFS names both use six 6-bit SIXBIT characters per word.
; Build byte pointers once and copy the component directly instead of
; repeatedly dividing, shifting, decoding to ASCII, and re-encoding.
        .globl  file_component
file_component:
        jumpe   1,kret_neg1
        jumpe   2,kret_neg1
        jumpe   3,kret_neg1
        move    4,(1)           ; total path characters
        move    5,(2)           ; current character position
        caml    5,4             ; pos >= n
        jrst    file_component_empty

; Build a SIXBIT byte pointer to path[pos].  DIVI leaves quotient in AC6
; and remainder in AC7.  At most five bytes precede the requested position.
        move    7,5
        setz    6,
        divi    6,6
        addi    6,1(1)         ; path data starts at path[1]
        hll     6,[POINT 6,0]    ; retain path address, install SIXBIT pointer LH
        move    0,7
file_component_seek:
        jumpe   0,file_component_skip
        ildb    7,6             ; discard bytes before path[pos]
        sojg    0,file_component_seek

; Skip leading separators.  SIXBIT '/' is 017.
file_component_skip:
        ildb    7,6
        caie    7,017
        jrst    file_component_start
        addi    5,1
        caml    5,4
        jrst    file_component_empty
        jrst    file_component_skip

file_component_start:
; Clear the five-word vfs_name and make an output SIXBIT byte pointer.
        setzm   (3)
        movei   0,1(3)
        hrli    0,(3)
        blt     0,4(3)
        movei   1,1(3)
        hll     1,[POINT 6,0]  ; install SIXBIT pointer LH
        movei   0,0             ; component character count

file_component_copy:
        cain    0,030           ; maximum is 24 characters
        jrst    kret_neg1
        idpb    7,1
        addi    0,1
        addi    5,1
        caml    5,4
        jrst    file_component_done
        ildb    7,6
        caie    7,017
        jrst    file_component_copy

; Consume the separator run before returning.  This leaves *posp at the
; next component (or n), so the C walker never needs a separate path-char
; decoder merely to skip '/'.
file_component_trailing:
        addi    5,1
        caml    5,4
        jrst    file_component_done
        ildb    7,6
        cain    7,017
        jrst    file_component_trailing

file_component_done:
        movem   0,(3)
        movem   5,(2)
        jrst    kret_one
file_component_empty:
        movem   5,(2)
        jrst    kret_zero

; int file_getcwd(kword_t *buf, unsigned int nwords)
;
; Construct cwd paths directly as packed SIXBIT.
        .globl  file_getcwd
file_getcwd:
        move    5,file_table
        move    4,-1(5)
        jumpn   4,file_getcwd_have_node
        move    4,vfs_namespace_root
file_getcwd_have_node:
        jrst    file_getpath_common

; int file_getpath(vnode_t node, kword_t *buf, unsigned int nwords)
;
; Shared vnode-to-absolute-path formatter.  GETCWD selects the process cwd
; above; mount/status callers may supply another namespace vnode without
; keeping a second resident mount-name table.
        .globl  file_getpath
file_getpath:
        move    4,1                    ; vnode
        move    1,2                    ; output buffer
        move    2,3                    ; output words
file_getpath_common:
        jumpe   1,kret_neg1
        jumpe   4,kret_neg1
        jumpl   2,file_getpath_nwords_ok ; unsigned value with bit 35 set
        caige   2,2
        jrst    kret_neg1
file_getpath_nwords_ok:
        ldb     5,[POINT 6,4,5]
        caige   5,2
        jrst    kret_neg1
        caile   5,7                    ; provider 7 is TSFS
        jrst    kret_neg1

; The 0121-word local area is one parent vnode followed by sixteen five-word
; vfs_name records.  AC15 is reused as output count after the upward walk.
        add     17,[0127,,0127]
        movei   0,-0126(17)
        hrli    0,010
        blt     0,-0121(17)
        move    010,4                    ; current node
        move    011,1                    ; output buffer
        move    012,2                    ; output words

        move    015,vfs_namespace_root

; Clear the complete supplied output record, preserving existing semantics.
        move    4,012
        move    5,011
file_getcwd_clear:
        setzm   (5)
        addi    5,1
        sojg    4,file_getcwd_clear

; Walk to the selected root, saving component names leaf-first.
        movei   013,0                    ; depth
file_getcwd_up:
        camn    010,015
        jrst    file_getcwd_up_done
        cail    013,020                  ; depth >= 16
        jrst    file_getcwd_local_fail
        move    4,013
        imuli   4,5                     ; depth * 5
        movei   5,-0120(17)             ; parts[0]
        add     4,5
        move    1,010                   ; current vnode
        movei   2,(17)                   ; parent vnode
        move    3,4                      ; saved component name
        pushj   17,vfs_parent_name
        jumpn   1,file_getcwd_local_fail
        move    010,(17)
        aoja    013,file_getcwd_up

file_getcwd_up_done:
; Capacity is the number of SIXBIT characters in buf[1..nwords-1].
        move    5,012
        subi    5,1
        imuli   5,6
        jumpe   5,file_getcwd_local_fail
        move    6,[POINT 6,0]
        movei   4,1(011)
        hrr     6,4
        movei   015,0                    ; output character count

; Every cwd starts with '/'.
        movei   4,017
        idpb    4,6
        addi    015,1

file_getcwd_components:
        jumpe   013,file_getcwd_store_len
        subi    013,1
        move    4,013
        imuli   4,5
        movei   7,-0120(17)
        add     7,4                     ; AC7 -> component name
        move    3,(7)                   ; component chars

; Check room for the entire component and its separator before writing either.
        move    4,015
        caie    015,1
        addi    4,1
file_getcwd_no_sep_need:
        add     4,3
        camle   4,5
        jrst    file_getcwd_local_fail
        cain    015,1
        jrst    file_getcwd_copy_name
        movei   4,017
        idpb    4,6
        addi    015,1

file_getcwd_copy_name:
        move    1,[POINT 6,0]
        movei   4,1(7)
        hrr     1,4
        jumpe   3,file_getcwd_components
file_getcwd_copy_loop:
        ildb    4,1
        idpb    4,6
        addi    015,1
        sojg    3,file_getcwd_copy_loop
        jrst    file_getcwd_components

file_getcwd_store_len:
        movem   015,(011)
        movei   1,0
        jrst    file_getcwd_return
file_getcwd_local_fail:
        seto    1,
file_getcwd_return:
        movei   0,010
        hrli    0,-0126(17)
        blt     0,015
        sub     17,[0127,,0127]
        popj    17,


; Parent mutation permission: write plus search (mask 3).
file_parent_write_access_v367:
        movei   2,3
        jrst    file_check_access

; int file_symlink(const kword_t *target, const kword_t *linkpath)
; TARGET is one counted packed-SIXBIT path record.
        .globl  vfs_symlink
        .globl  file_check_access
        .globl  file_symlink
file_symlink:
        jumpe   1,kret_neg1
        jumpe   2,kret_neg1
        move    3,(1)
        cail    3,1
        cail    3,0147                 ; FILE_PATH_MAX_CHARS + 1
        jrst    kret_neg1
        push    17,1                   ; target
        add     17,kconst_6_6
        move    1,2                    ; linkpath
        movei   2,-5(17)              ; dir
        movei   3,-4(17)              ; leaf
        pushj   17,file_parent_path
        jumpn   1,file_symlink_fail
        move    1,-5(17)
        pushj   17,file_parent_write_access_v367
        jumpn   1,file_symlink_fail
        move    1,-5(17)
        movei   2,-4(17)
        move    3,-6(17)               ; counted target
        movei   4,-5(17)              ; output vnode
        pushj   17,vfs_symlink
file_symlink_done:
        sub     17,kconst_6_6
        pop     17,2
        popj    17,
file_symlink_fail:
        seto    1,
        jrst    file_symlink_done

; int file_rename(const kword_t *oldpath, const kword_t *newpath)
; Save newpath below two parent-vnode/name records.
        .globl  vfs_rename
        .globl  file_rename
file_rename:
        push    17,2
        add     17,kconst_14_14
        movei   2,-013(17)             ; olddir
        movei   3,-012(17)             ; oldname
        pushj   17,file_parent_path
        jumpn   1,file_rename_fail
        move    1,-013(17)
        pushj   17,file_parent_write_access_v367
        jumpn   1,file_rename_fail
        move    1,-014(17)             ; saved newpath
        movei   2,-5(17)               ; newdir
        movei   3,-4(17)               ; newname
        pushj   17,file_parent_path
        jumpn   1,file_rename_fail
        move    1,-5(17)
        pushj   17,file_parent_write_access_v367
        jumpn   1,file_rename_fail
        move    1,-013(17)
        movei   2,-012(17)
        move    3,-5(17)
        movei   4,-4(17)
        pushj   17,vfs_rename
file_rename_done:
        sub     17,kconst_14_14
        pop     17,2
        popj    17,
file_rename_fail:
        seto    1,
        jrst    file_rename_done

; int file_chdir(const kword_t *path)
; Eight locals hold one vnode followed by a seven-word vfs_stat.
        .globl  file_chdir
file_chdir:
        add     17,kconst_10_10
        movei   2,-7(17)
        pushj   17,file_lookup_path
        jumpn   1,file_chdir_fail
        move    1,-7(17)
        movei   2,-6(17)
        pushj   17,vfs_stat
        jumpn   1,file_chdir_fail
        move    3,-6(17)
        caie    3,1                    ; VFS_TYPE_DIR
        jrst    file_chdir_fail
        ; Reuse the STAT record already validated above.  Calling
        ; file_check_access here would stat the same vnode twice.
        movei   1,-6(17)
        movei   2,1
        pushj   17,file_access_stat
        jumpn   1,file_chdir_fail
        move    1,-7(17)
        ; v1562: a sleeping STAT/lookup may have completed after final
        ; DTFS unmount quiescence began. Never publish a new cwd then.
        pushj   17,vfs_dtfs_owner_admit_v1562
        jumpn   1,file_chdir_fail
        move    1,-7(17)
        move    2,file_table
        movem   1,-1(2)
        setz    1,
file_chdir_done:
        sub     17,kconst_10_10
        popj    17,
file_chdir_fail:
        seto    1,
        jrst    file_chdir_done

; int file_mkdir(const kword_t *path, unsigned int mode)
; int file_mkfifo(const kword_t *path, unsigned int mode)
; Both operations share path splitting and stack layout; AC10 retains the
; selected VFS creator across file_parent_path().
        .globl  vfs_mkdir
        .globl  vfs_mkfifo
        .globl  file_mkdir
        .globl  file_mkfifo
file_mkdir:
        push    17,010
        movei   010,vfs_mkdir
        jrst    file_make_node
file_mkfifo:
        push    17,010
        movei   010,vfs_mkfifo
file_make_node:
        push    17,2
        add     17,kconst_6_6
        movei   2,-5(17)
        movei   3,-4(17)
        pushj   17,file_parent_path
        jumpn   1,file_make_node_fail
        move    1,-5(17)
        pushj   17,file_parent_write_access_v367
        jumpn   1,file_make_node_fail
        move    3,-6(17)
        move    1,-5(17)
        movei   2,-4(17)
        movei   4,-5(17)
        pushj   17,(010)
file_make_node_done:
        sub     17,kconst_6_6
        pop     17,2
        pop     17,010
        popj    17,
file_make_node_fail:
        seto    1,
        jrst    file_make_node_done

; int file_unlink(const kword_t *path)
; int file_rmdir(const kword_t *path)
; Both operations share permission, lookup and provider removal.  UNLINK rejects
; directories; RMDIR accepts only directories.  D6FS/provider removal already
; enforces directory emptiness.
        .globl  file_unlink
        .globl  file_rmdir
file_unlink:
        setz    2,
        jrst    file_remove
file_rmdir:
        movei   2,1
file_remove:
        push    17,2                    ; want directory
        add     17,kconst_7_7               ; dir + leaf + target vnode
        movei   2,-6(17)
        movei   3,-5(17)
        pushj   17,file_parent_path
        jumpn   1,file_remove_fail
        move    1,-6(17)
        pushj   17,file_parent_write_access_v367
        jumpn   1,file_remove_fail
        move    1,-6(17)
        movei   2,-5(17)
        movei   3,(17)
        pushj   17,vfs_lookup
        jumpn   1,file_remove_fail
        add     17,kconst_7_7               ; seven-word stat scratch
        move    1,-7(17)                ; target vnode
        movei   2,-6(17)
        pushj   17,vfs_stat
        jumpn   1,file_remove_stat_fail
        move    3,-6(17)                ; st.type
        move    4,-016(17)              ; want directory
        ; Normalize STAT type to boolean directory state and compare with
        ; the requested UNLINK/RMDIR class without separate branch trees.
        caie    3,1                    ; VFS_TYPE_DIR
        setz    3,
        came    3,4
        jrst    file_remove_stat_fail
file_remove_type_ok:
        sub     17,kconst_7_7
        move    1,(17)                  ; target vnode
        pushj   17,proc_swap_backing_busy
        jumpn   1,file_remove_busy
        move    1,-6(17)
        movei   2,-5(17)
        pushj   17,vfs_unlink
        jumpn   1,file_remove_done
        skipe   -7(17)                  ; saved want-directory flag
        jrst    file_remove_ok
        move    1,(17)                  ; removed target vnode
        pushj   17,pipe_fifo_detach
file_remove_ok:
        setz    1,
file_remove_done:
        sub     17,kconst_7_7
        sub     17,kconst_1_1
        popj    17,
file_remove_busy:
        seto    1,
        jrst    file_remove_done
file_remove_stat_fail:
        sub     17,kconst_7_7
file_remove_fail:
        seto    1,
        jrst    file_remove_done

 ; int file_truncate(const kword_t *path, kword_t words)
; One saved word-count argument plus one vnode local.
        .globl  vfs_truncate
        .globl  file_truncate
file_truncate:
        push    17,2
        add     17,kconst_1_1
        movei   2,(17)
        pushj   17,file_lookup_path
        jumpn   1,file_path_onearg_fail
        move    1,(17)
        movei   2,2
        pushj   17,file_check_access
        jumpn   1,file_path_onearg_fail
        move    2,-1(17)
        move    1,(17)
        pushj   17,vfs_truncate
file_truncate_done:
        jrst    file_path_onearg_done

; int file_stat_path(const kword_t *path, struct vfs_stat *st)
; One saved argument plus one vnode local.
        .globl  file_lookup_path
        .globl  vfs_stat
        .globl  file_stat_path
file_stat_path:
        push    17,2
        add     17,kconst_1_1
        movei   2,(17)
        pushj   17,file_lookup_path
        jumpn   1,file_stat_path_fail
        move    1,(17)
        move    2,-1(17)
        pushj   17,vfs_stat
file_stat_path_done:
        jrst    file_path_onearg_done
file_stat_path_fail:
file_path_onearg_fail:
        seto    1,
file_path_onearg_done:
        sub     17,kconst_1_1
        pop     17,2
        popj    17,

; struct file *file_find(int fd)
; File descriptors 0..15 map directly onto the 16 FILE records.
        .globl  file_find
file_find:
        jumpl   1,kret_zero
        caile   1,017
        jrst    kret_zero
        lsh     1,1
        add     1,file_table
        skipn   (1)
        jrst    kret_zero
        popj    17,

; int file_new_fd(vnode_t node, unsigned int flags, int isdir)
; Pack READ/WRITE/DIR and regular/lock state into six spare vnode bits.
; Preserve all six mount bits directly; reject unsupported provider/kind.
; CREATE/TRUNC are OPEN-only.  APPEND is retained later in file_open_append
; using the DIR bit when the descriptor has nonzero regular-file state.
        .globl  file_new_fd
        .globl  vfs_dtfs_owner_admit_v1562
file_new_fd:
        tlne    1,700070               ; provider and local-kind high bits
        jrst    file_new_fd_fail
        trne    2,1
        tlo     1,400000               ; FILE_META_READ
        trne    2,2
        tlo     1,200000               ; FILE_META_WRITE
        jumpe   3,file_new_fd_nodir
        tlo     1,100000               ; FILE_META_DIR
file_new_fd_nodir:
        move    4,file_table
        movei   5,0                    ; descriptor index
        movei   6,020                  ; FILE_NFILE = 16
file_new_fd_scan:
        skipn   (4)
        jrst    file_new_fd_store
        addi    4,2
        addi    5,1
        sojg    6,file_new_fd_scan
file_new_fd_fail:
        jrst    kret_neg1
file_new_fd_store:
; All six mount bits are retained in the descriptor itself.
        ; Refuse an exclusive DTFS seal or retired mount before creating
        ; any FILE owner. The guard strips the packed FD metadata bits.
        push    17,1
        pushj   17,vfs_dtfs_owner_admit_v1562
        jumpn   1,file_new_fd_admit_bad_v1562
        pop     17,1
        movem   1,(4)
        setzm   1(4)
        move    1,5
        popj    17,
file_new_fd_admit_bad_v1562:
        pop     17,1
        jrst    file_new_fd_fail

; kword_t file_seek(int fd, kword_t offset, unsigned int whence)
; Seekable regular files carry a full 36-bit word offset inline or in
; an explicitly shared cursor. SET/CUR need no provider call; END
; obtains the current file size through stat.  Negative resulting offsets are
; rejected.  Return the new word offset, or -1.
        .globl  file_seek
file_seek:
        push    17,010
        push    17,011
        setz    011,
        push    17,2
        push    17,3
        pushj   17,file_find
        jumpe   1,file_seek_fail
        move    4,(1)
        tlnn    4,030
        jrst    file_seek_fail
        move    010,1
        pushj   17,file_cursor_lock_v142
        move    011,1
        jumpe   011,file_seek_fail
        move    5,(17)
        jumpe   5,file_seek_set
        caie    5,1
        jrst    file_seek_end_check
        move    2,-1(17)
        add     2,(011)
        jrst    file_seek_store
file_seek_set:
        move    2,-1(17)
        jrst    file_seek_store
file_seek_end_check:
        caie    5,2
        jrst    file_seek_fail
        add     17,kconst_7_7
        move    1,010
        pushj   17,file_node_from_fd
        movei   2,-6(17)
        pushj   17,vfs_stat
        jumpn   1,file_seek_end_fail
        move    2,-010(17)
        add     2,-3(17)
        sub     17,kconst_7_7
file_seek_store:
        jumpl   2,file_seek_fail
        movem   2,(011)
        move    1,2
        jrst    file_seek_done
file_seek_end_fail:
        sub     17,kconst_7_7
file_seek_fail:
        seto    1,
file_seek_done:
        pushj   17,file_cursor_unlock_v142
        sub     17,kconst_2_2
        pop     17,011
        pop     17,010
        popj    17,

; V144 explicit shared-cursor candidate. Ordinary FILE ABI unchanged.
; Shared regular-file cursor: [offset36, reference count, unlocked event].
; A spare descriptor LH bit (040) selects this representation. The old
; two-word descriptor and canonical vnode stay intact. Ordinary FILEs
; need no allocation. MM_DYNAMIC owner 015 is reserved by this candidate.
        .text
        .globl  file_share_cursor_v142
        .globl  file_cursor_lock_v142
        .globl  file_cursor_unlock_v142
        .globl  file_cursor_drop_v142
        .globl  file_commit_refs_v142
        .globl  mm_alloc
        .globl  mm_free
        .globl  proc_wait_event_intr
        .globl  proc_wakeup_event
        .globl  pipe_add_refs
; AC1 = validated stable descriptor entry. Returns 0 on success.
; Promotion is a separate transaction: no target is closed first.
file_share_cursor_v142:
        move    2,(1)
        tlnn    2,030
        jrst    kret_zero              ; positionless/nonregular: no-op
        tlne    2,040
        jrst    kret_zero              ; already promoted
        push    17,010
        move    010,1
        push    17,[0]
        movei   5,(17)
        push    17,5
        movei   1,3
        movei   2,3
        movei   3,015
        setz    4,
        pushj   17,mm_alloc
        sub     17,kconst_1_1
        jumpn   1,fscr_promote_done
        move    2,(17)
        move    3,1(010)
        movem   3,(2)
        movei   3,1
        movem   3,1(2)
        setom   2(2)
        movem   2,1(010)
        movsi   3,040
        iorm    3,(010)
fscr_promote_done:
        sub     17,kconst_1_1
        pop     17,010
        popj    17,
; AC1=descriptor entry; return offset address, zero on interruption.
; Preserve AC5, the bulk READ/WRITE selector, across scheduler wait.
; No sleeping with provider lock already held. No pointer to user VM.
file_cursor_lock_v142:
        move    2,(1)
        tlne    2,040
        jrst    fscr_lock_shared
        addi    1,1
        popj    17,
fscr_lock_shared:
        push    17,010
        push    17,5
        move    010,1(1)
fscr_lock_retry:
        skipn   2(010)
        jrst    fscr_lock_wait
        setzm   2(010)
        move    1,010
        jrst    fscr_lock_done
fscr_lock_wait:
        movei   1,2(010)
        pushj   17,proc_wait_event_intr
        jumpe   1,fscr_lock_retry
        setz    1,
fscr_lock_done:
        pop     17,5
        pop     17,010
        popj    17,
; AC10 descriptor, AC11 offset pointer, AC1 return value. Preserve result.
file_cursor_unlock_v142:
        jumpe   011,fscr_unlock_done
        move    2,(010)
        tlnn    2,040
        popj    17,
        push    17,1
        movei   1,2(011)
        setom   (1)
        pushj   17,proc_wakeup_event
        pop     17,1
fscr_unlock_done:
        popj    17,
; AC1 descriptor; ordinary close has already synced. Nonfinal close
; cannot free the object even if another descriptor owns its lock.
; Final free refusal leaves reference and descriptor unchanged.
file_cursor_drop_v142:
        move    2,(1)
        tlnn    2,040
        jrst    kret_zero
        move    1,1(1)
        move    2,1(1)
        jumple  2,kret_neg1
        caie    2,1
        jrst    fscr_drop_nonfinal
        skipe   2(1)
        jrst    fscr_drop_last
        jrst    kret_neg1              ; impossible active last owner
fscr_drop_last:
        movei   2,3
        movei   3,015
        jrst    mm_free
fscr_drop_nonfinal:
        sos     1(1)
        jrst    kret_zero
; Child table is provisional until ALL maps validate. Publish shared
; refs only at the existing pipe-reference commit boundary.
file_commit_refs_v142:
        move    2,1
        movei   3,020
fscr_commit_loop:
        move    4,(2)
        tlnn    4,040
        jrst    fscr_commit_next
        move    4,1(2)
        aos     1(4)
fscr_commit_next:
        addi    2,2
        sojg    3,fscr_commit_loop
        jrst    pipe_add_refs
