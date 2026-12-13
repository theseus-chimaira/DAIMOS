.PHONY: force-minit-config
PROJECT_ROOT != cd ../../.. && pwd
KCC_REPO ?= $(PROJECT_ROOT)/../kcc
KERNEL_DIR = $(PROJECT_ROOT)/system/kernel
# The PDP-6 image keeps its exact historical generated object names/order.
# PDP-6 and KA10 use the common contiguous-core image builder.
include $(KERNEL_DIR)/arch/pdp6_source_map_v1605.mk
PICTURE_DIR ?= $(PROJECT_ROOT)/pictures
BUILD_ROOT ?= $(PROJECT_ROOT)/build
BUILD ?= $(BUILD_ROOT)/system/boot/$(DAIMOS_MACHINE)
MACHINE_STAMP = $(BUILD)/.machine-$(DAIMOS_MACHINE)
ifneq ($(filter-out $(MACHINE_STAMP),$(wildcard $(BUILD)/.machine-*)),)
$(error BUILD belongs to another machine; use a separate directory)
endif
ifeq ($(DAIMOS_MACHINE),ka10)
ifeq ($(wildcard $(MACHINE_STAMP)),)
ifneq ($(wildcard $(BUILD)/kcore.dxr $(BUILD)/.kcore-built $(BUILD)/.kinit-built),)
$(error KA10 requires an empty or KA10-marked BUILD directory)
endif
endif
endif
PDP10_PREFIX ?= $(HOME)/cross
WALL_CLOCK_HZ ?= 60
ifneq ($(filter $(WALL_CLOCK_HZ),50 60),$(WALL_CLOCK_HZ))
$(error WALL_CLOCK_HZ must be 50 or 60)
endif
WALL_CLOCK_HZ_STAMP = $(BUILD)/.wall-clock-hz-$(WALL_CLOCK_HZ)
$(WALL_CLOCK_HZ_STAMP):
	@mkdir -p $(BUILD)
	@rm -f $(BUILD)/.wall-clock-hz-50 $(BUILD)/.wall-clock-hz-60
	@rm -f $(KCORE_BUILD)/wall_clock.s
	@touch $@
DAS_REPO ?= $(PROJECT_ROOT)/../das
HOST_TOOLS ?= $(PDP10_PREFIX)/bin

DAS ?= das
DASFLAGS ?= -F
DLINK ?= dlink
P10FOLD ?= p10fold
P10FOLD_DEP != command -v "$(P10FOLD)" 2>/dev/null || echo "$(P10FOLD)"
DXRCONVERT ?= dxrconvert
MKSTREAM ?= mkstream
D6BLOCK_HOST ?= $(BUILD)/d6block-v1464
DXRCHECK ?= dxrcheck
MKDSK ?= mkdsk
MKD6FS ?= mkd6fs
MKAUXSTORE ?= mkauxstore
MKDT ?= mkdt
MKDTFS ?= mkdtfs
MKTSFS ?= $(BUILD)/mktsfs-v1461
TSFSCHECK ?= $(BUILD)/tsfscheck-v1461
HOST_CC ?= cc
MKTAP ?= mktap
WORDS2PT ?= words2pt
S6FILTER ?= s6filter
SIXMD_CHECK ?= sixmd-check
S6TEXT ?= s6text
CSIX ?= csix
LOGSTORE ?= logstore
SIMH_PDP6 ?= pdp6
ROOT ?= $(if $(filter ka10,$(DAIMOS_MACHINE)),tape,auto)
ROOTSET ?= 1
# A dedicated TSFS root never mounts D6FS, even if DSK/DRM hardware is
# available for auxiliary swap, LOGSTORE, or MEMFS backing.  Auto-root retains
# both filesystem families because the root is selected at boot time.
ifeq ($(ROOT),tape)
D6FS_FS_ENABLED = 0
BLOCKSET_FS_ENABLED = 0
else
D6FS_FS_ENABLED = 1
BLOCKSET_FS_ENABLED = 1
endif
# Disk/drum roots do not load DECtape filesystems.  An auto-root image
# must retain the package because its selected root may be TSFS on DECtape.
ifeq ($(filter $(ROOT),disk drum),)
TAPE_FS_ENABLED = 1
else
TAPE_FS_ENABLED = 0
endif
# Tape boot is a filesystem capability, not a full-profile feature.
KINIT_TAPE_BOOT = $(TAPE_FS_ENABLED)
BOOT ?= auto
BOOT_PROFILE ?= $(if $(filter ka10,$(DAIMOS_MACHINE)),lowmem,full)
DPY_LOGIN ?= 0
ifneq ($(filter $(BOOT_PROFILE),full lowmem),$(BOOT_PROFILE))
$(error unsupported BOOT_PROFILE=$(BOOT_PROFILE); expected full or lowmem)
endif
KINIT_STACK_RESERVE_WORDS ?= 0400
KINIT_DCS_ENABLED ?= 1
KINIT_GE_ENABLED ?= 1
ifneq ($(filter $(KINIT_DCS_ENABLED),0 1),$(KINIT_DCS_ENABLED))
$(error KINIT_DCS_ENABLED must be 0 or 1)
endif
ifneq ($(filter $(KINIT_GE_ENABLED),0 1),$(KINIT_GE_ENABLED))
$(error KINIT_GE_ENABLED must be 0 or 1)
endif
ifeq ($(BOOT_PROFILE),lowmem)
BOOT_CORE_WORDS ?= $(if $(filter ka10,$(DAIMOS_MACHINE)),0200000,0100000)
SIMH_CPU_KWORDS ?= $(if $(filter ka10,$(DAIMOS_MACHINE)),64,32)
KINIT_BADMAP ?= 0
else
BOOT_CORE_WORDS ?= 01000000
SIMH_CPU_KWORDS ?= 256
KINIT_BADMAP ?= 1
endif
# BADMAP remaps D6FS/BLOCKSET sectors, not raw AUXSTORE sectors.  TSFS roots
# use at most one raw DSK/DRM for swap, LOGSTORE and MEMFS backing.
ifeq ($(ROOT),tape)
override KINIT_BADMAP = 0
endif
KINIT_STACK_WATERMARK ?= 0
DAIMOS_PURE_MRES_ENABLED ?= 0
ifneq ($(filter $(DAIMOS_PURE_MRES_ENABLED),0 1),$(DAIMOS_PURE_MRES_ENABLED))
$(error DAIMOS_PURE_MRES_ENABLED must be 0 or 1)
endif
# v1668: explicitly swapless TSFS image, not a general-purpose
# ROOT=auto image. Remove the DISK SWAP package from transient KINIT.
# A validated positive BACKSTORE is a boot error in this profile.
DAIMOS_SWAPLESS_ONLY_V1668 ?= 0
ifneq ($(filter $(DAIMOS_SWAPLESS_ONLY_V1668),0 1),$(DAIMOS_SWAPLESS_ONLY_V1668))
$(error DAIMOS_SWAPLESS_ONLY_V1668 must be 0 or 1)
endif
ifeq ($(DAIMOS_SWAPLESS_ONLY_V1668),1)
ifneq ($(ROOT),tape)
$(error DAIMOS_SWAPLESS_ONLY_V1668 requires ROOT=tape)
endif
ifneq ($(DAIMOS_PURE_MRES_ENABLED),1)
$(error DAIMOS_SWAPLESS_ONLY_V1668 requires DAIMOS_PURE_MRES_ENABLED=1)
endif
endif
# v1667 is a separate test-only PURE MRES linkage experiment.
# MonitorFS runtime is exclusively in its pinned, boot-loaded MRES.
override MONITORFS_MRES_ENABLED := 1
MONITORFS_MODE_STAMP = $(BUILD)/.monitorfs-v17-mode-$(MONITORFS_MRES_ENABLED)
KINIT_TAPE_MODE_STAMP = $(BUILD)/.kinit-tape-v20-mode-$(KINIT_TAPE_BOOT)
# KINIT code generation depends on these command-line options.  Make does not
# automatically invalidate previously generated assembly when only an option
# changes; keep the diagnostic stack geometry and probes synchronized.
KINIT_STACK_MODE_STAMP = $(BUILD)/.kinit-stack-v655-$(KINIT_STACK_RESERVE_WORDS)-$(KINIT_STACK_WATERMARK)
PDP10_GCC ?= $(PDP10_PREFIX)/bin/pdp10-dec-none-gcc
# Match system/kernel/Makefile's GCC defaults. Command-line overrides
# propagate through the recursive kernel build as before.
GCCFLAGS ?= -std=gnu99 -Os -march=pdp6 -mcpu=pdp6
# Switch v1611 PURE MRES on/off without reusing stale KINIT output.
DAIMOS_PURE_ZERO_TAIL_V20261211_7 ?= 0
ifneq ($(filter $(DAIMOS_PURE_ZERO_TAIL_V20261211_7),0 1),$(DAIMOS_PURE_ZERO_TAIL_V20261211_7))
$(error DAIMOS_PURE_ZERO_TAIL_V20261211_7 must be 0 or 1)
endif
ifeq ($(DAIMOS_PURE_ZERO_TAIL_V20261211_7),1)
ifneq ($(DAIMOS_PURE_MRES_ENABLED),1)
$(error zero-tail candidate requires PURE MRES)
endif
PURE_ZERO_EQU_V7 = .equ DAIMOS_PURE_ZERO_TAIL_V20261211_5,1
endif
KINIT_PURE_MODE_STAMP = $(BUILD)/.kinit-pure-raw-v20261210-9-$(DAIMOS_PURE_MRES_ENABLED)-$(DAIMOS_SWAPLESS_ONLY_V1668)-$(DAIMOS_PURE_ZERO_TAIL_V20261211_7)
$(KINIT_PURE_MODE_STAMP): | $(BUILD)
	@rm -f $(BUILD)/.kinit-pure-raw-v20261210-9-*
	@touch $@
PDP10_OBJDUMP ?= pdp10-objdump
PDP10_KCC ?= kcc
# GCC is the default for both PDP-6 profiles; KA10 retains KCC.
COMPILER ?= $(if $(filter ka10,$(DAIMOS_MACHINE)),kcc,gcc)
ifeq ($(filter $(COMPILER),gcc kcc),)
$(error COMPILER must be gcc or kcc)
endif
PDP10_KCC_DEP != command -v "$(PDP10_KCC)" 2>/dev/null || echo "$(PDP10_KCC)"
PDP10_GCC_DEP != command -v "$(PDP10_GCC)" 2>/dev/null || echo "$(PDP10_GCC)"
PDP10_GCC_CC1_DEP != "$(PDP10_GCC)" -print-prog-name=cc1
PDP10_GCC_DEP += $(PDP10_GCC_CC1_DEP)
COMPILER_STAMP = $(BUILD)/.compiler-v326-$(COMPILER)
$(COMPILER_STAMP): | $(BUILD)
	@rm -f "$(BUILD)"/.compiler-v326-*
	@touch "$@"
KCORE_LIBGCC != "$(PDP10_GCC)" $(if $(filter gcc,$(COMPILER)),$(GCCFLAGS),-march=base) -print-libgcc-file-name
ifeq ($(COMPILER),gcc)
PDP10_TARGET_CC_DEP = $(PDP10_GCC_DEP)
else
PDP10_TARGET_CC_DEP = $(PDP10_KCC_DEP)
endif
D6FS_LOGSTORE_BLOCKS ?= 0400
D6FS_SWAP_TAIL_BLOCKS ?= 0400
D6FS_SPARE_BLOCKS ?= 0
DRUM_LOGSTORE_BLOCKS ?= 0400
# 010000 sectors support the 16-child full-profile pressure workload.
# The former 04000 could exhaust backing before its final RUN admission.
DRUM_BACKSTORE_BLOCKS ?= 010000
# 1024 direct-mapped data slots plus eight 0200-word tag blocks.
DRUM_CACHESTORE_BLOCKS ?= 02010
DRUM_AUX_TAIL_BLOCKS != printf '%u' $$(( $(DRUM_LOGSTORE_BLOCKS) + \
	$(DRUM_BACKSTORE_BLOCKS) + $(DRUM_CACHESTORE_BLOCKS) ))
DRUM_D6FS_BLOCKS != printf '%u' $$(( 020000 - 1 - $(DRUM_AUX_TAIL_BLOCKS) ))
PROC_BOOT_USERS ?= 1
PROC_STACK_WATERMARK ?= 0
PROC_STACK_MODE_STAMP = $(BUILD)/.proc-stack-v1999-$(PROC_STACK_WATERMARK)
ifneq ($(PROC_STACK_WATERMARK),0)
ifneq ($(PROC_STACK_WATERMARK),1)
$(error PROC_STACK_WATERMARK must be 0 or 1)
endif
endif
PROC_SWAP_VERIFY_PURE ?= 0
VM_BACKEND ?= pdp6

KINIT_BUILD = $(BUILD)/kinit-asm
KCORE_BUILD = $(BUILD)/kcore-asm
KINIT_STAMP = $(BUILD)/.kinit-built
KCORE_STAMP = $(BUILD)/.kcore-built
KERNEL_INPUTS = $(KERNEL_DIR)/Makefile \
	$(KERNEL_DIR)/arch/ka10_lowcore_v1968.s \
	$(KERNEL_DIR)/arch/pdp6_source_map_v1605.mk \
	$(KERNEL_DIR)/proc/proc_swap_entry_v481.s \
	$(KERNEL_DIR)/storage/backstore_entry_v484.s \
	$(PROJECT_ROOT)/system/stand/pdp6/common/block_decompressor_v1458.inc \
	$(KERNEL_DIR)/boot/kinit.c \
	$(KERNEL_DIR)/boot/kinit.h \
	$(KERNEL_DIR)/boot/kinit_boot.c \
	$(KERNEL_DIR)/boot/kinit_diag.c \
	$(KERNEL_DIR)/$(DAIMOS_CPU_KINIT_IO_SOURCE) \
	$(KERNEL_DIR)/boot/kinit_late.c \
	$(KERNEL_DIR)/$(DAIMOS_CPU_KINIT_LATE_SOURCE) \
	$(KERNEL_DIR)/boot/kinit_late_end.s \
	$(KERNEL_DIR)/boot/root_select.c \
	$(KERNEL_DIR)/boot/root_select.h \
	$(KERNEL_DIR)/core/d6block_v1458.h \
	$(KERNEL_DIR)/core/d6block_vfs_fixed_v1458.s \
	$(KERNEL_DIR)/core/kcore.h \
	$(KERNEL_DIR)/core/kcore_end.s \
	$(KERNEL_DIR)/$(DAIMOS_CPU_PI_SOURCE) \
	$(KERNEL_DIR)/core/kcore_pi.h \
	$(KERNEL_DIR)/$(DAIMOS_CPU_KFMT_SOURCE) \
	$(KERNEL_DIR)/core/ret.s \
	$(KERNEL_DIR)/drivers/card.h \
	$(KERNEL_DIR)/drivers/clk.h \
	$(KERNEL_DIR)/drivers/clk_io.s \
	$(KERNEL_DIR)/drivers/wall_clock.c \
	$(KERNEL_DIR)/drivers/cp_io.s \
	$(KERNEL_DIR)/drivers/cr_io.s \
	$(KERNEL_DIR)/drivers/cty.h \
	$(KERNEL_DIR)/drivers/cty_io.s \
	$(KERNEL_DIR)/drivers/dcs.h \
	$(KERNEL_DIR)/drivers/dcs_io.s \
	$(KERNEL_DIR)/drivers/device_state.s \
	$(KERNEL_DIR)/drivers/dpy.h \
	$(KERNEL_DIR)/drivers/dpy_text_control_pdp6.s \
	$(KERNEL_DIR)/drivers/dpy_text_blocks_pdp6.s \
	$(KERNEL_DIR)/drivers/dpy_io.s \
	$(KERNEL_DIR)/drivers/dsk270.h \
	$(KERNEL_DIR)/drivers/drm236.h \
	$(KERNEL_DIR)/drivers/dsk270.s \
	$(KERNEL_DIR)/drivers/drm236.s \
	$(KERNEL_DIR)/drivers/dsk_io.s \
	$(KERNEL_DIR)/drivers/drm236_io.s \
	$(KERNEL_DIR)/drivers/rm10_io_v1970.s \
	$(KERNEL_DIR)/drivers/ge.h \
	$(KERNEL_DIR)/drivers/ge_io.s \
	$(KERNEL_DIR)/drivers/lpt.h \
	$(KERNEL_DIR)/drivers/lpt_io.s \
	$(KERNEL_DIR)/drivers/ocnsls.h \
	$(KERNEL_DIR)/drivers/ocnsls_io.s \
	$(KERNEL_DIR)/drivers/pt.h \
	$(KERNEL_DIR)/drivers/pclk.h \
	$(KERNEL_DIR)/drivers/ptp_io.s \
	$(KERNEL_DIR)/drivers/ptr_io.s \
	$(KERNEL_DIR)/drivers/slv.h \
	$(KERNEL_DIR)/drivers/slv_io.s \
	$(KERNEL_DIR)/drivers/tape_io.s \
	$(KERNEL_DIR)/drivers/tape_syscall_v20261210_7.s \
	$(KERNEL_DIR)/drivers/tty.h \
	$(KERNEL_DIR)/drivers/tty_io.s \
	$(KERNEL_DIR)/drivers/tty_canon_v20261210_6.s \
	$(KERNEL_DIR)/drivers/wcnsls.h \
	$(KERNEL_DIR)/drivers/wcnsls_io.s \
	$(KERNEL_DIR)/fs/d6fs.h \
	$(KERNEL_DIR)/boot/d6fs_boot.c \
	$(KERNEL_DIR)/boot/d6fs_boot.h \
	$(KERNEL_DIR)/fs/d6fs_runtime.s \
	$(KERNEL_DIR)/fs/d6fs_provider.h \
	$(KERNEL_DIR)/fs/d6fs_provider_mutation.s \
	$(KERNEL_DIR)/boot/d6fs_super_boot.c \
	$(KERNEL_DIR)/fs/d6fs_validate.s \
	$(KERNEL_DIR)/fs/monitorfs.h \
	$(KERNEL_DIR)/fs/dtfs.c \
	$(KERNEL_DIR)/fs/tsfs.c \
	$(KERNEL_DIR)/fs/dtfs.h \
	$(KERNEL_DIR)/fs/dtfs_media.h \
	$(KERNEL_DIR)/fs/dtfs_chain_walk.s \
	$(KERNEL_DIR)/fs/dtfs_runtime.s \
	$(KERNEL_DIR)/fs/dtfs_intent_validate_v1550.s \
	$(KERNEL_DIR)/fs/dtfs_v2_mount_exclusive_v1557.s \
	$(KERNEL_DIR)/fs/dtfs_intent_mount_gate_v1561.s \
	$(KERNEL_DIR)/fs/dtfs_intent_first_write_v1553.s \
	$(KERNEL_DIR)/fs/dtfs_intent_owned_arm_v1552.s \
	$(KERNEL_DIR)/fs/dtfs_intent_arm_v1551.s \
	$(KERNEL_DIR)/fs/dtfs_intent_verify_v1554.s \
	$(KERNEL_DIR)/fs/dtfs_intent_clean_v1566.s \
	$(KERNEL_DIR)/fs/dtfs_intent_mount_seal_v1566.s \
	$(KERNEL_DIR)/fs/tsfs_runtime.s \
	$(KERNEL_DIR)/fs/dtfs_resize.s \
	$(KERNEL_DIR)/fs/file_walk_v20261210_1.s \
	$(KERNEL_DIR)/fs/file.h \
	$(KERNEL_DIR)/fs/file_runtime.s \
	$(KERNEL_DIR)/fs/monitorfs_runtime.s \
	$(KERNEL_DIR)/fs/monitorfs_dispatch_v14.s \
	$(KERNEL_DIR)/fs/fs_mres.h \
	$(KERNEL_DIR)/fs/fs_mres.s \
	$(KERNEL_DIR)/fs/memfs.h \
	$(KERNEL_DIR)/fs/memfs_data_pdp6.s \
	$(KERNEL_DIR)/fs/memfs_snapshot_pdp6.s \
	$(KERNEL_DIR)/fs/memfs_runtime.s \
	$(KERNEL_DIR)/fs/vfs.h \
	$(KERNEL_DIR)/fs/vfs.s \
	$(KERNEL_DIR)/ipc/pipe.h \
	$(KERNEL_DIR)/ipc/pipe.s \
	$(KERNEL_DIR)/mm/mm.h \
	$(KERNEL_DIR)/mm/mm_boot.c \
	$(KERNEL_DIR)/mm/mm_internal.h \
	$(KERNEL_DIR)/mm/mres.h \
	$(KERNEL_DIR)/mm/mres_reloc.h \
	$(KERNEL_DIR)/modules/module.h \
	$(KERNEL_DIR)/modules/module_io.s \
	$(KERNEL_DIR)/modules/module_minit.c \
	$(KERNEL_DIR)/modules/module_runtime.c \
	$(KERNEL_DIR)/modules/module_runtime.h \
	$(KERNEL_DIR)/modules/module_table.s \
	$(KERNEL_DIR)/proc/exec.h \
	$(KERNEL_DIR)/$(DAIMOS_CPU_EXEC_LOW_SOURCE) \
	$(KERNEL_DIR)/proc/exec_load.s \
	$(KERNEL_DIR)/proc/mach_user.h \
	$(KERNEL_DIR)/$(DAIMOS_CPU_TRAP_SOURCE) \
	$(KERNEL_DIR)/proc/proc_resident_v20261210_1.s \
	$(KERNEL_DIR)/proc/proc.h \
	$(KERNEL_DIR)/proc/proc_boot.c \
	$(KERNEL_DIR)/proc/proc_late.c \
	$(KERNEL_DIR)/$(DAIMOS_CPU_PROCESS_SOURCE) \
	$(KERNEL_DIR)/proc/proc_run.s \
	$(KERNEL_DIR)/proc/proc_swap.h \
	$(KERNEL_DIR)/proc/proc_swap_boot.c \
	$(KERNEL_DIR)/proc/proc_swap_resident_v20261210_1.s \
	$(KERNEL_DIR)/$(DAIMOS_VM_SWAP_SOURCE) \
	$(KERNEL_DIR)/$(DAIMOS_VM_BACKING_SOURCE) \
	$(KERNEL_DIR)/$(DAIMOS_VM_PURE_DETACH_SOURCE) \
	$(KERNEL_DIR)/$(DAIMOS_VM_PURE_SERVICE_SOURCE) \
	$(KERNEL_DIR)/$(DAIMOS_VM_PURE_REBASE_SOURCE) \
	$(KERNEL_DIR)/$(DAIMOS_VM_PURE_EXPAND_SOURCE) \
	$(KERNEL_DIR)/$(DAIMOS_VM_PURE_IMAGE_SOURCE) \
	$(KERNEL_DIR)/proc/proc_pure_ram_v1381.c \
	$(KERNEL_DIR)/proc/proc_pure_restore_v1384.c \
	$(KERNEL_DIR)/proc/proc_pure_ram_restore_v1391.c \
	$(KERNEL_DIR)/proc/proc_pure_zero_tail_v20261211_5.h \
	$(KERNEL_DIR)/proc/proc_storage_runtime_v30.s \
	$(KERNEL_DIR)/proc/proc_swap_victim_v20261210_2.s \
	$(KERNEL_DIR)/proc/proc_swap_reload_v20261210_3.s \
	$(KERNEL_DIR)/proc/proc_storage_exchange_v20261210_2.s \
	$(KERNEL_DIR)/proc/proc_pure_attach.c \
	$(KERNEL_DIR)/proc/proc_storage_map_v28.h \
	$(KERNEL_DIR)/proc/syscall.h \
	$(KERNEL_DIR)/$(DAIMOS_CPU_SYSCALL_SOURCE) \
	$(KERNEL_DIR)/proc/vm.h \
	$(KERNEL_DIR)/proc/vm_$(VM_BACKEND).h \
	$(if $(filter pdp6,$(VM_BACKEND)),,$(KERNEL_DIR)/proc/vm_$(VM_BACKEND).c) \
	$(KERNEL_DIR)/proc/vm_$(VM_BACKEND)_swap.c \
	$(KERNEL_DIR)/proc/vm_$(VM_BACKEND).s \
	$(KERNEL_DIR)/proc/syscall_info.s \
	$(KERNEL_DIR)/drivers/pclk.s \
	$(KERNEL_DIR)/storage/blockset.h \
	$(KERNEL_DIR)/storage/blockset_boot.c \
	$(KERNEL_DIR)/storage/blockset_boot.h \
	$(KERNEL_DIR)/storage/blockset_dispatch.s \
	$(KERNEL_DIR)/storage/badmap_dispatch.s \
	$(KERNEL_DIR)/storage/blockset_layout.h \
	$(KERNEL_DIR)/storage/blockset_mres.h \
	$(KERNEL_DIR)/storage/bcache.h \
	$(KERNEL_DIR)/$(DAIMOS_CPU_BCACHE_SOURCE) \
	$(KERNEL_DIR)/storage/bstore.h \
	$(KERNEL_DIR)/storage/backstore.s \
	$(KERNEL_DIR)/storage/backstore_io_v20261210_8.s \
	$(KERNEL_DIR)/storage/auxstore_boot.c \
	$(KERNEL_DIR)/storage/auxstore.h \
	$(KERNEL_DIR)/storage/logstore.c \
	$(KERNEL_DIR)/storage/logstore_boot.c \
	$(KERNEL_DIR)/storage/logstore.h \
	$(KERNEL_DIR)/storage/logstore_drain.c \
	$(KERNEL_DIR)/storage/logstore_mtc_sink.c \
	$(KERNEL_DIR)/storage/storage.h \
	$(KERNEL_DIR)/storage/storage_router.s

KINIT_NAMES = kinit vfs_mount_slab_v4 vfs_mount_capacity_v1 vfs_mount_layout_v3 kinit_diag module_minit kinit_boot root_select d6fs_boot d6fs_super_boot blockset_boot auxstore_boot logstore_boot logstore proc_boot proc_swap_boot kinit_io_pdp6 module_io bootbanner_generated
KINIT_LATE_NAMES = kinit_late_begin_pdp6 proc_late mm_boot kinit_late kinit_late_end
KINIT_ASM = $(KINIT_BUILD)/kinit.s $(KINIT_BUILD)/vfs_mount_slab_v4.s $(KINIT_BUILD)/vfs_mount_capacity_v1.s $(KINIT_BUILD)/vfs_mount_layout_v3.s $(KINIT_BUILD)/kinit_diag.s $(KINIT_BUILD)/module_minit.s $(KINIT_BUILD)/kinit_boot.s $(KINIT_BUILD)/root_select.s $(KINIT_BUILD)/d6fs_boot.s $(KINIT_BUILD)/d6fs_super_boot.s $(KINIT_BUILD)/blockset_boot.s $(KINIT_BUILD)/auxstore_boot.s $(KINIT_BUILD)/logstore_boot.s $(KINIT_BUILD)/proc_boot.s $(KINIT_BUILD)/proc_swap_boot.s $(KINIT_BUILD)/kinit_io_pdp6.s $(KINIT_BUILD)/module_io.s $(KINIT_BUILD)/bootbanner_generated.s
KINIT_LATE_ASM = $(KINIT_BUILD)/kinit_late_begin_pdp6.s $(KINIT_BUILD)/proc_late.s $(KINIT_BUILD)/mm_boot.s $(KINIT_BUILD)/kinit_late.s $(KINIT_BUILD)/kinit_late_end.s
KINIT_OBJS = $(BUILD)/kinit.dobj $(BUILD)/vfs_mount_slab_v4.dobj $(BUILD)/vfs_mount_capacity_v1.dobj $(BUILD)/vfs_mount_layout_v3.dobj $(BUILD)/kinit_diag.dobj $(BUILD)/module_minit.dobj $(BUILD)/kinit_boot.dobj $(BUILD)/root_select.dobj $(BUILD)/tsfs_boot.dobj $(BUILD)/d6fs_boot.dobj $(BUILD)/d6fs_super_boot.dobj $(BUILD)/blockset_boot.dobj $(BUILD)/auxstore_boot.dobj $(BUILD)/logstore_boot.dobj $(BUILD)/logstore.dobj $(BUILD)/proc_boot.dobj $(BUILD)/proc_swap_boot.dobj $(BUILD)/kinit_io_pdp6.dobj $(BUILD)/module_io.dobj $(BUILD)/bootbanner_generated.dobj
KINIT_OBJS += $(BUILD)/pclk.dobj
KINIT_LATE_OBJS = $(BUILD)/kinit_late_begin_pdp6.dobj $(BUILD)/proc_late.dobj $(BUILD)/mm_boot.dobj $(BUILD)/kinit_late.dobj $(BUILD)/kinit_late_end.dobj

KCORE_C_NAMES = exec d6block_v1458 vfs mm proc vm_backend proc_swap file wall_clock
KCORE_FIXED_NAMES = $(KCORE_C_NAMES) backstore ret \
	dsk270 drm236 s6rec vfs fs_mres file_runtime monitorfs_runtime proc_pdp6 proc_run \
	device_state syscall_info pclk \
	syscall_dispatch_pdp6 mach_user_pdp6 vm_backend_pdp6 kcore_pi_pdp6 bcache_pdp6 storage_router kcore_end
KCORE_FIXED_ASM = $(KCORE_BUILD)/d6block_fixed_v1458.s $(KCORE_BUILD)/exec.s $(KCORE_BUILD)/d6block_v1458.s $(KCORE_BUILD)/mm.s $(KCORE_BUILD)/proc.s $(KCORE_BUILD)/backstore.s $(KCORE_BUILD)/vm_backend.s $(KCORE_BUILD)/proc_swap.s $(KCORE_BUILD)/file.s $(KCORE_BUILD)/wall_clock.s $(KCORE_BUILD)/ret.s $(KCORE_BUILD)/dsk270.s $(KCORE_BUILD)/drm236.s $(KCORE_BUILD)/s6rec.s $(KCORE_BUILD)/vfs.s $(KCORE_BUILD)/fs_mres.s $(KCORE_BUILD)/file_runtime.s $(KCORE_BUILD)/pipe.s $(KCORE_BUILD)/monitorfs_runtime.s $(KCORE_BUILD)/proc_pdp6.s $(KCORE_BUILD)/proc_run.s $(KCORE_BUILD)/device_state.s $(KCORE_BUILD)/syscall_info.s $(KCORE_BUILD)/pclk.s $(KCORE_BUILD)/syscall_dispatch_pdp6.s $(KCORE_BUILD)/mach_user_pdp6.s $(KCORE_BUILD)/vm_backend_pdp6.s $(KCORE_BUILD)/kcore_pi_pdp6.s $(KCORE_BUILD)/bcache_pdp6.s $(KCORE_BUILD)/storage_router.s $(KCORE_BUILD)/kcore_end.s
KCORE_FIXED_OBJS = $(BUILD)/d6block_fixed_v1458.dobj $(BUILD)/exec.dobj $(BUILD)/d6block_v1458.dobj $(BUILD)/mm.dobj $(BUILD)/proc.dobj $(BUILD)/backstore.dobj $(BUILD)/vm_backend.dobj $(BUILD)/proc_swap.dobj $(BUILD)/file.dobj $(BUILD)/wall_clock.dobj $(BUILD)/ret.dobj $(BUILD)/dsk270.dobj $(BUILD)/drm236.dobj $(BUILD)/s6rec.dobj $(BUILD)/vfs.dobj $(BUILD)/fs_mres.dobj $(BUILD)/file_runtime.dobj $(BUILD)/pipe.dobj $(BUILD)/monitorfs_runtime.dobj $(BUILD)/proc_pdp6.dobj $(BUILD)/proc_run.dobj $(BUILD)/device_state.dobj $(BUILD)/syscall_info.dobj $(BUILD)/pclk.dobj $(BUILD)/syscall_dispatch_pdp6.dobj $(BUILD)/mach_user_pdp6.dobj $(BUILD)/vm_backend_pdp6.dobj $(BUILD)/kcore_pi_pdp6.dobj $(BUILD)/bcache_pdp6.dobj $(BUILD)/storage_router.dobj $(BUILD)/kcore_end.dobj
KCORE_FIXED_OBJS += $(BUILD)/proc_swap_entry_v481.dobj
KCORE_FIXED_OBJS := $(filter-out $(BUILD)/backstore.dobj,$(KCORE_FIXED_OBJS)) $(BUILD)/backstore_entry_v484.dobj
KCORE_FIXED_OBJS := $(filter-out $(BUILD)/wall_clock.dobj $(BUILD)/pclk.dobj,$(KCORE_FIXED_OBJS)) $(BUILD)/pclk_gateway.dobj
# The boundary marker MUST be the last object: KINIT installs the MM
# descriptor area precisely at __kcore_low_end, after every KCORE BSS word.
KCORE_FIXED_OBJS := $(filter-out $(BUILD)/kcore_end.dobj,$(KCORE_FIXED_OBJS)) $(BUILD)/kcore_end.dobj
MRES_NAMES = cty_io clk_io ptr_io ptp_io lpt_io cr_io cp_io dcs_io ge_io dpy_io \
	dpy_text tty_io wcnsls_io ocnsls_io dsk_io drm236_io tape_io slv_io memfs_runtime \
	dtfs dtfs_runtime tsfs tsfs_runtime blockset_dispatch badmap_dispatch fs_backing d6fs_provider d6fs_validate d6fs_runtime
MRES_ASM = $(KCORE_BUILD)/cty_io.s $(KCORE_BUILD)/clk_io.s $(KCORE_BUILD)/ptr_io.s $(KCORE_BUILD)/ptp_io.s $(KCORE_BUILD)/lpt_io.s $(KCORE_BUILD)/cr_io.s $(KCORE_BUILD)/cp_io.s $(KCORE_BUILD)/dcs_io.s $(KCORE_BUILD)/ge_io.s $(KCORE_BUILD)/dpy_io.s $(KCORE_BUILD)/dpy_text.s $(KCORE_BUILD)/tty_io.s $(KCORE_BUILD)/tty_canon_v20261210_6.s $(KCORE_BUILD)/kfmt_pdp6.s $(KCORE_BUILD)/wcnsls_io.s $(KCORE_BUILD)/ocnsls_io.s $(KCORE_BUILD)/dsk_io.s $(KCORE_BUILD)/drm236_io.s $(KCORE_BUILD)/tape_io.s $(KCORE_BUILD)/tape_syscall_v20261210_7.s $(KCORE_BUILD)/slv_io.s $(KCORE_BUILD)/memfs_data.s $(KCORE_BUILD)/memfs_snapshot.s $(KCORE_BUILD)/memfs_runtime.s $(KCORE_BUILD)/dtfs.s $(KCORE_BUILD)/dtfs_runtime.s $(KCORE_BUILD)/tsfs.s $(KCORE_BUILD)/tsfs_runtime.s $(KCORE_BUILD)/blockset_dispatch.s $(KCORE_BUILD)/badmap_dispatch.s $(KCORE_BUILD)/fs_backing.s $(KCORE_BUILD)/logstore_runtime.s $(KCORE_BUILD)/logstore_syscall_v20261210_7.s $(KCORE_BUILD)/d6fs_provider.s $(KCORE_BUILD)/d6fs_validate.s $(KCORE_BUILD)/d6fs_runtime.s
# v1612 changes only the service policy; retain the accepted v1611
# transaction objects and their standalone native regression coverage.
PURE_MRES_ASM_V1612 = $(KCORE_BUILD)/proc_pure_service_v1612.s \
	$(KCORE_BUILD)/proc_pure_drop_v1611.s \
	$(KCORE_BUILD)/proc_pure_prefix_v1611.s \
	$(KCORE_BUILD)/proc_pure_full_v1611.s
ifeq ($(DAIMOS_PURE_MRES_ENABLED),1)
MRES_ASM += $(PURE_MRES_ASM_V1612)
endif

KCORE_DXR = $(BUILD)/kcore.dxr
KCORE_MAP = $(BUILD)/kcore.map
# 060/061 are KA10 unassigned-instruction trap words.
KCORE_BASE = 062
# One-word candidate selection requires the qualified V35 host P10FOLD.
# Production V35 P10FOLD is required; set 2 for an older folder.
KCORE_FOLD_MIN_V20261211_35 ?= 1
KCORE_FOLD_MODE_V20261211_35 = $(BUILD)/.kcore-fold-v20261211-35-$(KCORE_FOLD_MIN_V20261211_35)
KCORE_FOLD_PLAN = $(BUILD)/kcore.fold
GE_MRES_FOLD_PLAN = $(BUILD)/ge-mres.fold
TTY_MRES_FOLD_PLAN = $(BUILD)/tty-mres.fold
# All current fixed objects are handwritten assembler. Use the existing
# relocation-safe zero-cost folding pass over the actual link inputs.
# The absolute low-core decoder must keep its fixed geometry.
KCORE_FOLD_OBJS = $(filter-out $(BUILD)/d6block_fixed_v1458.dobj,$(KCORE_FIXED_OBJS))
KCORE_RIM = $(BUILD)/kcore.rim
KCORE_STREAM = $(BUILD)/kcore.stream
KCORE_EMBED_ASM = $(BUILD)/kcore-embed.s
KCORE_EMBED_OBJ = $(BUILD)/kcore-embed.dobj

CTY_MRES_OBJ = $(BUILD)/cty-mres.dobj
CLK_MRES_OBJ = $(BUILD)/clk-mres.dobj
PCLK_MRES_OBJ = $(BUILD)/pclk-mres.dobj
SOFTCLOCK_MRES_OBJ = $(BUILD)/softclock-mres.dobj
PTR_MRES_OBJ = $(BUILD)/ptr-mres.dobj
PTP_MRES_OBJ = $(BUILD)/ptp-mres.dobj
LPT_MRES_OBJ = $(BUILD)/lpt-mres.dobj
CR_MRES_OBJ = $(BUILD)/cr-mres.dobj
CP_MRES_OBJ = $(BUILD)/cp-mres.dobj
DCS_MRES_OBJ = $(BUILD)/dcs-mres.dobj
GE_MRES_OBJ = $(BUILD)/ge-mres.dobj
DPY_MRES_OBJ = $(BUILD)/dpy-mres.dobj
TTY_MRES_OBJ = $(BUILD)/tty-mres.dobj
WCNSLS_MRES_OBJ = $(BUILD)/wcnsls-mres.dobj
OCNSLS_MRES_OBJ = $(BUILD)/ocnsls-mres.dobj
DSK_MRES_OBJ = $(BUILD)/dsk-mres.dobj
DRM_MRES_OBJ = $(BUILD)/drm-mres.dobj
TAPE_MRES_OBJ = $(BUILD)/tape-mres.dobj
SLV_MRES_OBJ = $(BUILD)/slv-mres.dobj
MEMFS_MRES_OBJ = $(BUILD)/memfs-mres.dobj
DTFS_MRES_OBJ = $(BUILD)/dtfs-mres.dobj
DTFS_MRES_FOLD_PLAN = $(BUILD)/dtfs-mres.fold
D6FS_MRES_FOLD_PLAN = $(BUILD)/d6fs-mres.fold
BLOCKSET_MRES_OBJ = $(BUILD)/blockset-mres.dobj
BADMAP_MRES_OBJ = $(BUILD)/badmap-mres.dobj
LOGSTORE_MRES_OBJ = $(BUILD)/logstore-mres.dobj
D6FS_MRES_OBJ = $(BUILD)/d6fs-mres.dobj
MONITORFS_MRES_OBJ = $(BUILD)/monitorfs-mres.dobj
SWAP_MRES_OBJ_V481 = $(BUILD)/swapv481-mres.dobj
SWAP_MRES_INPUT_V1668 = $(if $(filter 1,$(DAIMOS_SWAPLESS_ONLY_V1668)),,$(SWAP_MRES_OBJ_V481))
PURE_MRES_OBJ_V1612 = $(BUILD)/purev1612-mres.dobj
PURE_MRES_FOLD_PLAN_V1612 = $(BUILD)/pure-mres-v1612.fold
ifeq ($(BOOT_PROFILE),lowmem)
MRES_PACKAGE_OBJS = $(CTY_MRES_OBJ) $(CLK_MRES_OBJ) $(PCLK_MRES_OBJ) $(SOFTCLOCK_MRES_OBJ) $(MONITORFS_MRES_OBJ) $(DCS_MRES_OBJ) \
	$(GE_MRES_OBJ) $(TTY_MRES_OBJ) $(if $(filter 1,$(KINIT_TAPE_BOOT)),$(TAPE_MRES_OBJ)) $(DSK_MRES_OBJ) $(DRM_MRES_OBJ) $(SWAP_MRES_INPUT_V1668) $(if $(filter 1,$(BLOCKSET_FS_ENABLED)),$(BLOCKSET_MRES_OBJ)) $(if $(filter 1,$(KINIT_TAPE_BOOT)),$(DTFS_MRES_OBJ)) \
	$(if $(filter 1,$(D6FS_FS_ENABLED)),$(D6FS_MRES_OBJ))
KINIT_FULL = 0
else
MRES_PACKAGE_OBJS = $(CTY_MRES_OBJ) $(CLK_MRES_OBJ) $(PCLK_MRES_OBJ) $(SOFTCLOCK_MRES_OBJ) $(MONITORFS_MRES_OBJ) $(PTR_MRES_OBJ) \
	$(PTP_MRES_OBJ) $(LPT_MRES_OBJ) $(CR_MRES_OBJ) $(CP_MRES_OBJ) \
	$(DCS_MRES_OBJ) $(GE_MRES_OBJ) $(DPY_MRES_OBJ) $(TTY_MRES_OBJ) \
	$(WCNSLS_MRES_OBJ) $(OCNSLS_MRES_OBJ) $(TAPE_MRES_OBJ) $(DSK_MRES_OBJ) $(DRM_MRES_OBJ) $(SWAP_MRES_INPUT_V1668) \
	$(if $(filter 1,$(BLOCKSET_FS_ENABLED)),$(BLOCKSET_MRES_OBJ)) $(LOGSTORE_MRES_OBJ) \
	$(if $(filter 1,$(KINIT_BADMAP)),$(BADMAP_MRES_OBJ)) $(MEMFS_MRES_OBJ) $(if $(filter 1,$(TAPE_FS_ENABLED)),$(DTFS_MRES_OBJ)) $(SLV_MRES_OBJ) \
	$(if $(filter 1,$(D6FS_FS_ENABLED)),$(D6FS_MRES_OBJ))
KINIT_FULL = 1
endif
ifeq ($(DAIMOS_PURE_MRES_ENABLED)$(KINIT_TAPE_BOOT),11)
# Both ROOT=tape and ROOT=auto can select a DTC/TSFS root with no
# validated BACKSTORE. KINIT installs PURE only in that case; a
# positively validated BACKSTORE selects the old disk-swap MRES.
# ROOT=disk/drum excludes PURE even if the opt-in flag is supplied.
MRES_PACKAGE_OBJS += $(PURE_MRES_OBJ_V1612)
endif
KINIT_DRM_ENABLED = 1
ifeq ($(DAIMOS_MACHINE),ka10)
# The KA10 DRM package uses native RC10/RM10 instead of Type 167/236.
MRES_PACKAGE_OBJS := $(filter-out $(GE_MRES_OBJ),$(MRES_PACKAGE_OBJS))
endif
ifeq ($(KINIT_DCS_ENABLED),0)
MRES_PACKAGE_OBJS := $(filter-out $(DCS_MRES_OBJ),$(MRES_PACKAGE_OBJS))
endif
ifeq ($(KINIT_GE_ENABLED),0)
MRES_PACKAGE_OBJS := $(filter-out $(GE_MRES_OBJ),$(MRES_PACKAGE_OBJS))
endif

MINIT_TABLE_ASM = $(BUILD)/module-table-runtime.s
MINIT_TABLE_OBJ = $(BUILD)/module-table-runtime.dobj
END_OBJ = $(BUILD)/image-end.dobj
IMAGE_DXR = $(BUILD)/kinit.dxr
IMAGE_MAP = $(BUILD)/kinit.map
IMAGE_RIM = $(BUILD)/kinit.rim
IMAGE_RAW = $(BUILD)/kinit.raw.words
IMAGE_WORDS = $(BUILD)/kinit.words
IMAGE_LOWMEM_WORDS = $(BUILD)/kinit.lowmem.words
IMAGE_COMPRESSED_WORDS = $(BUILD)/kinit.block.words
ifeq ($(BOOT_PROFILE),lowmem)
IMAGE_BOOT_WORDS = $(IMAGE_LOWMEM_WORDS)
else
IMAGE_BOOT_WORDS = $(IMAGE_COMPRESSED_WORDS)
endif

USERLAND_BUILD_ROOT ?= $(BUILD)/userland-build
INIT_DXR = $(USERLAND_BUILD_ROOT)/userland/init.dxr
MOUNTALL_DXR = $(USERLAND_BUILD_ROOT)/userland/mountall.dxr
LOGIN_DXR = $(USERLAND_BUILD_ROOT)/userland/login.dxr
DSH_DXR = $(USERLAND_BUILD_ROOT)/userland/dsh.dxr
# Temporary development override: DSH_IMAGE_LIMIT=037000 for phase one.
# The normal production gate remains 036000 octal words.
DSH_IMAGE_LIMIT ?= 036000
include $(PROJECT_ROOT)/userland/dsh/dsh_features.mk
ifeq ($(DSH_ENABLE_COMPLETION),1)
DSH_COMPLETION_SOURCE = $(PROJECT_ROOT)/userland/dsh/dsh_complete_v44.c \
	$(PROJECT_ROOT)/userland/dsh/dsh_semantic_v193.c \
	$(PROJECT_ROOT)/userland/libhelp/sixmd-desc-v189.c \
	$(PROJECT_ROOT)/userland/libhelp/sixmd-desc-v189.h \
	$(PROJECT_ROOT)/userland/libhelp/sixmd-bundle-v192.c \
	$(PROJECT_ROOT)/userland/libhelp/sixmd-bundle-v192.h
DSH_COMPLETION_INDEX_DEP = $(SYSTEM_COMMAND_INDEX) $(SYSTEM_COMPLETION_DESC_V193)
DSH_COMPLETION_INDEX_ARG = -f "/SYSTEM/MANUAL/COMMANDS:$(SYSTEM_COMMAND_INDEX):444:binwords" \
	-f "/SYSTEM/MANUAL/COMPLETE.V193:$(SYSTEM_COMPLETION_DESC_V193):444:binwords"
endif
DSH_BOOT_FEATURE_STAMP = $(BUILD)/.dsh-features-v7
# Explicit selection until the 32K TSFS runtime has been qualified.
INIT_PROFILE ?= full
INIT_BOOT_FEATURE_STAMP_V4 = $(BUILD)/.init-features-v20261211-4
XARGS_DXR = $(USERLAND_BUILD_ROOT)/userland/xargs.dxr
SED_DXR = $(USERLAND_BUILD_ROOT)/userland/sed.dxr
CONFIGCTL_DXR = $(USERLAND_BUILD_ROOT)/userland/configctl.dxr
MAKE_DXR = $(USERLAND_BUILD_ROOT)/userland/make.dxr
SYSTEM_COMMAND_NAMES = ECHO CAT LS MKDIR RM PWD STAT TOUCH DATE RMDIR CP CHMOD INSTALL \
	CHOWN MKFS.DTFS FSCK.DTFS MOUNT MOUNT.DTFS UNMOUNT MV HEXDUMP PS DEVS \
	MODS MOUNTS FREE MEMSTAT DF TTYOUT HALT CLEAR DPYVIEW KILL
SYSTEM_UTILITY_MISC_NAMES = TRUE FALSE CHECK BASENAME DIRNAME ENV WHICH EXPR BC \
	TEST BRACKET CAL
SYSTEM_UTILITY_TEXT_NAMES = CMP HEAD GREP WC TEE TAIL CUT SORT DD STRINGS
SYSTEM_UTILITY_DOC_NAMES = MAN HELP APROPOS TREE FIND DU
SYSTEM_NATIVE_TOOL_NAMES = TR UNIQ REV OD ASCII2SIX SIX2ASCII DIS DXRINFO BENCH \
	CPUSPEED ARGS SLEEP YES FACTOR PRIME RAND SUM CRC ID TTY SEQ MKFIFO LN
SYSTEM_LIBRARY_COMMAND_NAMES = $(SYSTEM_NATIVE_TOOL_NAMES) $(SYSTEM_COMMAND_NAMES) $(SYSTEM_UTILITY_MISC_NAMES) \
	$(SYSTEM_UTILITY_TEXT_NAMES) $(SYSTEM_UTILITY_DOC_NAMES) LOGD LOGDUMP
SYSTEM_LIBRARY_COMMAND_DXRS = $(addprefix $(USERLAND_BUILD_ROOT)/userland/program/,$(addsuffix .dxr,$(SYSTEM_LIBRARY_COMMAND_NAMES)))
SYSTEM_LIBRARY_COMMAND_BLOCK_DXRS = $(addprefix $(USERLAND_BUILD_ROOT)/userland/program/,$(addsuffix .block.dxr,$(SYSTEM_LIBRARY_COMMAND_NAMES)))
SYSTEM_LIBRARY_COMMAND_ARGS = $(foreach n,$(SYSTEM_LIBRARY_COMMAND_NAMES),-f "/SYSTEM/EXEC/$(n):$(USERLAND_BUILD_ROOT)/userland/program/$(n).block.dxr:555:dxr") \
	-f "/SYSTEM/EXEC/[:$(USERLAND_BUILD_ROOT)/userland/program/BRACKET.block.dxr:555:dxr"
XARGS_BLOCK_DXR = $(USERLAND_BUILD_ROOT)/userland/xargs.block.dxr
SED_BLOCK_DXR = $(USERLAND_BUILD_ROOT)/userland/sed.block.dxr
CONFIGCTL_BLOCK_DXR = $(USERLAND_BUILD_ROOT)/userland/configctl.block.dxr
MAKE_BLOCK_DXR = $(USERLAND_BUILD_ROOT)/userland/make.block.dxr
LOGIN_BLOCK_DXR = $(USERLAND_BUILD_ROOT)/userland/login.block.dxr
DSH_BLOCK_DXR = $(USERLAND_BUILD_ROOT)/userland/dsh.block.dxr
TSFSPROBE_DXR = $(USERLAND_BUILD_ROOT)/userland/tsfsprobe.dxr
DTFSPROBE_DXR = $(USERLAND_BUILD_ROOT)/userland/dtfsprobe.dxr
LOGDRAIN_DXR = $(USERLAND_BUILD_ROOT)/userland/logdrain.dxr
SYSTEM_INIT_DXR ?= $(INIT_DXR)
SYSTEM_MOUNTALL_DXR ?= $(MOUNTALL_DXR)
SYSTEM_LOGIN_DXR ?= $(LOGIN_BLOCK_DXR)
SYSTEM_DSH_DXR ?= $(DSH_BLOCK_DXR)
SYSTEM_XARGS_DXR ?= $(XARGS_BLOCK_DXR)
SYSTEM_SED_DXR ?= $(SED_BLOCK_DXR)
SYSTEM_CONFIGCTL_DXR ?= $(CONFIGCTL_BLOCK_DXR)
SYSTEM_MAKE_DXR ?= $(MAKE_BLOCK_DXR)
SYSTEM_TSFSPROBE_DXR ?= $(TSFSPROBE_DXR)
SYSTEM_DTFSPROBE_DXR ?= $(DTFSPROBE_DXR)
SYSTEM_LOGDRAIN_DXR ?= $(LOGDRAIN_DXR)
DAS_NATIVE_BUILD ?= $(BUILD)/external/das
DAS_NATIVE_DRIVER = $(DAS_NATIVE_BUILD)/das.dxr
DAS_NATIVE_BUNDLE = $(DAS_NATIVE_BUILD)/DOVL02
DAS_MANUAL = $(DAS_REPO)/DAS.SIXMD
DAIMOS_NATIVE_DARC = $(USERLAND_BUILD_ROOT)/userland/darc.dxr
DAIMOS_NATIVE_DLINK = $(USERLAND_BUILD_ROOT)/userland/dlink.dxr
DAIMOS_NATIVE_OBJDUMP = $(USERLAND_BUILD_ROOT)/userland/objdump.dxr
SYSTEM_PASSWD_TEXT ?= $(PROJECT_ROOT)/userland/config/passwd
SYSTEM_SYSTEM_TEXT ?= $(PROJECT_ROOT)/userland/config/system
ifeq ($(BOOT_PROFILE),lowmem)
ifeq ($(DAIMOS_MACHINE),ka10)
SYSTEM_INITTAB_TEXT ?= $(PROJECT_ROOT)/userland/config/inittab.ka10-v1971
else
SYSTEM_INITTAB_TEXT ?= $(PROJECT_ROOT)/userland/config/inittab.lowmem
endif
ifeq ($(TSFS_INPLACE_BOOT),1)
SYSTEM_FSTAB_TEXT ?= $(PROJECT_ROOT)/userland/config/fstab.lowmem.tape-v22
else
SYSTEM_FSTAB_TEXT ?= $(PROJECT_ROOT)/userland/config/fstab.lowmem
endif
else
ifeq ($(DPY_LOGIN),1)
SYSTEM_INITTAB_TEXT ?= $(PROJECT_ROOT)/userland/config/inittab.dpy
else
SYSTEM_INITTAB_TEXT ?= $(PROJECT_ROOT)/userland/config/inittab
endif
ifneq ($(shell test $(SIMH_CPU_KWORDS) -lt 64 && echo small),)
SYSTEM_FSTAB_TEXT ?= $(PROJECT_ROOT)/userland/config/fstab.lowmem
else
SYSTEM_FSTAB_TEXT ?= $(PROJECT_ROOT)/userland/config/fstab
endif
endif
SYSTEM_CONFIG_BUILD = $(BUILD)/config
SYSTEM_INITTAB_S6REC = $(SYSTEM_CONFIG_BUILD)/INITTAB.s6rec
SYSTEM_PASSWD_S6REC = $(SYSTEM_CONFIG_BUILD)/PASSWD.s6rec
SYSTEM_FSTAB_S6REC = $(SYSTEM_CONFIG_BUILD)/FSTAB.s6rec
SYSTEM_SYSTEM_S6REC = $(SYSTEM_CONFIG_BUILD)/SYSTEM.s6rec
SYSTEM_CONFIG_S6REC = $(SYSTEM_INITTAB_S6REC) $(SYSTEM_PASSWD_S6REC) \
	$(SYSTEM_FSTAB_S6REC) $(SYSTEM_SYSTEM_S6REC)
# Optional additional mkd6fs arguments are primarily useful to target tests
# that need to place extra executables/data in an otherwise standard root.
# Keep the default empty so production images are unchanged.
D6FS_EXTRA_ARGS ?=

# Host-side picture staging.  img2dpic emits DAIMOS binary-word files, so the
# media builders can import them directly without target-side conversion.
# Host basenames are folded to uppercase for the SIXBIT filesystem namespace.
# Keep names shell-safe because mkd6fs receives file specifications on argv.
PICTURE_FILES != set -- '$(PICTURE_DIR)'/*; for src do \
	if test -f "$$src"; then printf '%s\n' "$$src"; fi; \
	done
PICTURE_NAME_ERRORS != for src in $(PICTURE_FILES); do \
	leaf=$$(basename "$$src" | tr '[:lower:]' '[:upper:]'); \
	case "$$leaf" in ''|*[!A-Z0-9._+-]*) printf '%s ' "$$src" ;; esac; \
	n=$$(printf '%s' "$$leaf" | wc -c); \
	if test "$$n" -gt 24; then printf '%s ' "$$src"; fi; \
	done
ifneq ($(strip $(PICTURE_NAME_ERRORS)),)
$(error picture filenames must map to <=24 characters from A-Z, 0-9, dot, underscore, plus, or minus: $(PICTURE_NAME_ERRORS))
endif
PICTURE_D6FS_ARGS != for src in $(PICTURE_FILES); do \
	leaf=$$(basename "$$src" | tr '[:lower:]' '[:upper:]'); \
	printf '%s ' "-f /PICTURES/$$leaf:$$src:444:binwords"; \
	done
MANUAL_BUILD = $(BUILD)/manual
SYSTEM_MANUAL_SRCS = $(wildcard $(PROJECT_ROOT)/userland/manual/*.SIXMD) \
	$(DAS_MANUAL) $(DAIMOS_TOOLS_MANUALS)
SYSTEM_MANUAL_NAMES = $(notdir $(SYSTEM_MANUAL_SRCS:.SIXMD=))
SYSTEM_MANUAL_PAGES = $(MANUAL_BUILD)/PAGES.s6rec
SYSTEM_MANUAL_INDEX = $(MANUAL_BUILD)/INDEX.s6rec
SYSTEM_COMMAND_INDEX = $(MANUAL_BUILD)/COMMANDS.s6rec
# Standard-profile advisory completion metadata.
SYSTEM_COMPLETION_DESC_V193 = $(MANUAL_BUILD)/COMPLETE.V193.bin
SYSTEM_MANUALS = $(SYSTEM_MANUAL_PAGES) $(SYSTEM_MANUAL_INDEX) \
	$(DSH_COMPLETION_INDEX_DEP)
SYSTEM_MANUAL_ARGS = -f "/SYSTEM/MANUAL/PAGES:$(SYSTEM_MANUAL_PAGES):444:binwords" \
	-f "/SYSTEM/MANUAL/INDEX:$(SYSTEM_MANUAL_INDEX):444:binwords" \
	$(DSH_COMPLETION_INDEX_ARG)
KCC_SOURCE_BUILD = $(BUILD)/kcc-source-v2
KCC_SOURCE_MAKEFILE = $(PROJECT_ROOT)/userland/optional/kcc/Makefile
KCC_SOURCE_INPUTS = $(wildcard $(KCC_REPO)/*.[chs]) \
	$(wildcard $(KCC_REPO)/runtime/*.[cs]) \
	$(wildcard $(KCC_REPO)/self/include/*.h) \
	$(wildcard $(KCC_REPO)/self/include/sys/*.h) \
	$(KCC_REPO)/Makefile $(KCC_REPO)/daimos.mk
KCC_SOURCE_REL = $(patsubst $(KCC_REPO)/%,%,$(KCC_SOURCE_INPUTS))

KCC_SOURCE_STAMP = $(KCC_SOURCE_BUILD)/.staged
KCC_SOURCE_ARGS = $(foreach n,$(filter-out Makefile daimos.mk,$(KCC_SOURCE_REL)),-f "/OPTION/SOURCE/KCC/$(shell printf '%s' '$(n)' | tr '[:lower:]' '[:upper:]'):$(KCC_SOURCE_BUILD)/$(n):644:binwords") \
	-f "/OPTION/SOURCE/KCC/MAKEFILE:$(KCC_SOURCE_BUILD)/MAKEFILE:644:binwords" \
	-f "/OPTION/SOURCE/KCC/DAIMOS.MK:$(KCC_SOURCE_BUILD)/DAIMOS.MK:644:binwords" \
	$(foreach n,u.h dsys.h syscall.h file.h vfs.h kcore.h storage.h pdp10-sixbit.h,-f "/OPTION/SOURCE/KCC/ABI/$(shell echo $(n) | tr '[:lower:]' '[:upper:]'):$(KCC_SOURCE_BUILD)/ABI/$(n):644:binwords") \
	$(foreach n,CRT0.DOBJ BOOT.DOBJ SYS.DOBJ HELP.DOBJ FP36.DARC LIBC.DARC,-f "/OPTION/SOURCE/KCC/BOOT/$(n):$(KCC_SOURCE_BUILD)/BOOT/$(n):644:binwords")
KCC_BOOT_BUILD ?= $(PDP10_PREFIX)/lib/kcc/bootstrap
KCC_BOOT_DXRS = $(addprefix $(KCC_BOOT_BUILD)/,KCC.dxr KCPP.dxr KPARSE.dxr KGEN.dxr KOPT.dxr)
KCC_BOOT_ARGS = -D /OPTION/BASE/LIBEXEC/KCC:0755 \
	-f "/OPTION/BASE/EXEC/KCC:$(KCC_BOOT_BUILD)/KCC.dxr:555:dxr" \
	$(foreach n,KCPP KPARSE KGEN KOPT,-f "/OPTION/BASE/LIBEXEC/KCC/$(n):$(KCC_BOOT_BUILD)/$(n).dxr:555:dxr")
USERLAND_INPUTS = $(PROJECT_ROOT)/userland/libc/Makefile \
        $(PROJECT_ROOT)/userland/init/inittab-header-v20261211-4.py \
        $(if $(filter minimal,$(INIT_PROFILE)),$(SYSTEM_INITTAB_TEXT)) \
	$(PROJECT_ROOT)/tools/host/dsh-layout-v359.py \
	$(PROJECT_ROOT)/tools/host/p10frame-share-v300.py \
	$(PROJECT_ROOT)/tools/host/p10frame-extend-v301.py \
	$(PROJECT_ROOT)/tools/host/p10stack-policy-v20261212-2.inc \
	$(PROJECT_ROOT)/userland/libc/text_direct_v331.c \
        $(PROJECT_ROOT)/userland/libc/config_s6_v20261211_3.c \
        $(PROJECT_ROOT)/userland/libc/config_s6_v20261211_3.h \
        $(PROJECT_ROOT)/userland/libc/s6_find-v1.s \
        $(PROJECT_ROOT)/userland/libc/s6_slice-v1.s \
        $(PROJECT_ROOT)/userland/libc/s6_uint-v1.s \
        $(PROJECT_ROOT)/userland/libc/uint-s6-v1.s \
	$(PROJECT_ROOT)/userland/dsh/dsh_features.mk \
	$(filter-out %/dsh_complete_v44.c %/dsh_semantic_v193.c,$(wildcard $(PROJECT_ROOT)/userland/dsh/*.[ch])) $(DSH_COMPLETION_SOURCE) \
	$(PROJECT_ROOT)/userland/Makefile \
	$(wildcard $(PROJECT_ROOT)/userland/edcore/*.[ch]) \
	$(wildcard $(PROJECT_ROOT)/userland/edcore/*.inc) \
	$(wildcard $(PROJECT_ROOT)/userland/toolchain/*.[ch]) \
	$(PROJECT_ROOT)/userland/libc/crt0.s \
	$(PROJECT_ROOT)/userland/libc/dsys.h \
	$(PROJECT_ROOT)/userland/libc/memcpy.s \
	$(PROJECT_ROOT)/userland/libc/memmove.s \
	$(PROJECT_ROOT)/userland/libc/syscall.s \
	$(PROJECT_ROOT)/userland/libc/syscall_helpers.s \
	$(PROJECT_ROOT)/userland/libc/put-s6-v1.s \
	$(PROJECT_ROOT)/userland/libc/u.c \
	$(PROJECT_ROOT)/userland/libc/u.h \
	$(PROJECT_ROOT)/userland/libc/text.c \
	$(PROJECT_ROOT)/userland/libc/text.h \
	$(PROJECT_ROOT)/userland/logstore/logdrain.c \
	$(PROJECT_ROOT)/userland/exec/COMMANDS \
	$(PROJECT_ROOT)/userland/exec/cmd.h \
	$(PROJECT_ROOT)/userland/exec/commands.c \
	$(PROJECT_ROOT)/userland/exec/standalone.c \
	$(PROJECT_ROOT)/userland/exec/utility.c \
	$(PROJECT_ROOT)/userland/exec/utility.h \
	$(PROJECT_ROOT)/userland/exec/utility_standalone.c \
	$(PROJECT_ROOT)/userland/exec/native_tools.c \
	$(PROJECT_ROOT)/userland/exec/native_tools.h \
	$(PROJECT_ROOT)/userland/exec/xargs.c \
	$(PROJECT_ROOT)/userland/exec/sed.c \
	$(PROJECT_ROOT)/userland/exec/configctl.c \
	$(PROJECT_ROOT)/userland/exec/make.c \
	$(PROJECT_ROOT)/userland/logstore/logcompat.c \
	$(PROJECT_ROOT)/userland/dsh/dsh.c \
	$(PROJECT_ROOT)/userland/dsh/dsh.h \
	$(PROJECT_ROOT)/userland/dsh/dsh_env.c \
	$(PROJECT_ROOT)/userland/dsh/dsh_exec.c \
	$(PROJECT_ROOT)/userland/dsh/dsh_lex.c \
	$(PROJECT_ROOT)/userland/dsh/dsh_lex.h \
	$(PROJECT_ROOT)/userland/dsh/dsh_postfix_parse_v197.c \
	$(PROJECT_ROOT)/userland/dsh/dsh_parse.h \
	$(PROJECT_ROOT)/userland/dsh/dsh_s6.c \
	$(PROJECT_ROOT)/userland/dsh/dsh_var_pdp6.s \
	$(PROJECT_ROOT)/userland/dsh/dsh_env_encode_pdp6_v65.s \
	$(PROJECT_ROOT)/userland/dsh/dsh_run_append_pdp6_v65.s \
	$(PROJECT_ROOT)/userland/dsh/dsh_argv_pdp6_v87.s \
		$(PROJECT_ROOT)/userland/init/init.c \
	$(PROJECT_ROOT)/userland/login/login.c \
	$(PROJECT_ROOT)/userland/tsfs/tsfs_scan.h \
	$(PROJECT_ROOT)/userland/tsfs/tsfs_scan.c \
	$(PROJECT_ROOT)/userland/tsfs/tsfsprobe.c \
	$(PROJECT_ROOT)/userland/dtfs/dtfs_probe.h \
	$(PROJECT_ROOT)/userland/dtfs/dtfs_probe.c \
	$(PROJECT_ROOT)/userland/dtfs/dtfsprobe.c \
	$(PROJECT_ROOT)/userland/config/inittab \
	$(PROJECT_ROOT)/userland/config/passwd \
	$(PROJECT_ROOT)/userland/config/system \
	$(PROJECT_ROOT)/userland/Makefile \
	$(PROJECT_ROOT)/system/kernel/proc/syscall.h \
	$(PROJECT_ROOT)/system/kernel/fs/dtfs_media.h

ifeq ($(BOOT),auto)
ifeq ($(ROOT),drum)
STAGE1_DEVICE = drm
else ifeq ($(ROOT),tape)
STAGE1_DEVICE = dtc
else
STAGE1_DEVICE = dsk
endif
else
STAGE1_DEVICE = $(BOOT)
endif
ifneq ($(filter $(STAGE1_DEVICE),dsk drm dtc mtc ptr),$(STAGE1_DEVICE))
$(error unsupported BOOT=$(BOOT); expected auto, dsk, drm, dtc, mtc, or ptr)
endif
# Candidate raw DSK boot geometry: the forward KCORE copy may overlap
# its source. Keep all other transports and compressed images unchanged.
KINIT_OVERLAP_BOOT_V20261210_5 ?= 0
KINIT_LINK_BASE_V20261210_5 := 030000
ifeq ($(KINIT_OVERLAP_BOOT_V20261210_5),1)
ifneq ($(DAIMOS_MACHINE):$(BOOT_PROFILE):$(STAGE1_DEVICE):$(ROOT):$(BOOT_CORE_WORDS),pdp6:lowmem:dsk:disk:0100000)
$(error overlapping raw boot requires 32K PDP-6 lowmem DSK disk root)
endif
KINIT_LINK_BASE_V20261210_5 := 016000
else ifneq ($(KINIT_OVERLAP_BOOT_V20261210_5),0)
$(error KINIT_OVERLAP_BOOT_V20261210_5 must be 0 or 1)
endif
KINIT_GEOMETRY_STAMP_V20261210_5 = $(BUILD)/.kinit-geometry-v20261210-5-$(KINIT_LINK_BASE_V20261210_5)
$(KINIT_GEOMETRY_STAMP_V20261210_5): | $(BUILD)
	@rm -f $(BUILD)/.kinit-geometry-v20261210-5-*
	@touch $@

STAGE1_SRC = $(PROJECT_ROOT)/system/stand/pdp6/$(STAGE1_DEVICE)/stage1.s
STAGE1_COMMON = $(PROJECT_ROOT)/system/stand/pdp6/common/block_decompressor_v1458.inc \
	$(PROJECT_ROOT)/system/stand/pdp6/common/stage1-error.inc \
	$(PROJECT_ROOT)/system/stand/pdp6/common/sixbit-fixed.inc
STAGE1_DXR = $(BUILD)/stage1-$(STAGE1_DEVICE).dxr
STAGE1_TAPE = $(BUILD)/stage1-$(STAGE1_DEVICE).pt
DISK_DIR = $(BUILD)/disk
DISK0_IMAGE = $(DISK_DIR)/dsk0.dsk
DISK1_IMAGE = $(DISK_DIR)/dsk1.dsk
DISK2_IMAGE = $(DISK_DIR)/dsk2.dsk
DISK3_IMAGE = $(DISK_DIR)/dsk3.dsk
DISK_IMAGES = $(DISK0_IMAGE) $(DISK1_IMAGE) $(DISK2_IMAGE) $(DISK3_IMAGE)
DISK_IMAGE = $(DISK0_IMAGE)
SIMH_INI = $(BUILD)/boot.ini
SIMH_LOG = $(BUILD)/boot.simh.log
MEDIA_DIR = $(BUILD)/media
DTC0_IMAGE = $(MEDIA_DIR)/dtc0.tap
DTC1_IMAGE = $(MEDIA_DIR)/dtc1.tap
DTC2_IMAGE = $(MEDIA_DIR)/dtc2.tap
DTC3_IMAGE = $(MEDIA_DIR)/$(if $(filter 1,$(TSFS_INPLACE_BOOT)),dtc3-home-v22.tap,dtc3.tap)
TSFS_ROOT_MANIFEST = $(BUILD)/tsfs-root.manifest
TSFS_ROOT_PREFIX = $(MEDIA_DIR)/tsfs-root
TSFS_ROOT_IMAGE = $(TSFS_ROOT_PREFIX)0.dta
TSFS_HOST_SRCS = $(PROJECT_ROOT)/tools/host/tsfs-format.c \
	$(PROJECT_ROOT)/tools/host/tsfs-format.h \
	$(PROJECT_ROOT)/tools/host/d6block-codec-v1452.c \
	$(PROJECT_ROOT)/tools/host/d6block-codec-v1452.h
BLOCK_HOST_SRCS = $(PROJECT_ROOT)/tools/host/d6block-v1452.c \
	$(PROJECT_ROOT)/tools/host/d6block-codec-v1452.c \
	$(PROJECT_ROOT)/tools/host/d6block-codec-v1452.h
$(BUILD)/d6block-v1464: $(BLOCK_HOST_SRCS) | $(BUILD)
	$(HOST_CC) -O2 -std=c99 -Wall -Wextra -Werror -o $@ \
		$(PROJECT_ROOT)/tools/host/d6block-v1452.c \
		$(PROJECT_ROOT)/tools/host/d6block-codec-v1452.c
$(BUILD)/mktsfs-v1461: $(PROJECT_ROOT)/tools/host/mktsfs.c $(TSFS_HOST_SRCS) | $(BUILD)
	$(HOST_CC) -O2 -std=c99 -Wall -Wextra -Werror -o $@ \
		$(PROJECT_ROOT)/tools/host/mktsfs.c \
		$(PROJECT_ROOT)/tools/host/tsfs-format.c \
		$(PROJECT_ROOT)/tools/host/d6block-codec-v1452.c
$(BUILD)/tsfscheck-v1461: $(PROJECT_ROOT)/tools/host/tsfscheck.c $(TSFS_HOST_SRCS) | $(BUILD)
	$(HOST_CC) -O2 -std=c99 -Wall -Wextra -Werror -o $@ \
		$(PROJECT_ROOT)/tools/host/tsfscheck.c \
		$(PROJECT_ROOT)/tools/host/tsfs-format.c \
		$(PROJECT_ROOT)/tools/host/d6block-codec-v1452.c
TSFS_ROOT_MEMBERS ?= $(if $(filter ka10,$(DAIMOS_MACHINE)),3,1)
TSFS_INPLACE_BOOT ?= $(if $(and $(filter ka10,$(DAIMOS_MACHINE)),$(filter tape,$(ROOT))),1,0)
ifeq ($(DAIMOS_MACHINE),ka10)
ifneq ($(BOOT_PROFILE):$(SIMH_CPU_KWORDS):$(BOOT_CORE_WORDS),lowmem:64:0200000)
$(error initial KA10 target requires 64K LOWMEM)
endif
ifeq ($(ROOT),tape)
ifneq ($(STAGE1_DEVICE):$(TSFS_INPLACE_BOOT):$(TSFS_ROOT_MEMBERS),dtc:1:3)
$(error KA10 TSFS requires hybrid DECtape Stage1 and three members)
endif
else ifeq ($(ROOT),disk)
ifneq ($(STAGE1_DEVICE):$(TSFS_INPLACE_BOOT),dsk:0)
$(error KA10 D6FS requires Type 270 Stage1)
endif
else
$(error KA10 currently supports ROOT=tape or ROOT=disk)
endif
ifneq ($(DAIMOS_PURE_MRES_ENABLED)$(DAIMOS_SWAPLESS_ONLY_V1668),00)
$(error optional PURE features not yet qualified on KA10)
endif
endif
ifneq ($(filter $(TSFS_ROOT_MEMBERS),1 2 3),$(TSFS_ROOT_MEMBERS))
$(error TSFS_ROOT_MEMBERS must be 1, 2, or 3 with this DTC boot layout)
endif
ifeq ($(TSFS_INPLACE_BOOT),1)
ifneq ($(ROOT):$(STAGE1_DEVICE):$(BOOT_PROFILE):$(TSFS_ROOT_MEMBERS),tape:dtc:lowmem:3)
$(error TSFS_INPLACE_BOOT=1 currently requires ROOT=tape BOOT=dtc BOOT_PROFILE=lowmem TSFS_ROOT_MEMBERS=3)
endif
endif
TSFS_ROOT_MODE_STAMP = $(BUILD)/.tsfs-root-members-v21-$(TSFS_ROOT_MEMBERS)
TSFS_INPLACE_MODE_STAMP = $(BUILD)/.tsfs-inplace-v22-$(TSFS_INPLACE_BOOT)
MTC0_IMAGE = $(MEDIA_DIR)/mtc0.tap
MTC1_IMAGE = $(MEDIA_DIR)/mtc1.tap
DRUM_DIR = $(BUILD)/drum
DR0_IMAGE = $(DRUM_DIR)/dsk0.dsk
DR1_IMAGE = $(DRUM_DIR)/dsk1.dsk
DR2_IMAGE = $(DRUM_DIR)/dsk2.dsk
DR3_IMAGE = $(DRUM_DIR)/dsk3.dsk
DRUM_IMAGES = $(DR0_IMAGE) $(DR1_IMAGE) $(DR2_IMAGE) $(DR3_IMAGE)
DRUM_EMPTY_WORDS = $(BUILD)/drum-empty.words

ifeq ($(ROOT),tape)
ROOT_MEDIA_DEPS = $(TSFS_ROOT_IMAGE)
else
ROOT_MEDIA_DEPS =
endif
PTP_OUTPUT = $(MEDIA_DIR)/ptp.out
CP_OUTPUT = $(MEDIA_DIR)/cp.out
LPT_OUTPUT = $(MEDIA_DIR)/lpt.out
BOOT_MEDIA_STAMP = $(BUILD)/.boot-media-$(STAGE1_DEVICE)
BOOT_COMMANDS = $(BUILD)/boot-commands-$(STAGE1_DEVICE).simh
PTR_BOOT1_WORDS = $(BUILD)/ptr-boot1.words
PTR_BOOT2_WORDS = $(BUILD)/ptr-boot2.words
PTR_BOOT1 = $(MEDIA_DIR)/ptr-boot1.pt
PTR_BOOT2 = $(MEDIA_DIR)/ptr-boot2.pt
SIMH_DCS0_PORT ?= 1101
SIMH_GE0_PORT ?= 1201
SIMH_PCLK_MODE ?= REALTIME
SIMH_DPY_MODE ?= HEADLESS

.PHONY: image boot permanent-size kcore-32k-gate clean force-simh-config

# Acceptance gate, deliberately separate from the normal optimization link.
# Run with BOOT_PROFILE=lowmem COMPILER=gcc; KCORE map must match that build.
kcore-32k-gate: $(KCORE_MAP)
	@test '$(BOOT_PROFILE)' = lowmem && test '$(COMPILER)' = gcc || \
	    { echo 'kcore-32k-gate requires BOOT_PROFILE=lowmem COMPILER=gcc' >&2; exit 2; }
	@sh ./image/check-kcore-32k-v1.sh $(KCORE_MAP)

force-simh-config:

$(BUILD):
	mkdir -p $@

$(MACHINE_STAMP): | $(BUILD)
	@touch $@

$(MONITORFS_MODE_STAMP): | $(BUILD)
	@rm -f $(BUILD)/.monitorfs-v17-mode-0 $(BUILD)/.monitorfs-v17-mode-1
	@touch $@

$(KINIT_TAPE_MODE_STAMP): | $(BUILD)
	@rm -f $(BUILD)/.kinit-tape-v20-mode-0 $(BUILD)/.kinit-tape-v20-mode-1
	@touch $@

$(PROC_STACK_MODE_STAMP): | $(BUILD)
	@rm -f $(BUILD)/.proc-stack-v1999-*
	@touch $@

$(KINIT_STACK_MODE_STAMP): | $(BUILD)
	@rm -f $(BUILD)/.kinit-stack-v655-*
	@touch $@

$(MEDIA_DIR): | $(BUILD)
	mkdir -p $@

$(KINIT_STAMP): $(MACHINE_STAMP) $(COMPILER_STAMP) $(KERNEL_INPUTS) Makefile $(PDP10_TARGET_CC_DEP) $(MONITORFS_MODE_STAMP) $(KINIT_TAPE_MODE_STAMP) $(KINIT_STACK_MODE_STAMP) $(KINIT_PURE_MODE_STAMP) $(BUILD) $(PROC_STACK_MODE_STAMP)
	$(MAKE) -C $(KERNEL_DIR) kinit COMPILER='$(COMPILER)' BUILD='$(KINIT_BUILD)' PDP10_PREFIX='$(PDP10_PREFIX)' KINIT_STACK_RESERVE_WORDS='$(KINIT_STACK_RESERVE_WORDS)' KINIT_STACK_WATERMARK='$(KINIT_STACK_WATERMARK)' KINIT_BADMAP='$(KINIT_BADMAP)' KINIT_FULL='$(KINIT_FULL)' KINIT_DRM_ENABLED='$(KINIT_DRM_ENABLED)' KINIT_TAPE_BOOT='$(KINIT_TAPE_BOOT)' D6FS_FS_ENABLED='$(D6FS_FS_ENABLED)' DAIMOS_PURE_MRES_ENABLED='$(DAIMOS_PURE_MRES_ENABLED)' DAIMOS_SWAPLESS_ONLY_V1668='$(DAIMOS_SWAPLESS_ONLY_V1668)' BLOCKSET_FS_ENABLED='$(BLOCKSET_FS_ENABLED)' PROC_STACK_WATERMARK='$(PROC_STACK_WATERMARK)' MONITORFS_MRES_ENABLED='$(MONITORFS_MRES_ENABLED)' VM_BACKEND='$(VM_BACKEND)' DAIMOS_MACHINE='$(DAIMOS_MACHINE)'
	touch $@

$(KCORE_STAMP): $(MACHINE_STAMP) $(COMPILER_STAMP) $(KERNEL_INPUTS) $(PDP10_TARGET_CC_DEP) $(MONITORFS_MODE_STAMP) $(WALL_CLOCK_HZ_STAMP) $(KINIT_PURE_MODE_STAMP) $(BUILD) $(PROC_STACK_MODE_STAMP)
	$(MAKE) -C $(KERNEL_DIR) kcore COMPILER='$(COMPILER)' BUILD='$(KCORE_BUILD)' PDP10_PREFIX='$(PDP10_PREFIX)' WALL_CLOCK_HZ='$(WALL_CLOCK_HZ)' KINIT_STACK_WATERMARK='$(KINIT_STACK_WATERMARK)' PROC_BOOT_USERS='$(PROC_BOOT_USERS)' PROC_STACK_WATERMARK='$(PROC_STACK_WATERMARK)' PROC_SWAP_VERIFY_PURE='$(PROC_SWAP_VERIFY_PURE)' DAIMOS_PURE_MRES_ENABLED='$(DAIMOS_PURE_MRES_ENABLED)' DAIMOS_SWAPLESS_ONLY_V1668='$(DAIMOS_SWAPLESS_ONLY_V1668)' KINIT_TAPE_BOOT='$(KINIT_TAPE_BOOT)' VM_BACKEND='$(VM_BACKEND)' DAIMOS_MACHINE='$(DAIMOS_MACHINE)'
	touch $@

$(KINIT_ASM) $(KINIT_LATE_ASM): $(KINIT_STAMP)
	@test -f $@

$(KCORE_FIXED_ASM) $(MRES_ASM): $(KCORE_STAMP)
	@test -f $@

KERNEL_ASM_OBJS = $(BUILD)/kinit.dobj $(BUILD)/vfs_mount_slab_v4.dobj $(BUILD)/vfs_mount_capacity_v1.dobj $(BUILD)/vfs_mount_layout_v3.dobj $(BUILD)/kinit_diag.dobj $(BUILD)/module_minit.dobj $(BUILD)/kinit_boot.dobj $(BUILD)/root_select.dobj $(BUILD)/tsfs_boot.dobj $(BUILD)/d6fs_boot.dobj $(BUILD)/d6fs_super_boot.dobj $(BUILD)/blockset_boot.dobj $(BUILD)/auxstore_boot.dobj $(BUILD)/logstore_boot.dobj $(BUILD)/logstore.dobj $(BUILD)/proc_boot.dobj $(BUILD)/proc_swap_boot.dobj $(BUILD)/kinit_io_pdp6.dobj $(BUILD)/module_io.dobj $(BUILD)/bootbanner_generated.dobj $(BUILD)/kinit_late_begin_pdp6.dobj $(BUILD)/proc_late.dobj $(BUILD)/mm_boot.dobj $(BUILD)/kinit_late.dobj $(BUILD)/kinit_late_end.dobj $(BUILD)/d6block_fixed_v1458.dobj $(BUILD)/exec.dobj $(BUILD)/d6block_v1458.dobj $(BUILD)/mm.dobj $(BUILD)/proc.dobj $(BUILD)/backstore.dobj $(BUILD)/vm_backend.dobj $(BUILD)/proc_swap.dobj $(BUILD)/file.dobj $(BUILD)/wall_clock.dobj $(BUILD)/ret.dobj $(BUILD)/dsk270.dobj $(BUILD)/drm236.dobj $(BUILD)/s6rec.dobj $(BUILD)/vfs.dobj $(BUILD)/fs_mres.dobj $(BUILD)/file_runtime.dobj $(BUILD)/pipe.dobj $(BUILD)/monitorfs_runtime.dobj $(BUILD)/proc_pdp6.dobj $(BUILD)/proc_run.dobj $(BUILD)/device_state.dobj $(BUILD)/syscall_info.dobj $(BUILD)/pclk.dobj $(BUILD)/syscall_dispatch_pdp6.dobj $(BUILD)/mach_user_pdp6.dobj $(BUILD)/vm_backend_pdp6.dobj $(BUILD)/kcore_pi_pdp6.dobj $(BUILD)/bcache_pdp6.dobj $(BUILD)/storage_router.dobj $(BUILD)/kcore_end.dobj $(BUILD)/cty_io.dobj $(BUILD)/clk_io.dobj $(BUILD)/ptr_io.dobj $(BUILD)/ptp_io.dobj $(BUILD)/lpt_io.dobj $(BUILD)/cr_io.dobj $(BUILD)/cp_io.dobj $(BUILD)/dcs_io.dobj $(BUILD)/ge_io.dobj $(BUILD)/dpy_io.dobj $(BUILD)/dpy_text.dobj $(BUILD)/tty_io.dobj $(BUILD)/tty_canon_v20261210_6.dobj $(BUILD)/kfmt_pdp6.dobj $(BUILD)/wcnsls_io.dobj $(BUILD)/ocnsls_io.dobj $(BUILD)/dsk_io.dobj $(BUILD)/drm236_io.dobj $(BUILD)/tape_io.dobj $(BUILD)/tape_syscall_v20261210_7.dobj $(BUILD)/slv_io.dobj $(BUILD)/memfs_data.dobj $(BUILD)/memfs_snapshot.dobj $(BUILD)/memfs_runtime.dobj $(BUILD)/dtfs.dobj $(BUILD)/dtfs_runtime.dobj $(BUILD)/tsfs.dobj $(BUILD)/tsfs_runtime.dobj $(BUILD)/blockset_dispatch.dobj $(BUILD)/badmap_dispatch.dobj $(BUILD)/fs_backing.dobj $(BUILD)/logstore_runtime.dobj $(BUILD)/logstore_syscall_v20261210_7.dobj $(BUILD)/d6fs_provider.dobj $(BUILD)/d6fs_validate.dobj $(BUILD)/d6fs_runtime.dobj
KERNEL_ASM_OBJS += $(BUILD)/proc_swap_entry_v481.dobj $(BUILD)/proc_swap_mres_v481.dobj
KERNEL_ASM_OBJS += $(BUILD)/backstore_entry_v484.dobj $(BUILD)/backstore_mres_v484.dobj
ifeq ($(DAIMOS_PURE_MRES_ENABLED),1)
KERNEL_ASM_OBJS += $(BUILD)/proc_pure_service_v1612.dobj \
	$(BUILD)/proc_pure_drop_v1611.dobj \
	$(BUILD)/proc_pure_prefix_v1611.dobj \
	$(BUILD)/proc_pure_full_v1611.dobj
endif
$(BUILD)/backstore_io_v20261210_8.dobj: $(KERNEL_DIR)/storage/backstore_io_v20261210_8.s | $(BUILD)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(SWAP_MRES_OBJ_V481): $(BUILD)/proc_swap_mres_v481.dobj $(BUILD)/backstore_mres_v484.dobj $(BUILD)/backstore_io_v20261210_8.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/swap-mres-v481.dxr -M $(BUILD)/swap-mres-v481.map \
    -R $@ -N proc_swap_mres_package_v481 -X proc_swap_mres_reclaim_v481 -X proc_swap_mres_service_v481 \
    -X backstore_mres_bitmap_words_v484 -X backstore_mres_init_v484 \
    -X backstore_mres_alloc_v484 -X backstore_mres_free_v484 \
    -X backstore_mres_verify_allocated_v880 -X proc_swap_mres_terminal_v1666 \
    -X backstore_mres_read_v20261210_8 -X backstore_mres_write_v20261210_8 \
    $(BUILD)/proc_swap_mres_v481.dobj $(BUILD)/backstore_mres_v484.dobj $(BUILD)/backstore_io_v20261210_8.dobj

# Assemble RAW PURE terminal ownership exclusively into PURE MRES,
# instead of carrying its process-MM scanner in permanent KCORE.
# Reuse the exact v1609 PDP-6 leaf with the same constant mappings.
$(BUILD)/pure-terminal-v1666.dobj: $(KERNEL_DIR)/$(DAIMOS_VM_PURE_DETACH_SOURCE) $(KINIT_PURE_MODE_STAMP) | $(BUILD)
	{ printf '%s\n' '.equ PROC_SWAP_TEXT_SHIFT,026' \
	  '.equ PROC_SWAP_TEXT_MASK,037777' \
	  '.equ PROC_SWAP_BACKING_OFFSET,0506' \
	  '.equ EXEC_USER_ORIGIN,020' '$(PURE_ZERO_EQU_V7)'; \
	  cat $<; } > $(BUILD)/pure-terminal-v1666.s
	$(DAS) $(DASFLAGS) -C -O $@ $(BUILD)/pure-terminal-v1666.s

$(BUILD)/pure-rebase-v1611.dobj: $(KERNEL_DIR)/$(DAIMOS_VM_PURE_REBASE_SOURCE) | $(BUILD)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(BUILD)/pure-expand-v1611.dobj: $(KERNEL_DIR)/$(DAIMOS_VM_PURE_EXPAND_SOURCE) | $(BUILD)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(BUILD)/pure-image-v1611.dobj: $(KERNEL_DIR)/$(DAIMOS_VM_PURE_IMAGE_SOURCE) | $(BUILD)
	$(DAS) $(DASFLAGS) -C -O $@ $<

PURE_MRES_PARTS_V1612 = $(BUILD)/proc_pure_service_v1612.dobj \
	$(BUILD)/proc_pure_drop_v1611.dobj \
	$(BUILD)/proc_pure_prefix_v1611.dobj \
	$(BUILD)/proc_pure_full_v1611.dobj \
	$(BUILD)/pure-rebase-v1611.dobj \
	$(BUILD)/pure-expand-v1611.dobj \
	$(BUILD)/pure-image-v1611.dobj $(BUILD)/pure-terminal-v1666.dobj

# A KCORE-safe, relocation-verified donor equivalence. The v1611
# source-identical v1381/v1391 helper region saves 49 words without an
# added JRST; keep the minimum run high to avoid fragile hotpath folds.
$(PURE_MRES_FOLD_PLAN_V1612): $(PURE_MRES_PARTS_V1612) $(P10FOLD_DEP) $(KINIT_PURE_MODE_STAMP)
	$(P10FOLD) -m 20 -P $@ $(PURE_MRES_PARTS_V1612) >/dev/null

$(PURE_MRES_OBJ_V1612): $(BUILD)/proc_pure_service_v1612.dobj \
	$(BUILD)/proc_pure_drop_v1611.dobj \
	$(BUILD)/proc_pure_prefix_v1611.dobj \
	$(BUILD)/proc_pure_full_v1611.dobj \
	$(BUILD)/pure-rebase-v1611.dobj $(BUILD)/pure-expand-v1611.dobj \
	$(BUILD)/pure-image-v1611.dobj $(BUILD)/pure-terminal-v1666.dobj $(KCORE_MAP) $(PURE_MRES_FOLD_PLAN_V1612)
	$(DLINK) -b 0 -A $(KCORE_MAP) \
	    --fold-plan $(PURE_MRES_FOLD_PLAN_V1612) \
	    -o $(BUILD)/pure-mres-v1612.dxr \
	    -M $(BUILD)/pure-mres-v1612.map -R $@ \
	    -N proc_pure_mres_package_v1612 \
	    -X proc_pure_mres_reclaim_v1612 \
	    -X proc_pure_mres_service_v1612 \
	    -X pdp6_pure_detach_v1609 \
	    $(BUILD)/proc_pure_service_v1612.dobj \
	    $(BUILD)/proc_pure_drop_v1611.dobj \
	    $(BUILD)/proc_pure_prefix_v1611.dobj \
	    $(BUILD)/proc_pure_full_v1611.dobj \
	    $(BUILD)/pure-rebase-v1611.dobj $(BUILD)/pure-expand-v1611.dobj \
	    $(BUILD)/pure-image-v1611.dobj $(BUILD)/pure-terminal-v1666.dobj

$(KERNEL_ASM_OBJS): $(KINIT_ASM) $(KINIT_LATE_ASM) $(KCORE_FIXED_ASM) $(MRES_ASM)
	@mkdir -p $(BUILD)
	@base=`basename "$@" .dobj`; src=; if test -f "$(KINIT_BUILD)/$$base.s"; then src="$(KINIT_BUILD)/$$base.s"; elif test -f "$(KCORE_BUILD)/$$base.s"; then src="$(KCORE_BUILD)/$$base.s"; fi; test -n "$$src"; $(DAS) $(DASFLAGS) -C -O "$@" "$$src"

force-minit-config:

$(MINIT_TABLE_ASM): $(KERNEL_DIR)/modules/module_table.s force-minit-config | $(BUILD)
	{ printf '%s\n' '$(DAIMOS_CPU_ASM_PREFIX)'; echo ".set KINIT_FULL,$(KINIT_FULL)"; echo ".set KINIT_DCS_ENABLED,$(KINIT_DCS_ENABLED)"; echo ".set KINIT_GE_ENABLED,$(KINIT_GE_ENABLED)"; echo ".set KINIT_DRM_ENABLED,$(KINIT_DRM_ENABLED)"; echo ".set KINIT_TAPE_BOOT,$(KINIT_TAPE_BOOT)"; echo ".set MONITORFS_MRES_ENABLED,$(MONITORFS_MRES_ENABLED)"; echo ".set KINIT_BADMAP,$(KINIT_BADMAP)"; echo ".set TAPE_FS_ENABLED,$(TAPE_FS_ENABLED)"; echo ".set D6FS_FS_ENABLED,$(D6FS_FS_ENABLED)"; echo ".set BLOCKSET_FS_ENABLED,$(BLOCKSET_FS_ENABLED)"; echo ".set DAIMOS_SWAPLESS_ONLY_V1668,$(DAIMOS_SWAPLESS_ONLY_V1668)"; cat $<; } > $@

$(MINIT_TABLE_OBJ): $(MINIT_TABLE_ASM) $(BUILD)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(END_OBJ): image/image-end.s $(BUILD)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(KCORE_FOLD_MODE_V20261211_35): | $(BUILD)
	@rm -f $(BUILD)/.kcore-fold-v20261211-35-*
	@touch $@

$(KCORE_FOLD_PLAN): $(KCORE_FOLD_OBJS) $(P10FOLD_DEP) $(KCORE_FOLD_MODE_V20261211_35) Makefile
	$(P10FOLD) -m $(KCORE_FOLD_MIN_V20261211_35) -P $@ $(KCORE_FOLD_OBJS) >/dev/null

$(KCORE_DXR): $(KCORE_FIXED_OBJS) $(KCORE_FOLD_PLAN) $(KCORE_LIBGCC) Makefile
	libgcc=`$(PDP10_GCC) $(if $(filter gcc,$(COMPILER)),$(GCCFLAGS),-march=base) -print-libgcc-file-name` || exit 1; \
	test -f "$$libgcc" || exit 1; \
	$(DLINK) -b $(KCORE_BASE) --fold-plan $(KCORE_FOLD_PLAN) -o $@ -M $(KCORE_MAP) \
	    $(KCORE_FIXED_OBJS) $$libgcc
ifeq ($(DAIMOS_MACHINE),ka10)
	@awk '$$1=="d6b_image_end_v1458" {end=$$2} \
	    $$1=="vm_pdp6_apr" {apr=$$2} \
	    $$1=="ka10_df10_cia" {cia=$$2} \
	    $$1=="ka10_df10_completion" {cw=$$2} \
	    $$1=="ka10_df10_cia1" {cia1=$$2} \
	    $$1=="ka10_df10_completion1" {cw1=$$2} \
	    END {if (end!="000147" || apr!="000147" || cia!="000150" || cw!="000151" || cia1!="000152" || cw1!="000153") exit 1}' $(KCORE_MAP) || \
	    { echo 'invalid KA10 DF10 low-core layout' >&2; rm -f $@ $(KCORE_MAP); exit 1; }
endif

$(KCORE_MAP): $(KCORE_DXR)
	@test -f $@

$(KCORE_RIM): $(KCORE_DXR)
	$(DXRCONVERT) --simh -b $(KCORE_BASE) $< $@

$(KCORE_STREAM): $(KCORE_RIM) $(KCORE_MAP)
	@end=; \
	while read name value rest; do \
		if test "$$name" = "__kcore_low_init_end"; then \
			end=$$value; \
			break; \
		fi; \
	done < $(KCORE_MAP); \
	test -n "$$end"; words=$$((0$$end - $(KCORE_BASE))); words=`printf '%o' "$$words"`; \
	$(MKSTREAM) -i $(KCORE_RIM) -o $@ -b $(KCORE_BASE) -w "$$words"

$(CTY_MRES_OBJ): $(BUILD)/cty_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/cty-mres.dxr -M $(BUILD)/cty-mres.map \
	    -R $@ -N cty_mres_package -X cty_pi_handler -X cty_putchar \
	    -X cty_getchar -X cty_pi_tail $(BUILD)/cty_io.dobj

$(CLK_MRES_OBJ): $(BUILD)/clk_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/clk-mres.dxr -M $(BUILD)/clk-mres.map \
	    -R $@ -N clk_mres_package -X clk_pi_handler -X clk_pi_service \
	    -X clk_pi_post_handler -X clk_pi_tail \
	    $(BUILD)/clk_io.dobj

$(BUILD)/pclk_gateway.dobj: $(KERNEL_DIR)/drivers/pclk_gateway.s | $(BUILD)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(PCLK_MRES_OBJ): $(BUILD)/pclk.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/pclk-mres.dxr -M $(BUILD)/pclk-mres.map \
	    -R $@ -N pclk_mres_package -X pclk_time36 $(BUILD)/pclk.dobj

$(SOFTCLOCK_MRES_OBJ): $(BUILD)/wall_clock.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/softclock-mres.dxr -M $(BUILD)/softclock-mres.map \
	    -R $@ -N softclock_mres_package -X wall_clock_now -X softclock_mres_set \
	    $(BUILD)/wall_clock.dobj

$(PTR_MRES_OBJ): $(BUILD)/ptr_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/ptr-mres.dxr -M $(BUILD)/ptr-mres.map \
	    -R $@ -N ptr_mres_package -X ptr_read_words \
	    $(BUILD)/ptr_io.dobj

$(PTP_MRES_OBJ): $(BUILD)/ptp_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/ptp-mres.dxr -M $(BUILD)/ptp-mres.map \
	    -R $@ -N ptp_mres_package -X ptp_write_words \
	    $(BUILD)/ptp_io.dobj

$(LPT_MRES_OBJ): $(BUILD)/lpt_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/lpt-mres.dxr -M $(BUILD)/lpt-mres.map \
	    -R $@ -N lpt_mres_package -X lpt_putchar -X lpt_write_s6rec \
	    $(BUILD)/lpt_io.dobj

$(CR_MRES_OBJ): $(BUILD)/cr_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/cr-mres.dxr -M $(BUILD)/cr-mres.map \
	    -R $@ -N cr_mres_package -X cr_read_words \
	    $(BUILD)/cr_io.dobj

$(CP_MRES_OBJ): $(BUILD)/cp_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/cp-mres.dxr -M $(BUILD)/cp-mres.map \
	    -R $@ -N cp_mres_package -X cp_write_words \
	    $(BUILD)/cp_io.dobj

$(DCS_MRES_OBJ): $(BUILD)/dcs_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/dcs-mres.dxr -M $(BUILD)/dcs-mres.map \
	    -R $@ -N dcs_mres_package -X dcs_pi_handler -X dcs_getchar -X dcs_putchar -X dcs_pi_tail \
	    $(BUILD)/dcs_io.dobj

$(GE_MRES_FOLD_PLAN): $(BUILD)/ge_io.dobj $(P10FOLD_DEP)
	$(P10FOLD) -m 2 -P $@ $(BUILD)/ge_io.dobj >/dev/null

$(GE_MRES_OBJ): $(BUILD)/ge_io.dobj $(KCORE_MAP) $(GE_MRES_FOLD_PLAN)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/ge-mres.dxr -M $(BUILD)/ge-mres.map \
	    --fold-plan $(GE_MRES_FOLD_PLAN) \
	    -R $@ -N ge_mres_package -X ge_pi_handler -X ge_getchar -X ge_putchar -X ge_pi_tail_v159 \
	    $(BUILD)/ge_io.dobj

$(DPY_MRES_OBJ): $(BUILD)/dpy_io.dobj $(BUILD)/dpy_text.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/dpy-mres.dxr -M $(BUILD)/dpy-mres.map \
	    -R $@ -N dpy_mres_package -X dpy_pi_handler -X dpy_clock_handler \
	    -X dpy_clk_tick_load -X dpy_putchar \
	    -X dpy_banner_init -X dpy_write_words -X dpy_refresh_iowd \
	    $(BUILD)/dpy_io.dobj $(BUILD)/dpy_text.dobj

$(TTY_MRES_FOLD_PLAN): $(BUILD)/tty_io.dobj $(BUILD)/tty_canon_v20261210_6.dobj $(P10FOLD_DEP)
	$(P10FOLD) -m 2 -P $@ $(BUILD)/tty_io.dobj $(BUILD)/tty_canon_v20261210_6.dobj >/dev/null

$(TTY_MRES_OBJ): $(BUILD)/tty_io.dobj $(BUILD)/tty_canon_v20261210_6.dobj $(KCORE_MAP) $(TTY_MRES_FOLD_PLAN)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/tty-mres.dxr -M $(BUILD)/tty-mres.map \
	    --fold-plan $(TTY_MRES_FOLD_PLAN) \
	    -R $@ -N tty_mres_package -X tty_putchar -X tty_getchar -X tty_cty_putchar_address \
	    -X tty_dcs_putchar_address -X tty_ge_putchar_address \
	    -X tty_cty_getchar_address -X tty_dcs_getchar_address \
	    -X tty_ge_getchar_address -X tty_write_s6rec -X tty_read_s6rec \
	    -X tty_dpy_putchar_address -X tty_ttydpy_putchar -X tty_ttydpy_getchar \
	    -X tty_sys_getchar_v20261210_19 -X tty_sys_putchar_v20261210_19 \
	    $(BUILD)/tty_io.dobj $(BUILD)/tty_canon_v20261210_6.dobj

$(WCNSLS_MRES_OBJ): $(BUILD)/wcnsls_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/wcnsls-mres.dxr -M $(BUILD)/wcnsls-mres.map \
	    -R $@ -N wcnsls_mres_package -X wcnsls_read_words -X wcnsls_write_words \
	    $(BUILD)/wcnsls_io.dobj

$(OCNSLS_MRES_OBJ): $(BUILD)/ocnsls_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/ocnsls-mres.dxr -M $(BUILD)/ocnsls-mres.map \
	    -R $@ -N ocnsls_mres_package -X ocnsls_read $(BUILD)/ocnsls_io.dobj

$(DSK_MRES_OBJ): $(BUILD)/dsk_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/dsk-mres.dxr -M $(BUILD)/dsk-mres.map \
	    -R $@ -N dsk_mres_package -X dsk_pi_handler -X dsk_read_sector \
	    -X dsk_write_sector -X dsk_dct_handler -X dsk_watchdog_tick \
	    $(BUILD)/dsk_io.dobj

$(DRM_MRES_OBJ): $(BUILD)/drm236_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/drm-mres.dxr -M $(BUILD)/drm-mres.map \
	    -R $@ -N drm236_mres_package -X drm236_pi_handler \
	    -X drm236_read_block_service -X drm236_write_block_service \
	    -X drm236_watchdog_tick_v1079 \
	    $(BUILD)/drm236_io.dobj

$(TAPE_MRES_OBJ): $(BUILD)/tape_io.dobj $(BUILD)/tape_syscall_v20261210_7.dobj $(KCORE_MAP)
	# MRES supports LH18 load fixups; DXR does not. No invalid companion.
	$(DLINK) -b 0 -A $(KCORE_MAP) -M $(BUILD)/tape-mres.map \
	    -R $@ -N tape_mres_package -X tape_pi_handler -X dtc_read_block \
	    -X mtc_service -X dtc_write_block -X tape_dct_handler \
	    -X tape_watchdog_tick_v1089 -X tape_sys_dtc_read_block -X tape_sys_dtc_write_block -X tape_sys_mtc_ops_v20261210_7 \
	    $(BUILD)/tape_io.dobj $(BUILD)/tape_syscall_v20261210_7.dobj

$(SLV_MRES_OBJ): $(BUILD)/slv_io.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/slv-mres.dxr -M $(BUILD)/slv-mres.map \
	    -R $@ -N slv_mres_package -X slv_pi_handler $(BUILD)/slv_io.dobj

$(MEMFS_MRES_OBJ): $(BUILD)/memfs_data.dobj $(BUILD)/memfs_snapshot.dobj $(BUILD)/memfs_runtime.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -M $(BUILD)/memfs-mres.map \
	    -R $@ -N memfs_mres_package -X memfs_mres_dispatch -X memfs_mres_usage -X memfs_data_reclaim -X memfs_mres_shutdown \
	    -X clkbind_mfr0 -X clkbind_mfr1 \
	    $(BUILD)/memfs_data.dobj $(BUILD)/memfs_snapshot.dobj $(BUILD)/memfs_runtime.dobj

$(MONITORFS_MRES_OBJ): $(BUILD)/kfmt_pdp6.dobj $(BUILD)/monitorfs_mres_v16.dobj $(BUILD)/monitorfs_swap_v63_mres.dobj $(BUILD)/monitorfs_teardown_v20261210_24.dobj $(BUILD)/syscall_procinfo_v20261211_32.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/monitorfs-mres.dxr -M $(BUILD)/monitorfs-mres.map \
	    -R $@ -N monitorfs_mres_package \
	    -X mfsdev_lookup_mres_v15 -X mfsdev_readdir_mres_v15 \
	    -X mfsdev_stat_mres_v15 -X mfsdev_readchar_mres_v15 \
	    -X mfsproc_lookup_mres_v15 -X mfsproc_readdir_mres_v15 \
	    -X mfsproc_stat_mres_v15 -X mfsproc_read_words_mres_v15 \
	    -X mfs_parent_mres_v20261210_16 -X mfs_parent_name_mres_v20261210_16 \
	    -X mfs_lookup_overlay_mres_v20261210_16 -X mfs_readdir_overlay_mres_v20261210_16 \
	    -X mfs_teardown_query_v20261210_24 -X mfs_procinfo_v20261211_32 \
	    $(BUILD)/kfmt_pdp6.dobj $(BUILD)/monitorfs_mres_v16.dobj $(BUILD)/monitorfs_swap_v63_mres.dobj $(BUILD)/monitorfs_teardown_v20261210_24.dobj $(BUILD)/syscall_procinfo_v20261211_32.dobj

$(BUILD)/monitorfs_teardown_v20261210_24.dobj: $(KERNEL_DIR)/fs/monitorfs_teardown_v20261210_24.s | $(BUILD)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(BUILD)/syscall_procinfo_v20261211_32.dobj: $(KERNEL_DIR)/proc/syscall_procinfo_v20261211_32.s | $(BUILD)
	$(DAS) $(DASFLAGS) -C -O $@ $<

# Deliberate cross-compiler leaf: the public ABI is the PDP-6 assembly
# AC1..AC4 call. GCC emits 125 fewer pinned MRES words than KCC under
# the same KCC KCORE map (v1033). Keep GCC even for a KCC kernel.
$(BUILD)/monitorfs_swap_v63_mres.dobj: $(KERNEL_DIR)/fs/monitorfs_swap_v63.c $(PDP10_GCC_DEP) | $(BUILD)
	$(PDP10_GCC) -std=gnu99 -Os -march=pdp6 -mcpu=pdp6 -I$(KERNEL_DIR)/boot -I$(KERNEL_DIR)/core -I$(KERNEL_DIR)/drivers -I$(KERNEL_DIR)/fs -I$(KERNEL_DIR)/ipc -I$(KERNEL_DIR)/mm -I$(KERNEL_DIR)/modules -I$(KERNEL_DIR)/proc -I$(KERNEL_DIR)/storage -isystem $(PDP10_PREFIX)/include -S $< -o $(BUILD)/monitorfs_swap_v63_mres.s
	$(DAS) $(DASFLAGS) -C -O $@ $(BUILD)/monitorfs_swap_v63_mres.s

$(BUILD)/monitorfs_mres_v16.dobj: $(KERNEL_DIR)/fs/monitorfs_runtime.s $(PROJECT_ROOT)/tools/host/monitorfs-mres-probe-v15.py | $(BUILD)
	python3 $(PROJECT_ROOT)/tools/host/monitorfs-mres-probe-v15.py $(KERNEL_DIR)/fs/monitorfs_runtime.s $(BUILD)/monitorfs_mres_v16.s
	$(DAS) $(DASFLAGS) -C -O $@ $(BUILD)/monitorfs_mres_v16.s

$(DTFS_MRES_FOLD_PLAN): $(BUILD)/dtfs.dobj $(BUILD)/dtfs_runtime.dobj \
	    $(BUILD)/tsfs.dobj $(BUILD)/tsfs_runtime.dobj $(P10FOLD_DEP)
	$(P10FOLD) -m 2 -P $@ $(BUILD)/dtfs.dobj $(BUILD)/dtfs_runtime.dobj \
	    $(BUILD)/tsfs.dobj $(BUILD)/tsfs_runtime.dobj >/dev/null

$(DTFS_MRES_OBJ): $(BUILD)/dtfs.dobj $(BUILD)/dtfs_runtime.dobj $(BUILD)/tsfs.dobj $(BUILD)/tsfs_runtime.dobj $(KCORE_MAP) $(DTFS_MRES_FOLD_PLAN)
	$(DLINK) -b 0 -A $(KCORE_MAP) -M $(BUILD)/dtfs-mres.map \
	    --fold-plan $(DTFS_MRES_FOLD_PLAN) \
	    -R $@ -N dtfs_mres_package -X dtfs_mres_dispatch \
	    -X dtfs_dtc_read_jump -X dtfs_dtc_write_jump \
	    -X dtfs_sys_mount_v20261210_16 -X tsfs_mres_dispatch -X dtfs_dir \
	    $(BUILD)/dtfs.dobj $(BUILD)/dtfs_runtime.dobj $(BUILD)/tsfs.dobj $(BUILD)/tsfs_runtime.dobj

$(BLOCKSET_MRES_OBJ): $(BUILD)/blockset_dispatch.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/blockset-mres.dxr -M $(BUILD)/blockset-mres.map \
	    -R $@ -N blockset_mres_package -X blockset_map_block \
	    -X blockset_boot -X blockset_read_block -X blockset_write_block \
	    -X blockset_backend_read_jump -X blockset_backend_write_jump \
	    $(BUILD)/blockset_dispatch.dobj


$(BADMAP_MRES_OBJ): $(BUILD)/badmap_dispatch.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/badmap-mres.dxr -M $(BUILD)/badmap-mres.map \
	    -R $@ -N badmap_mres_package -X badmap_map_block -X badmap_state \
	    -X badmap_read_block -X badmap_write_block \
	    -X badmap_backend_read_jump -X badmap_backend_write_jump \
	    -X badmap_base_map_call $(BUILD)/badmap_dispatch.dobj

$(LOGSTORE_MRES_OBJ): $(BUILD)/logstore_runtime.dobj $(BUILD)/logstore_syscall_v20261210_7.dobj $(KCORE_MAP)
	$(DLINK) -b 0 -A $(KCORE_MAP) -o $(BUILD)/logstore-mres.dxr -M $(BUILD)/logstore-mres.map \
	    -R $@ -N logstore_mres_package -X logstore_mres_dispatch \
	    -X logstore_mres_state -X logstore_backend_read_call \
	    -X logstore_backend_write_jump -X logstore_direct_read_call \
	    -X logstore_sys_ops_v20261210_7 $(BUILD)/logstore_runtime.dobj $(BUILD)/logstore_syscall_v20261210_7.dobj

$(D6FS_MRES_FOLD_PLAN): $(BUILD)/fs_backing.dobj $(BUILD)/d6fs_provider.dobj \
	    $(BUILD)/d6fs_validate.dobj $(BUILD)/d6fs_runtime.dobj $(P10FOLD_DEP)
	$(P10FOLD) -m 2 -P $@ $(BUILD)/fs_backing.dobj $(BUILD)/d6fs_provider.dobj \
	    $(BUILD)/d6fs_validate.dobj $(BUILD)/d6fs_runtime.dobj >/dev/null

$(D6FS_MRES_OBJ): $(BUILD)/fs_backing.dobj $(BUILD)/d6fs_provider.dobj $(BUILD)/d6fs_validate.dobj $(BUILD)/d6fs_runtime.dobj $(KCORE_MAP) $(D6FS_MRES_FOLD_PLAN)
	$(DLINK) -b 0 -A $(KCORE_MAP) -M $(BUILD)/d6fs-mres.map \
	    --fold-plan $(D6FS_MRES_FOLD_PLAN) \
	    -R $@ -N d6fs_mres_package -X d6fs_mres_dispatch \
	    -X fs_backing_root_read -X fs_backing_root_write \
	    -X fs_backing_root_read_jump -X fs_backing_root_write_jump \
	    -X fs_backing_direct_read -X fs_backing_direct_write \
	    -X fs_backing_direct_read_jump -X fs_backing_direct_write_jump \
	    -X fs_backing_direct_drm_read_jump -X fs_backing_direct_drm_write_jump \
	    -X fs_backing_direct_root_read_call -X fs_backing_direct_root_write_call \
	    -X fs_backing_direct_root_drm_read_call -X fs_backing_direct_root_drm_write_call \
	    -X clkbind_dfr0 -X clkbind_dfr1 -X clkbind_dfm0 -X clkbind_dfn0 \
	    -X d6fs_sys_rawread_v20261210_16 -X d6fs_sys_mount_v20261210_16 \
	    $(BUILD)/fs_backing.dobj $(BUILD)/d6fs_provider.dobj $(BUILD)/d6fs_validate.dobj $(BUILD)/d6fs_runtime.dobj

# KINIT's dead prefix must cover the entire possible permanent MRES block.
# The KCORE slot itself still exactly matches initialized KCORE; additional
# boot-only zero padding precedes the slot and costs no resident words.
$(KCORE_EMBED_ASM): $(KINIT_GEOMETRY_STAMP_V20261210_5) $(KCORE_MAP) $(MINIT_TABLE_OBJ) $(MRES_PACKAGE_OBJS) image/mres-prefix-v1948.sh $(KERNEL_DIR)/mm/mm.h Makefile | $(BUILD)
	@end=; \
	while read name value rest; do \
		if test "$$name" = "__kcore_low_init_end"; then \
			end=$$value; \
			break; \
		fi; \
	done < $(KCORE_MAP); \
	test -n "$$end"; \
	words=$$((0$$end - $(KCORE_BASE))); \
	pad=$$(KINIT_LINK_BASE_V20261210_5=$(KINIT_LINK_BASE_V20261210_5) sh image/mres-prefix-v1948.sh "$(PDP10_OBJDUMP)" "$(KCORE_MAP)" "$(MINIT_TABLE_OBJ)" "$(KERNEL_DIR)/mm/mm.h" $(MRES_PACKAGE_OBJS)) || exit 1; \
	{ \
		printf '%s\n' \
		    '        .text' \
		    '        .globl __kcore_load_begin' \
		    '        .globl __kcore_load_end'; \
		if test "$$pad" != 0; then printf '        .block %s\n' "$$pad"; fi; \
		printf '%s\n' '__kcore_load_begin:'; \
		printf '        .block %o\n' "$$words"; \
		printf '%s\n' '__kcore_load_end:'; \
	} > $@

$(KCORE_EMBED_OBJ): $(KCORE_EMBED_ASM)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(SYSTEM_CONFIG_BUILD):
	mkdir -p $@

$(SYSTEM_INITTAB_S6REC): $(SYSTEM_INITTAB_TEXT) $(INIT_BOOT_FEATURE_STAMP_V4) | $(SYSTEM_CONFIG_BUILD)
	$(S6TEXT) --encode $< $@

$(SYSTEM_FSTAB_S6REC): $(SYSTEM_FSTAB_TEXT) | $(SYSTEM_CONFIG_BUILD)
	$(S6TEXT) --encode $< $@

$(SYSTEM_PASSWD_S6REC): $(SYSTEM_PASSWD_TEXT) | $(SYSTEM_CONFIG_BUILD)
	$(S6TEXT) --encode $< $@

$(SYSTEM_SYSTEM_S6REC): $(SYSTEM_SYSTEM_TEXT) | $(SYSTEM_CONFIG_BUILD)
	$(S6TEXT) --encode $< $@

$(KCC_BOOT_DXRS) &:
	@for n in KCC KCPP KPARSE KGEN KOPT; do \
		test -s "$(KCC_BOOT_BUILD)/$$n.dxr" || { \
			echo "missing KCC native bootstrap: $(KCC_BOOT_BUILD)/$$n.dxr" >&2; \
			exit 1; \
		}; \
	done

$(KCC_SOURCE_STAMP): $(KCC_SOURCE_INPUTS) $(KCC_BOOT_DXRS) $(PROJECT_ROOT)/scripts/stage-kcc-sources-v1.sh
	sh $(PROJECT_ROOT)/scripts/stage-kcc-sources-v1.sh \
	    $(KCC_REPO) $(KCC_SOURCE_BUILD) $(CSIX) $(S6TEXT) \
	    $(PROJECT_ROOT) \
	    $(abspath $(KCC_BOOT_BUILD))
	touch $@

$(MANUAL_BUILD):
	mkdir -p $@

$(SYSTEM_MANUAL_PAGES): $(SYSTEM_MANUAL_SRCS) $(DSH_BOOT_FEATURE_STAMP) | $(MANUAL_BUILD)
	@set -eu; tmp='$@.txt.$$$$'; trap 'rm -f "$$tmp"' 0 1 2 3 15; \
	: > "$$tmp"; \
	for f in $(SYSTEM_MANUAL_SRCS); do \
		n=$$(basename "$$f" .SIXMD); \
		$(SIXMD_CHECK) "$$f" "$$n"; \
		cat "$$f" >> "$$tmp"; \
	done; \
	$(S6FILTER) "$$tmp" > $@; \
	rm -f "$$tmp"; trap - 0 1 2 3 15

$(SYSTEM_MANUAL_INDEX): $(SYSTEM_MANUAL_SRCS) $(DSH_BOOT_FEATURE_STAMP) | $(MANUAL_BUILD)
	@set -eu; tmp='$@.txt.$$$$'; trap 'rm -f "$$tmp"' 0 1 2 3 15; \
	: > "$$tmp"; \
	for f in $(SYSTEM_MANUAL_SRCS); do \
		sed -n 's/^# @?//p' "$$f" | head -n 1 >> "$$tmp"; \
	done; \
	$(S6FILTER) "$$tmp" > $@; \
	rm -f "$$tmp"; trap - 0 1 2 3 15

# Single compact optional metadata file. No dependency on an executable's
# version; enabled only with the standard interactive completion feature.
$(SYSTEM_COMPLETION_DESC_V193): $(SYSTEM_MANUAL_SRCS) $(PROJECT_ROOT)/tools/host/sixmd-check.c $(PROJECT_ROOT)/userland/libhelp/sixmd-desc-v189.h $(PROJECT_ROOT)/userland/libhelp/sixmd-desc-v189.c $(PROJECT_ROOT)/userland/libhelp/sixmd-bundle-v192.h | $(MANUAL_BUILD)
	@set -eu; tmp='$@.tmp.$$$$'; trap 'rm -f "$$tmp"' 0 1 2 3 15; \
	$(SIXMD_CHECK) --bundle-v192 $(SYSTEM_MANUAL_SRCS) > "$$tmp"; \
	mv "$$tmp" $@; trap - 0 1 2 3 15

$(SYSTEM_COMMAND_INDEX): $(SYSTEM_MANUAL_SRCS) $(DSH_BOOT_FEATURE_STAMP) | $(MANUAL_BUILD)
	@set -eu; tmp='$@.txt.$$$$'; trap 'rm -f "$$tmp"' 0 1 2 3 15; \
	: > "$$tmp"; \
	for f in $(SYSTEM_MANUAL_SRCS); do \
		sed -n 's/^# @?\([^ ]*\) - .*/\1/p' "$$f" | head -n 1 >> "$$tmp"; \
	done; \
	awk 'BEGIN { subcmd=0 } \
		/^## @\?SUBCOMMANDS$$/ { subcmd=1; next } \
		subcmd && /^## / { subcmd=0 } \
		subcmd && /^### @\?/ { x=substr($$0,7); sub(/ .*/,"",x); print x }' \
		$(PROJECT_ROOT)/userland/manual/DSH.SIXMD >> "$$tmp"; \
	grep -v -x -e MOUNTALL -e MKSWAP "$$tmp" | \
	    sort -u > "$$tmp.filtered"; \
	mv "$$tmp.filtered" "$$tmp"; \
	$(S6FILTER) "$$tmp" > $@; \
	rm -f "$$tmp"; trap - 0 1 2 3 15

$(DAS_NATIVE_DRIVER) $(DAS_NATIVE_BUNDLE) &: \
	$(DAS_REPO)/Makefile $(DAS_REPO)/das.c $(DAS_REPO)/das_native_stage_v1.c \
	$(DAS_REPO)/das_overlay_v1.c $(DAS_REPO)/das_overlay_v1.h \
	$(DAS_REPO)/das_overlay_pack_v1.py $(DAS_REPO)/das_native_runtime.h \
	$(DAS_MANUAL) $(PDP10_KCC_DEP)
	$(MAKE) -C $(DAS_REPO) native \
	    PDP10_PREFIX='$(PDP10_PREFIX)' DAIMOS_REPO='$(PROJECT_ROOT)' \
	    NATIVE_BUILD_DIR='$(DAS_NATIVE_BUILD)'

.PHONY: force-dsh-boot-features-v7
$(DSH_BOOT_FEATURE_STAMP): force-dsh-boot-features-v7 | $(BUILD)
	@set -e; printf '%s\n' '$(DSH_FEATURE_KEY)' > $@.new; \
	if cmp -s $@.new $@; then rm -f $@.new; else mv $@.new $@; fi

.PHONY: force-init-boot-features-v20261211-4
$(INIT_BOOT_FEATURE_STAMP_V4): force-init-boot-features-v20261211-4 | $(BUILD)
	@set -e; printf '%s\n' '$(INIT_PROFILE):$(SYSTEM_INITTAB_TEXT)' > $@.new; \
	if cmp -s $@.new $@; then rm -f $@.new; else mv $@.new $@; fi

$(INIT_DXR) $(MOUNTALL_DXR) $(LOGIN_DXR) $(DSH_DXR) $(SYSTEM_LIBRARY_COMMAND_DXRS) $(XARGS_DXR) $(SED_DXR) $(CONFIGCTL_DXR) $(MAKE_DXR) $(TSFSPROBE_DXR) $(DTFSPROBE_DXR) $(LOGDRAIN_DXR) $(DAIMOS_NATIVE_DARC) $(DAIMOS_NATIVE_DLINK) $(DAIMOS_NATIVE_OBJDUMP) &: $(USERLAND_INPUTS) $(PDP10_TARGET_CC_DEP) $(COMPILER_STAMP) $(if $(filter gcc,$(COMPILER)),$(KCORE_LIBGCC)) $(DSH_BOOT_FEATURE_STAMP) $(INIT_BOOT_FEATURE_STAMP_V4)
	$(MAKE) -C $(PROJECT_ROOT)/userland build COMPILER='$(COMPILER)' BUILD_ROOT='$(USERLAND_BUILD_ROOT)' \
	    INIT_PROFILE='$(INIT_PROFILE)' INIT_INITTAB_TEXT='$(SYSTEM_INITTAB_TEXT)' \
	    DSH_PROFILE='$(DSH_PROFILE)' DSH_ENABLE_EDITOR='$(DSH_ENABLE_EDITOR)' \
	    DSH_ENABLE_HISTORY='$(DSH_ENABLE_HISTORY)' DSH_ENABLE_COMPLETION='$(DSH_ENABLE_COMPLETION)' \
	    PDP10_PREFIX='$(PDP10_PREFIX)' DLINK='$(DLINK)' \
	    DARC='darc' P10FOLD='$(P10FOLD)' \
	    SIXMD_CHECK='$(SIXMD_CHECK)'
	@dsh_image=`$(DXRCHECK) $(DSH_DXR) | \
	    sed -n 's/^DXR image=\([0-7][0-7]*\).*/\1/p'`; \
	    test -n "$$dsh_image" || { \
	        echo "cannot determine DSH image size" >&2; exit 1; }; \
	    test "$$dsh_image" -le $(DSH_IMAGE_LIMIT) || { \
	        echo "DSH image $$dsh_image exceeds EXEC limit $(DSH_IMAGE_LIMIT)" >&2; \
	        exit 1; \
	    }

$(LOGIN_BLOCK_DXR): $(LOGIN_DXR)
	$(D6BLOCK_HOST) -x $< $@

$(DSH_BLOCK_DXR): $(DSH_DXR)
	$(D6BLOCK_HOST) -x $< $@

$(USERLAND_BUILD_ROOT)/userland/program/%.block.dxr: $(USERLAND_BUILD_ROOT)/userland/program/%.dxr
	$(D6BLOCK_HOST) -x $< $@

$(XARGS_BLOCK_DXR): $(XARGS_DXR)
	$(D6BLOCK_HOST) -x $< $@

$(SED_BLOCK_DXR): $(SED_DXR)
	$(D6BLOCK_HOST) -x $< $@

$(CONFIGCTL_BLOCK_DXR): $(CONFIGCTL_DXR)
	$(D6BLOCK_HOST) -x $< $@

$(MAKE_BLOCK_DXR): $(MAKE_DXR)
	$(D6BLOCK_HOST) -x $< $@

$(LOGIN_BLOCK_DXR) $(DSH_BLOCK_DXR) $(SYSTEM_LIBRARY_COMMAND_BLOCK_DXRS) \
    $(XARGS_BLOCK_DXR) $(SED_BLOCK_DXR) $(CONFIGCTL_BLOCK_DXR) \
    $(MAKE_BLOCK_DXR): $(BUILD)/d6block-v1464

$(IMAGE_DXR): $(MINIT_TABLE_OBJ) $(KCORE_EMBED_OBJ) $(KINIT_OBJS) \
    $(MRES_PACKAGE_OBJS) $(KINIT_LATE_OBJS) $(END_OBJ) $(KCORE_MAP)
	$(DLINK) -b $(KINIT_LINK_BASE_V20261210_5) -A $(KCORE_MAP) -o $@ -M $(IMAGE_MAP) \
	    $(MINIT_TABLE_OBJ) $(KCORE_EMBED_OBJ) $(KINIT_OBJS) \
	    $(MRES_PACKAGE_OBJS) $(KINIT_LATE_OBJS) $(END_OBJ)

$(IMAGE_MAP): $(IMAGE_DXR)
	@test -f $@

$(IMAGE_RIM): $(IMAGE_DXR)
	$(DXRCONVERT) --simh -b $(KINIT_LINK_BASE_V20261210_5) $< $@

$(IMAGE_RAW): $(IMAGE_RIM) $(IMAGE_MAP)
	@end=; \
	while read name value rest; do \
		if test "$$name" = "__kinit_image_end"; then \
			end=$$value; \
			break; \
		fi; \
	done < $(IMAGE_MAP); \
	test -n "$$end"; words=$$((0$$end - $(KINIT_LINK_BASE_V20261210_5))); words=`printf '%o' "$$words"`; \
	$(MKSTREAM) -i $(IMAGE_RIM) -o $@ -b $(KINIT_LINK_BASE_V20261210_5) -w "$$words"

$(IMAGE_WORDS): $(IMAGE_RAW) $(IMAGE_MAP) $(KCORE_STREAM) $(KCORE_MAP) image/mkimage.sh
	./image/mkimage.sh --image-base $(KINIT_LINK_BASE_V20261210_5) --map $(IMAGE_MAP) --input $(IMAGE_RAW) \
	    --kcore $(KCORE_STREAM) --kcore-map $(KCORE_MAP) \
	    --core-words $(BOOT_CORE_WORDS) \
	    --stack-words $(KINIT_STACK_RESERVE_WORDS) --output $@

$(IMAGE_LOWMEM_WORDS): $(IMAGE_WORDS)
	@set -eu; \
	tmp='$@.tmp.$$$$'; \
	trap 'rm -f "$$tmp"' 0 1 2 3 15; \
	{ head -n 2 $(IMAGE_WORDS); printf '%012o\n' $$(( $(if $(filter 1,$(KINIT_OVERLAP_BOOT_V20261210_5)),016000,0) )); tail -n +3 $(IMAGE_WORDS); } > "$$tmp"; \
	mv "$$tmp" $@; \
	trap - 0 1 2 3 15

$(IMAGE_COMPRESSED_WORDS): $(IMAGE_WORDS) $(BUILD)/d6block-v1464
	@set -eu; \
	test "$(KINIT_OVERLAP_BOOT_V20261210_5)" = 0 || { echo "overlapping KINIT requires raw boot" >&2; exit 1; }; \
	tmp_raw='$@.raw.$$$$'; tmp_comp='$@.comp.$$$$'; tmp_out='$@.tmp.$$$$'; \
	trap 'rm -f "$$tmp_raw" "$$tmp_comp" "$$tmp_out"' 0 1 2 3 15; \
	tail -n +3 $(IMAGE_WORDS) > "$$tmp_raw"; \
	$(D6BLOCK_HOST) -t "$$tmp_raw" "$$tmp_comp"; \
	cwords=$$(wc -l < "$$tmp_comp" | tr -d ' '); \
	desc=$$(sed -n '2p' $(IMAGE_WORDS)); \
	uwords=$$((0$${desc%??????})); \
	stage_end=$$((030000 + uwords + cwords)); \
	core_words=$$((0$(BOOT_CORE_WORDS))); \
	if [ $$stage_end -gt $$core_words ]; then \
		echo "compressed boot image exceeds configured core: stage_end=$$(printf '%o' $$stage_end) core=$$(printf '%o' $$core_words)" >&2; \
		exit 1; \
	fi; \
	{ head -n 2 $(IMAGE_WORDS); printf '%06o%06o\n' $$cwords 0; cat "$$tmp_comp"; } > "$$tmp_out"; \
	mv "$$tmp_out" $@; \
	trap - 0 1 2 3 15

$(STAGE1_DXR): $(STAGE1_SRC) $(STAGE1_COMMON) $(BUILD)
	$(DAS) $(DASFLAGS) -K -O $@ $<

$(STAGE1_TAPE): $(STAGE1_DXR) $(MACHINE_STAMP) Makefile
ifeq ($(DAIMOS_MACHINE),ka10)
	$(DXRCONVERT) --ka10-readin -b 060 $< $@
else
	$(DXRCONVERT) --pdp6-readin -b 060 $< $@
	printf '\252' >> $@
endif

D6FS_ROOT_DEPS = $(IMAGE_BOOT_WORDS) $(SYSTEM_INIT_DXR) $(SYSTEM_MOUNTALL_DXR) \
	$(SYSTEM_LOGIN_DXR) $(SYSTEM_DSH_DXR) $(SYSTEM_LIBRARY_COMMAND_BLOCK_DXRS) \
	$(SYSTEM_XARGS_DXR) $(SYSTEM_SED_DXR) \
	$(SYSTEM_CONFIGCTL_DXR) $(SYSTEM_MAKE_DXR) $(SYSTEM_TSFSPROBE_DXR) \
	$(SYSTEM_DTFSPROBE_DXR) \
	$(SYSTEM_LOGDRAIN_DXR) $(DAS_NATIVE_DRIVER) $(DAS_NATIVE_BUNDLE) \
	$(DAIMOS_NATIVE_DARC) $(DAIMOS_NATIVE_DLINK) \
	$(DAIMOS_NATIVE_OBJDUMP) $(SYSTEM_CONFIG_S6REC) \
	$(SYSTEM_MANUALS) $(KCC_SOURCE_STAMP) $(KCC_BOOT_DXRS) $(PICTURE_FILES)

define D6FS_ROOT_ARGS
	-D /TEMP:0777 \
	-D /SCRATCH:0777 \
	-D /MOUNT/DT0:0755 -D /MOUNT/DT1:0755 -D /MOUNT/DT2:0755 \
	-D /SYSTEM:0555 -D /SYSTEM/EXEC:0555 -D /SYSTEM/LIBEXEC:0555 -D /SYSTEM/LIB:0555 \
	-D /SYSTEM/INCLUDE:0555 -D /SYSTEM/MANUAL:0555 -D /SYSTEM/SOURCE:0555 \
	-D /OPTION:0555 -D /OPTION/BASE:0555 -D /OPTION/BASE/EXEC:0555 \
	-D /OPTION/SOURCE:0755 -D /OPTION/SOURCE/KCC:0755 \
	-D /OPTION/SOURCE/KCC/ABI:0755 -D /OPTION/SOURCE/KCC/BOOT:0755 \
	-D /OPTION/BASE/LIBEXEC:0555 -D /OPTION/BASE/LIBEXEC/DAS:0555 \
	-D /OPTION/BASE/LIB:0555 -D /OPTION/BASE/INCLUDE:0555 \
	-D /OPTION/BASE/MANUAL:0555 -D /OPTION/BASE/SOURCE:0555 \
	-D /PICTURES:0555 \
	-D /CONFIG:0755 \
	-f "/SYSTEM/INIT:$(SYSTEM_INIT_DXR):555:dxr" \
	-f "/SYSTEM/EXEC/MOUNTALL:$(SYSTEM_MOUNTALL_DXR):555:dxr" \
	-f "/SYSTEM/EXEC/LOGIN:$(SYSTEM_LOGIN_DXR):555:dxr" \
	-f "/SYSTEM/EXEC/DSH:$(SYSTEM_DSH_DXR):555:dxr" \
	$(SYSTEM_LIBRARY_COMMAND_ARGS) \
	-f "/SYSTEM/EXEC/XARGS:$(SYSTEM_XARGS_DXR):555:dxr" \
	-f "/SYSTEM/EXEC/SED:$(SYSTEM_SED_DXR):555:dxr" \
	-f "/SYSTEM/EXEC/CONFIGCTL:$(SYSTEM_CONFIGCTL_DXR):555:dxr" \
	-f "/SYSTEM/EXEC/MAKE:$(SYSTEM_MAKE_DXR):555:dxr" \
	-f "/SYSTEM/EXEC/TSFSPROBE:$(SYSTEM_TSFSPROBE_DXR):555:dxr" \
	-f "/SYSTEM/EXEC/DTFSPROBE:$(SYSTEM_DTFSPROBE_DXR):555:dxr" \
	-f "/SYSTEM/EXEC/LOGDRAIN:$(SYSTEM_LOGDRAIN_DXR):555:dxr" \
	-f "/OPTION/BASE/EXEC/DAS:$(DAS_NATIVE_DRIVER):555:dxr" \
	-f "/OPTION/BASE/LIBEXEC/DAS/DOVL02:$(DAS_NATIVE_BUNDLE):444:binwords" \
	-f "/OPTION/BASE/EXEC/DARC:$(DAIMOS_NATIVE_DARC):555:dxr" \
	-f "/OPTION/BASE/EXEC/DLINK:$(DAIMOS_NATIVE_DLINK):555:dxr" \
	-f "/OPTION/BASE/EXEC/OBJDUMP:$(DAIMOS_NATIVE_OBJDUMP):555:dxr" \
	$(SYSTEM_MANUAL_ARGS) \
	$(KCC_SOURCE_ARGS) $(KCC_BOOT_ARGS) \
	-f "/CONFIG/INITTAB:$(SYSTEM_INITTAB_S6REC):644:binwords" \
	-f "/CONFIG/FSTAB:$(SYSTEM_FSTAB_S6REC):644:binwords" \
	-f "/CONFIG/PASSWD:$(SYSTEM_PASSWD_S6REC):600:binwords" \
	-f "/CONFIG/SYSTEM:$(SYSTEM_SYSTEM_S6REC):644:binwords" \
	$(PICTURE_D6FS_ARGS) \
	$(D6FS_EXTRA_ARGS)
endef

$(DISK_IMAGES) &: $(D6FS_ROOT_DEPS) Makefile
	rm -rf $(DISK_DIR)
	$(MKDSK) -n 4 -m clean -p $(IMAGE_BOOT_WORDS) -o $(DISK_DIR) \
	    --d6fs-layout --logstore-blocks $(D6FS_LOGSTORE_BLOCKS) \
	    --swap-tail-blocks $(D6FS_SWAP_TAIL_BLOCKS) \
	    --spare-blocks $(D6FS_SPARE_BLOCKS) \
	    --member-sectors 0130000,0130000,0130000,0130000
	$(MKD6FS) -n 4 -d $(DISK_DIR) $(D6FS_ROOT_ARGS)
	$(LOGSTORE) -n 4 -d $(DISK_DIR) --init

# A drum root needs a populated D6FS image even when Stage 1 comes from disk.
# Only the auxiliary, non-root drum uses the empty AUXSTORE backing layout.
ifneq ($(filter drm,$(STAGE1_DEVICE))$(filter drum,$(ROOT)),)
$(DRUM_IMAGES) &: $(D6FS_ROOT_DEPS) Makefile
	rm -rf $(DRUM_DIR)
	$(MKDSK) -n 4 -m clean -p $(IMAGE_BOOT_WORDS) -o $(DRUM_DIR) \
	    --d6fs-layout --logstore-blocks $(D6FS_LOGSTORE_BLOCKS) \
	    --swap-tail-blocks $(D6FS_SWAP_TAIL_BLOCKS) \
	    --spare-blocks $(D6FS_SPARE_BLOCKS) \
	    --member-sectors 020000,020000,020000,020000
	$(MKD6FS) -n 4 -d $(DRUM_DIR) $(D6FS_ROOT_ARGS)
	$(LOGSTORE) -n 4 -d $(DRUM_DIR) --init
else
$(DRUM_IMAGES) &:
	rm -rf $(DRUM_DIR)
	mkdir -p $(BUILD)
	: > $(DRUM_EMPTY_WORDS)
	$(MKDSK) -n 1 -m clean -p $(DRUM_EMPTY_WORDS) -o $(DRUM_DIR) \
	    --d6fs-layout --logstore-blocks 0 --badmap-blocks 0 \
	    --swap-tail-blocks $(DRUM_AUX_TAIL_BLOCKS) --spare-blocks 0 \
	    --member-sectors 020000
	$(MKD6FS) -n 1 -d $(DRUM_DIR)
	$(MKAUXSTORE) -i $(DR0_IMAGE) --confirm-destructive --convert-dboot \
	    --logstore-blocks $(DRUM_LOGSTORE_BLOCKS) \
	    --backstore-blocks $(DRUM_BACKSTORE_BLOCKS) \
	    --cache-blocks $(DRUM_CACHESTORE_BLOCKS) \
	    --d6fs-base 1 --d6fs-blocks $(DRUM_D6FS_BLOCKS) \
	    --d6fs-super-a 0 --d6fs-super-b 1
	$(MKAUXSTORE) --blank $(DR1_IMAGE) --blocks 020000
	$(MKAUXSTORE) --blank $(DR2_IMAGE) --blocks 020000
	$(MKAUXSTORE) --blank $(DR3_IMAGE) --blocks 020000
endif

TSFS_ROOT_COMMAND_NAMES = ECHO CAT LS MKDIR RM PWD STAT TOUCH CP MV HEXDUMP PS \
	DEVS FREE MEMSTAT DATE RMDIR CHOWN CHMOD MKFS.DTFS FSCK.DTFS MOUNT \
	MOUNT.DTFS UNMOUNT DF TTYOUT HALT
TSFS_ROOT_COMMAND_DXRS = $(addprefix $(USERLAND_BUILD_ROOT)/userland/program/,$(addsuffix .block.dxr,$(TSFS_ROOT_COMMAND_NAMES)))

$(TSFS_ROOT_MODE_STAMP): | $(BUILD)
	@rm -f $(BUILD)/.tsfs-root-members-v21-1 $(BUILD)/.tsfs-root-members-v21-2 $(BUILD)/.tsfs-root-members-v21-3
	@touch $@

$(TSFS_INPLACE_MODE_STAMP): | $(BUILD)
	@rm -f $(BUILD)/.tsfs-inplace-v22-0 $(BUILD)/.tsfs-inplace-v22-1
	@touch $@

$(TSFS_ROOT_IMAGE): $(SYSTEM_INIT_DXR) $(SYSTEM_MOUNTALL_DXR) $(LOGIN_DXR) $(DSH_DXR) $(TSFS_ROOT_COMMAND_DXRS) $(DTFSPROBE_DXR) \
	$(SYSTEM_CONFIG_S6REC) $(TSFS_ROOT_MODE_STAMP) $(TSFS_INPLACE_MODE_STAMP) $(if $(filter 1,$(TSFS_INPLACE_BOOT)),$(IMAGE_LOWMEM_WORDS)) $(BUILD)/mktsfs-v1461 $(BUILD)/tsfscheck-v1461 | $(MEDIA_DIR)
	@set -eu; \
	tmp='$(TSFS_ROOT_MANIFEST).tmp.$$$$'; \
	trap 'rm -f "$$tmp"' 0 1 2 3 15; \
	{ \
	  echo 'D /HOME 0755 0 0'; \
	  echo 'D /MOUNT 0755 0 0'; \
	  echo 'D /TEMP 0777 0 0'; \
	  echo 'D /SYSTEM 0555 0 0'; \
	  echo 'D /SYSTEM/EXEC 0555 0 0'; \
	  echo 'D /CONFIG 0755 0 0'; \
	  printf 'F /SYSTEM/INIT %s 0555 0 0\n' '$(SYSTEM_INIT_DXR)'; \
	  printf 'F /SYSTEM/EXEC/MOUNTALL %s 0555 0 0\n' '$(SYSTEM_MOUNTALL_DXR)'; \
	  printf 'F /CONFIG/FSTAB %s 0644 0 0\n' '$(SYSTEM_FSTAB_S6REC)'; \
	  printf 'F /CONFIG/INITTAB %s 0644 0 0\n' '$(SYSTEM_INITTAB_S6REC)'; \
	  printf 'F /SYSTEM/EXEC/LOGIN %s 0555 0 0\n' '$(LOGIN_DXR)'; \
	  printf 'F /CONFIG/PASSWD %s 0600 0 0\n' '$(SYSTEM_PASSWD_S6REC)'; \
	  printf 'F /CONFIG/SYSTEM %s 0644 0 0\n' '$(SYSTEM_SYSTEM_S6REC)'; \
	  printf 'F /SYSTEM/EXEC/DSH %s 0555 0 0\n' '$(DSH_DXR)'; \
	  for cmd in $(TSFS_ROOT_COMMAND_NAMES); do \
	    printf 'F /SYSTEM/EXEC/%s %s 0555 0 0\n' "$$cmd" "$(USERLAND_BUILD_ROOT)/userland/program/$$cmd.block.dxr"; \
	  done; \
	  printf 'F /SYSTEM/EXEC/DTFSPROBE %s 0555 0 0\n' '$(DTFSPROBE_DXR)'; \
	} > "$$tmp"; \
	mv "$$tmp" '$(TSFS_ROOT_MANIFEST)'; \
	trap - 0 1 2 3 15
	$(MKTSFS) -n $(TSFS_ROOT_MEMBERS) -i 1:1 -g 1 -m '$(TSFS_ROOT_MANIFEST)' $(if $(filter 1,$(TSFS_INPLACE_BOOT)),-b '$(IMAGE_LOWMEM_WORDS)') \
	    -o '$(TSFS_ROOT_PREFIX)'
	@set -eu; set --; i=0; while [ "$$i" -lt '$(TSFS_ROOT_MEMBERS)' ]; do \
	    set -- "$$@" '$(TSFS_ROOT_PREFIX)'"$$i".dta; i=$$((i + 1)); done; \
	    $(TSFSCHECK) "$$@"

ifeq ($(DAIMOS_MACHINE),ka10)
SIMH_TEMPLATE = simh/simh-ka10-v1964.ini.in
SIMH_MEDIA_DEPS = $(if $(filter disk,$(ROOT)),$(DISK_IMAGES))
else
SIMH_TEMPLATE = simh/simh.ini.in
SIMH_MEDIA_DEPS = $(DISK_IMAGES) $(DRUM_IMAGES)
endif

$(BOOT_MEDIA_STAMP): $(IMAGE_BOOT_WORDS) $(SIMH_MEDIA_DEPS) \
	$(STAGE1_TAPE) $(ROOT_MEDIA_DEPS) | $(BUILD)
	@set -eu; \
	if [ '$(BOOT_PROFILE)' = lowmem ] && [ '$(STAGE1_DEVICE)' != dsk ] && [ '$(STAGE1_DEVICE)' != dtc ]; then \
		echo 'BOOT_PROFILE=lowmem requires BOOT=dsk or BOOT=dtc' >&2; exit 2; \
	fi; \
	mkdir -p '$(MEDIA_DIR)'; \
	touch '$(DTC0_IMAGE)' '$(DTC1_IMAGE)' '$(DTC2_IMAGE)' '$(MTC0_IMAGE)' '$(MTC1_IMAGE)'; \
	if [ '$(TSFS_INPLACE_BOOT)' != 1 ]; then touch '$(DTC3_IMAGE)'; fi; \
	case '$(STAGE1_DEVICE)' in \
	  dsk|drm) : ;; \
	  dtc) if [ '$(TSFS_INPLACE_BOOT)' != 1 ]; then '$(MKDT)' -t dtc -p '$(IMAGE_BOOT_WORDS)' -o '$(DTC0_IMAGE)'; fi ;; \
	  mtc) '$(MKTAP)' -t mtc -p '$(IMAGE_COMPRESSED_WORDS)' -o '$(MTC0_IMAGE)' ;; \
	  ptr) \
	    cwords=$$(tail -n +4 '$(IMAGE_COMPRESSED_WORDS)' | wc -l | tr -d ' '); \
	    first=$$(( (cwords + 1) / 2 )); second=$$(( cwords - first )); \
	    test $$first -gt 0; test $$second -gt 0; \
	    { printf '%012o\n' $$((first + 3)); head -n 3 '$(IMAGE_COMPRESSED_WORDS)'; \
	      tail -n +4 '$(IMAGE_COMPRESSED_WORDS)' | head -n $$first; } > '$(PTR_BOOT1_WORDS)'; \
	    { printf '%012o\n' $$second; tail -n +4 '$(IMAGE_COMPRESSED_WORDS)' | \
	      tail -n +$$((first + 1)); } > '$(PTR_BOOT2_WORDS)'; \
	    '$(WORDS2PT)' -t ptr -p '$(PTR_BOOT1_WORDS)' -o '$(PTR_BOOT1)'; \
	    '$(WORDS2PT)' -t ptr -p '$(PTR_BOOT2_WORDS)' -o '$(PTR_BOOT2)' ;; \
	esac; \
	if [ '$(ROOT)' = tape ]; then \
	  if [ '$(STAGE1_DEVICE)' = dtc ]; then \
	    if [ '$(TSFS_INPLACE_BOOT)' = 1 ]; then \
	      cp '$(TSFS_ROOT_IMAGE)' '$(DTC0_IMAGE)'; \
	      cp '$(TSFS_ROOT_PREFIX)1.dta' '$(DTC1_IMAGE)'; \
	      cp '$(TSFS_ROOT_PREFIX)2.dta' '$(DTC2_IMAGE)'; \
	    else \
	      cp '$(TSFS_ROOT_IMAGE)' '$(DTC1_IMAGE)'; \
	      if [ '$(TSFS_ROOT_MEMBERS)' -ge 2 ]; then cp '$(TSFS_ROOT_PREFIX)1.dta' '$(DTC2_IMAGE)'; fi; \
	      if [ '$(TSFS_ROOT_MEMBERS)' -ge 3 ]; then cp '$(TSFS_ROOT_PREFIX)2.dta' '$(DTC3_IMAGE)'; fi; \
	    fi; \
	  else \
	    cp '$(TSFS_ROOT_IMAGE)' '$(DTC0_IMAGE)'; \
	    if [ '$(TSFS_ROOT_MEMBERS)' -ge 2 ]; then cp '$(TSFS_ROOT_PREFIX)1.dta' '$(DTC1_IMAGE)'; fi; \
	    if [ '$(TSFS_ROOT_MEMBERS)' -ge 3 ]; then cp '$(TSFS_ROOT_PREFIX)2.dta' '$(DTC2_IMAGE)'; fi; \
	  fi; \
	fi; \
	if [ '$(TSFS_INPLACE_BOOT)' = 1 ] && [ ! -e '$(DTC3_IMAGE)' ]; then \
	  $(MKDTFS) -o '$(DTC3_IMAGE)'; \
	fi; \
	{ \
	  if [ '$(DAIMOS_MACHINE)' = ka10 ]; then \
	    echo 'boot ptr'; \
	  elif [ '$(STAGE1_DEVICE)' = ptr ]; then \
	    echo 'break 060'; \
	    echo 'go 020'; \
	    echo 'nobreak 060'; \
	    echo 'detach ptr'; \
	    echo 'attach -q ptr $(PTR_BOOT1)'; \
	    echo 'deposit ptr time 1'; \
	    echo 'expect "TAPE2" detach ptr; attach -q ptr $(PTR_BOOT2); deposit ptr time 1; continue'; \
	    echo 'go 060'; \
	  else \
	    echo 'go 020'; \
	  fi; \
	} > '$(BOOT_COMMANDS)'; \
	touch '$@'

$(SIMH_INI): $(SIMH_TEMPLATE) $(STAGE1_TAPE) $(SIMH_MEDIA_DEPS) \
	$(BOOT_MEDIA_STAMP) force-simh-config
	@case '$(SIMH_PCLK_MODE)' in \
	  REALTIME|HISTORICAL) ;; \
	  *) echo "SIMH_PCLK_MODE must be REALTIME or HISTORICAL" >&2; exit 2 ;; \
	esac
	@case '$(SIMH_DPY_MODE)' in \
	  GUI|HEADLESS) ;; \
	  *) echo "SIMH_DPY_MODE must be GUI or HEADLESS" >&2; exit 2 ;; \
	esac
	@case '$(ROOT)' in \
	  auto) root_class=0 ;; \
	  disk) root_class=1 ;; \
	  tape) root_class=2 ;; \
	  drum) root_class=3 ;; \
	  *) echo "ROOT must be auto, disk, tape, or drum" >&2; exit 2 ;; \
	esac; \
	case '$(ROOTSET)' in 1|2|3|4) ;; \
	  *) echo "ROOTSET must be 1, 2, 3, or 4" >&2; exit 2 ;; \
	esac; \
	root_switch=$$((root_class + (($(ROOTSET) - 1) << 3))); \
	printf '%o\n' $$root_switch > $(BUILD)/root-switch.tmp
	root_switch=`cat $(BUILD)/root-switch.tmp`; rm -f $(BUILD)/root-switch.tmp; \
	sed -e 's|@SIMH_LOG@|$(SIMH_LOG)|g' \
	    -e 's|@CPU_KWORDS@|$(SIMH_CPU_KWORDS)|g' \
	    -e 's|@STAGE1_TAPE@|$(STAGE1_TAPE)|g' \
	    -e 's|@DSK0_IMAGE@|$(DISK0_IMAGE)|g' \
	    -e 's|@DSK1_IMAGE@|$(DISK1_IMAGE)|g' \
	    -e 's|@DSK2_IMAGE@|$(DISK2_IMAGE)|g' \
	    -e 's|@DSK3_IMAGE@|$(DISK3_IMAGE)|g' \
	    -e 's|@DTC0_IMAGE@|$(DTC0_IMAGE)|g' \
	    -e 's|@DTC1_IMAGE@|$(DTC1_IMAGE)|g' \
	    -e 's|@DTC2_IMAGE@|$(DTC2_IMAGE)|g' \
	    -e 's|@DTC3_IMAGE@|$(DTC3_IMAGE)|g' \
	    -e 's|@MTC0_IMAGE@|$(MTC0_IMAGE)|g' \
	    -e 's|@MTC1_IMAGE@|$(MTC1_IMAGE)|g' \
	    -e 's|@DR0_IMAGE@|$(DR0_IMAGE)|g' \
	    -e 's|@DR1_IMAGE@|$(DR1_IMAGE)|g' \
	    -e 's|@DR2_IMAGE@|$(DR2_IMAGE)|g' \
	    -e 's|@DR3_IMAGE@|$(DR3_IMAGE)|g' \
	    -e 's|@PTP_OUTPUT@|$(PTP_OUTPUT)|g' \
	    -e 's|@CP_OUTPUT@|$(CP_OUTPUT)|g' \
	    -e 's|@LPT_OUTPUT@|$(LPT_OUTPUT)|g' \
	    -e 's|@DCS0_PORT@|$(SIMH_DCS0_PORT)|g' \
	    -e 's|@GE0_PORT@|$(SIMH_GE0_PORT)|g' \
	    -e 's|@PCLK_MODE@|$(SIMH_PCLK_MODE)|g' \
	    -e 's|@DPY_MODE@|$(SIMH_DPY_MODE)|g' \
	    -e "s|@ROOT_SWITCH@|$$root_switch|g" $< > $@.tmp; \
	while IFS= read -r line || test -n "$$line"; do \
		if test "$$line" = "@KA10_ROOT_ATTACH@"; then \
			if test '$(ROOT)' = disk; then \
			    for unit in 0 1 2 3; do printf 'attach -q dsk%s %s/dsk%s.dsk\n' "$$unit" '$(DISK_DIR)' "$$unit"; done; \
			else \
			    for unit in 0 1 2 3; do printf 'attach -q dtc%s %s\n' "$$unit" "$$(case $$unit in 0) echo '$(DTC0_IMAGE)' ;; 1) echo '$(DTC1_IMAGE)' ;; 2) echo '$(DTC2_IMAGE)' ;; 3) echo '$(DTC3_IMAGE)' ;; esac)"; done; \
			fi; \
		elif test "$$line" = "@SCOPE_COMMANDS@"; then \
			if test '$(SIMH_DPY_MODE)' = GUI; then \
			    printf '%s\n' 'set wcnsls cscope' 'set wcnsls enabled' 'set ocnsls enabled'; \
			else \
			    printf '%s\n' 'set wcnsls disabled' 'set ocnsls disabled'; \
			fi; \
		elif test "$$line" = "@BOOT_COMMANDS@"; then \
			cat '$(BOOT_COMMANDS)'; \
		else \
			printf '%s\n' "$$line"; \
		fi; \
	done < $@.tmp > $@; \
	rm -f $@.tmp

image: $(SIMH_INI)

permanent-size: $(KCORE_MAP) $(MRES_PACKAGE_OBJS)
	@./image/report-permanent.sh --kcore-map $(KCORE_MAP) --build $(BUILD) \
	    --objdump $(PDP10_OBJDUMP) --packages '$(patsubst %-mres.dobj,%,$(notdir $(MRES_PACKAGE_OBJS)))' --omit-blockset \
	    $(if $(filter 0,$(TAPE_FS_ENABLED)),--omit-dtfs) \
	    $(if $(filter 0,$(D6FS_FS_ENABLED)),--omit-d6fs) \
	    $(if $(filter 0,$(BLOCKSET_FS_ENABLED)),--no-blockset) \
	    $(if $(filter 0,$(KINIT_BADMAP)),--omit-badmap)

ifeq ($(DAIMOS_MACHINE),ka10)
boot: image
	$(PDP10_PREFIX)/bin/pdp10-ka $(SIMH_INI)
else
# Keep the interactive GUI default; permit the normal boot target to run
# unattended with an explicit SIMH_DPY_MODE=HEADLESS.
boot: SIMH_DPY_MODE = GUI
boot:
	rm -rf $(DISK_DIR) $(DRUM_DIR) $(SIMH_INI)
	$(MAKE) image BOOT=dsk ROOT=disk SIMH_DPY_MODE='$(SIMH_DPY_MODE)' DPY_LOGIN=0
	$(SIMH_PDP6) $(SIMH_INI)
endif

clean:
	rm -rf $(BUILD)
