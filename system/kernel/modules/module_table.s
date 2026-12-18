/**
 * @file module_table.s
 * @brief Link-ordered table of built-in KINIT MINIT/MRES module pairs.
 *
 * KINIT walks __minit_table_begin..__minit_table_end in order. The left half of
 * each word is the transient MINIT entry and the right half is its relocatable
 * resident MRES package, or zero for boot-only setup. Ordering encodes service
 * dependencies: console/clock and raw storage precede filesystem consumers,
 * while MonitorFS registration runs after resident services are published.
 *
 * DTC, MTC, and DSK use tiny entry stubs to select one shared Type-136 storage
 * MINIT implementation without duplicating probe/install logic.
 */
        .text
        .globl cty_minit
        .globl clk_minit
        .globl pclkclock_minit
        .globl softclock_minit
.if KINIT_FULL
        .globl ptr_minit
        .globl ptp_minit
        .globl lpt_minit
        .globl cr_minit
        .globl cp_minit
.endif
.if KINIT_DCS_ENABLED
        .globl dcs_minit
.endif
.if KINIT_GE_ENABLED
        .ifndef DAIMOS_KA10
        .globl ge_minit
        .endif
.endif
.if KINIT_FULL
        .globl dpy_minit
.endif
        .globl tty_minit
.if KINIT_FULL
        .globl wcnsls_minit
        .globl ocnsls_minit
.endif
.if KINIT_TAPE_BOOT
        .globl dtc_minit
        .globl mtc_minit
.endif
        .globl dsk_minit
.if KINIT_DRM_ENABLED
        .globl drm236_minit
.endif
.if KINIT_FULL
        .globl logstore_minit
.endif
        .globl root_select_minit
.if KINIT_FULL
        .globl auxstore_minit
.endif
        .globl storage_minit
.if KINIT_FULL
        .globl slv_minit
        .globl memfs_minit
.endif
.if KINIT_TAPE_BOOT
        .globl dtfs_minit
.endif
.if BLOCKSET_FS_ENABLED
        .globl blockset_minit
.endif
.if KINIT_BADMAP
        .globl badmap_minit
.endif
.if D6FS_FS_ENABLED
        .globl d6fs_minit
.endif
        .globl mfsdev_minit
        .globl monitorfs_mres_package
        .globl mfsdev_install_minit
        .globl proc_swap_minit
.if DAIMOS_SWAPLESS_ONLY
.else
        .globl proc_swap_mres_package
.endif
        .globl cty_mres_package
        .globl clk_mres_package
        .globl pclk_mres_package
        .globl softclock_mres_package
.if KINIT_FULL
        .globl ptr_mres_package
        .globl ptp_mres_package
        .globl cr_mres_package
        .globl cp_mres_package
.endif
.if KINIT_DCS_ENABLED
        .globl dcs_mres_package
.endif
.if KINIT_GE_ENABLED
        .ifndef DAIMOS_KA10
        .globl ge_mres_package
        .endif
.endif
.if KINIT_FULL
        .globl dpy_mres_package
.endif
        .globl tty_mres_package
.if KINIT_FULL
        .globl wcnsls_mres_package
        .globl ocnsls_mres_package
.endif
.if KINIT_TAPE_BOOT
        .globl tape_mres_package
.endif
        .globl dsk_mres_package
.if KINIT_DRM_ENABLED
        .globl drm236_mres_package
.endif
.if KINIT_FULL
        .globl logstore_mres_package
        .globl slv_mres_package
        .globl memfs_mres_package
.endif
.if KINIT_TAPE_BOOT
        .globl dtfs_mres_package
.endif
.if BLOCKSET_FS_ENABLED
        .globl blockset_mres_package
.endif
.if KINIT_BADMAP
        .globl badmap_mres_package
.endif
.if D6FS_FS_ENABLED
        .globl d6fs_mres_package
.endif
        .globl __kinit_image_start
        .globl __minit_table_begin
        .globl __minit_table_end
        .globl dtc_minit
        .globl mtc_minit
        .globl dsk_minit

; Start of the linked KINIT image, including the disposable MINIT table.
__kinit_image_start:

; First boot table word: MINIT address in LH, MRES package address (or zero) in RH.
__minit_table_begin:
        .word cty_minit,,cty_mres_package
        .word clk_minit,,clk_mres_package
        .word pclkclock_minit,,pclk_mres_package
        .word softclock_minit,,softclock_mres_package
        .word mfsdev_install_minit,,monitorfs_mres_package
.if KINIT_FULL
        .word ptr_minit,,ptr_mres_package
        .word ptp_minit,,ptp_mres_package
        .word lpt_minit,,lpt_mres_package
        .word cr_minit,,cr_mres_package
        .word cp_minit,,cp_mres_package
.endif
.if KINIT_DCS_ENABLED
        .word dcs_minit,,dcs_mres_package
.endif
.if KINIT_GE_ENABLED
        .ifndef DAIMOS_KA10
        .word ge_minit,,ge_mres_package
        .endif
.endif
.if KINIT_FULL
        .word dpy_minit,,dpy_mres_package
.endif
        .word tty_minit,,tty_mres_package
.if KINIT_FULL
        .word wcnsls_minit,,wcnsls_mres_package
        .word ocnsls_minit,,ocnsls_mres_package
.endif
.if KINIT_TAPE_BOOT
        .word dtc_minit,,tape_mres_package
        .word mtc_minit,,tape_mres_package
.endif
        .word dsk_minit,,dsk_mres_package
.if KINIT_DRM_ENABLED
        .word drm236_minit,,drm236_mres_package
.endif
        ; Select the *actual* physical root before choosing the one
        ; memory-management MRES. ROOT=auto may select DTC even with
        ; DSK/DRM hardware present for auxiliary storage.
        .word root_select_minit,,0
        ; SWAP/PURE selection now sees the chosen root and validated
        ; AUXSTORE capacity. The unselected MRES is never installed.
.if DAIMOS_SWAPLESS_ONLY
        ; Exactly one candidate: PURE is installed directly by KINIT.
        ; Never create a relocation/reference to DISK SWAP MRES.
        .word proc_swap_minit,,0
.else
        .word proc_swap_minit,,proc_swap_mres_package
.endif
.if KINIT_FULL
        .word auxstore_minit,,0
.endif
.if BLOCKSET_FS_ENABLED
        .word blockset_minit,,blockset_mres_package
.endif
.if KINIT_FULL
        .word logstore_minit,,logstore_mres_package
.endif
.if KINIT_BADMAP
        .word badmap_minit,,badmap_mres_package
.endif
.if KINIT_FULL
        .word memfs_minit,,memfs_mres_package
.endif
.if KINIT_TAPE_BOOT
        .word dtfs_minit,,dtfs_mres_package
.endif
.if KINIT_FULL
        .word slv_minit,,slv_mres_package
.endif
.if D6FS_FS_ENABLED
        .word d6fs_minit,,d6fs_mres_package
.endif
        .word mfsdev_minit,,0
; Exclusive end of the packed MINIT table copied before its source storage is reclaimed.
__minit_table_end:
