; monitorfs_dispatch.s -- staged VFS-to-MonitorFS MRES entrypoints.
;
; Linked into KCORE as ABI jump slots only; the complete MonitorFS runtime
; and swapped-process metadata reader reside in the always-loaded MRES.
; MINIT patches each one-word JRST to its relocated implementation address.
; The package must remain pinned for as long as MonitorFS is reachable.
;
; Every entry has the same register/stack calling convention as the old
; resident routine. Before installation, every entry safely fails.

        .text
        .globl  kret_neg1

        .globl  mfsdev_lookup
        .globl  mfsdev_readdir
        .globl  mfsdev_stat
        .globl  mfsdev_readchar
        .globl  mfsproc_lookup
        .globl  mfsproc_readdir
        .globl  mfsproc_stat
        .globl  mfsproc_read_words
        .globl  mfs_parent
        .globl  mfs_parent_name

; These labels are also the writable jump words patched by MINIT.
        .globl  mfsdev_lookup_entry
mfsdev_lookup_entry:
mfsdev_lookup:
        jrst    kret_neg1
        .globl  mfsdev_readdir_entry
; Patched MonitorFS device directory enumeration entry; fails until
; installed.
mfsdev_readdir_entry:
mfsdev_readdir:
        jrst    kret_neg1
        .globl  mfsdev_stat_entry
; Patched MonitorFS device metadata entry; fails until installed.
mfsdev_stat_entry:
mfsdev_stat:
        jrst    kret_neg1
        .globl  mfsdev_readchar_entry
; Patched MonitorFS device character input entry; fails until installed.
mfsdev_readchar_entry:
mfsdev_readchar:
        jrst    kret_neg1
        .globl  mfsproc_lookup_entry
; Patched MonitorFS process namespace lookup entry; fails until installed.
mfsproc_lookup_entry:
mfsproc_lookup:
        jrst    kret_neg1
        .globl  mfsproc_readdir_entry
; Patched MonitorFS process directory enumeration entry; fails until
; installed.
mfsproc_readdir_entry:
mfsproc_readdir:
        jrst    kret_neg1
        .globl  mfsproc_stat_entry
; Patched MonitorFS process metadata entry; fails until installed.
mfsproc_stat_entry:
mfsproc_stat:
        jrst    kret_neg1
        .globl  mfsproc_read_words_entry
; Patched MonitorFS process data read entry; fails until installed.
mfsproc_read_words_entry:
mfsproc_read_words:
        jrst    kret_neg1
        .globl  mfs_parent_entry
; Patched MonitorFS parent vnode lookup entry; fails until installed.
mfs_parent_entry:
mfs_parent:
        jrst    kret_neg1
        .globl  mfs_parent_name_entry
; Patched MonitorFS parent and component-name lookup entry; fails until
; installed.
mfs_parent_name_entry:
mfs_parent_name:
        jrst    kret_neg1
        .globl  mfs_lookup_overlay
        .globl  mfs_lookup_overlay_entry
; Patched MonitorFS namespace overlay lookup entry; fails until installed.
mfs_lookup_overlay_entry:
mfs_lookup_overlay:
        jrst    kret_neg1
        .globl  mfs_readdir_overlay
        .globl  mfs_readdir_overlay_entry
; Patched MonitorFS namespace overlay enumeration entry; fails until
; installed.
mfs_readdir_overlay_entry:
mfs_readdir_overlay:
        jrst    kret_neg1
        .globl  proc_control_getteardown
        .globl  mfs_teardown_entry
; Patched process teardown information service; fails until installed.
mfs_teardown_entry:
proc_control_getteardown:
        jrst    kret_neg1
