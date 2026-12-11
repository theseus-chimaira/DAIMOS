; monitorfs_dispatch_v14.s -- staged VFS-to-MonitorFS MRES entrypoints.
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
        .globl  mfs_parent_v20261210_16
        .globl  mfs_parent_name_v20261210_16

; These labels are also the writable jump words patched by MINIT.
        .globl  mfsdev_lookup_entry_v16
mfsdev_lookup_entry_v16:
mfsdev_lookup:
        jrst    kret_neg1
        .globl  mfsdev_readdir_entry_v16
mfsdev_readdir_entry_v16:
mfsdev_readdir:
        jrst    kret_neg1
        .globl  mfsdev_stat_entry_v16
mfsdev_stat_entry_v16:
mfsdev_stat:
        jrst    kret_neg1
        .globl  mfsdev_readchar_entry_v16
mfsdev_readchar_entry_v16:
mfsdev_readchar:
        jrst    kret_neg1
        .globl  mfsproc_lookup_entry_v16
mfsproc_lookup_entry_v16:
mfsproc_lookup:
        jrst    kret_neg1
        .globl  mfsproc_readdir_entry_v16
mfsproc_readdir_entry_v16:
mfsproc_readdir:
        jrst    kret_neg1
        .globl  mfsproc_stat_entry_v16
mfsproc_stat_entry_v16:
mfsproc_stat:
        jrst    kret_neg1
        .globl  mfsproc_read_words_entry_v16
mfsproc_read_words_entry_v16:
mfsproc_read_words:
        jrst    kret_neg1
        .globl  mfs_parent_entry_v20261210_16
mfs_parent_entry_v20261210_16:
mfs_parent_v20261210_16:
        jrst    kret_neg1
        .globl  mfs_parent_name_entry_v20261210_16
mfs_parent_name_entry_v20261210_16:
mfs_parent_name_v20261210_16:
        jrst    kret_neg1
        .globl  mfs_lookup_overlay_v20261210_16
        .globl  mfs_lookup_overlay_entry_v20261210_16
mfs_lookup_overlay_entry_v20261210_16:
mfs_lookup_overlay_v20261210_16:
        jrst    kret_neg1
        .globl  mfs_readdir_overlay_v20261210_16
        .globl  mfs_readdir_overlay_entry_v20261210_16
mfs_readdir_overlay_entry_v20261210_16:
mfs_readdir_overlay_v20261210_16:
        jrst    kret_neg1
        .globl  proc_control_getteardown_v886
        .globl  mfs_teardown_entry_v20261210_24
mfs_teardown_entry_v20261210_24:
proc_control_getteardown_v886:
        jrst    kret_neg1
