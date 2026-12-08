# Kernel build.  Keep this makefile within the common GNU/BSD make subset.
PROJECT_ROOT != cd ../.. && pwd
BUILD_ROOT ?= ${PROJECT_ROOT}/build
BUILD ?= ${BUILD_ROOT}/system/kernel$(if $(filter ka10,$(DAIMOS_MACHINE)),-ka10)
PDP10_PREFIX ?= ${HOME}/cross
HOST_TOOLS ?= ${PDP10_PREFIX}/bin
PDP10_GCC ?= $(PDP10_PREFIX)/bin/pdp10-dec-none-gcc
# GCC is the primary PDP-6 cross compiler; preserve the KA10 default.
# An explicit command-line CC still overrides this default.
COMPILER ?= $(if $(filter ka10,$(DAIMOS_MACHINE)),kcc,gcc)
WALL_CLOCK_HZ ?= 60
override MONITORFS_MRES_ENABLED := 1
MONITORFS_MODE_STAMP = ${BUILD}/.monitorfs-v18-mode-${MONITORFS_MRES_ENABLED}

${MONITORFS_MODE_STAMP}:
	@mkdir -p ${BUILD}
	@rm -f ${BUILD}/.monitorfs-v18-mode-0 ${BUILD}/.monitorfs-v18-mode-1
	@touch $@
CC = ${COMPILER}
KCCFLAGS ?= -Pgnu99 -O -x=pdp6 -m=gas
GCCFLAGS ?= -std=gnu99 -Os -march=pdp6 -mcpu=pdp6
CFLAGS ?=
PDP10_CC != cc="${CC}"; case "$$cc" in kcc) echo "kcc" ;; gcc) echo "${PDP10_GCC}" ;; *) echo "$$cc" ;; esac
PDP10_CFLAGS != cc="${CC}"; case "$$cc" in kcc) echo "${KCCFLAGS}" ;; gcc) echo "${GCCFLAGS}" ;; *) echo "${CFLAGS}" ;; esac
PDP10_CC_DEP != set -- ${PDP10_CC}; command -v "$$1" 2>/dev/null || echo "$$1"
ifeq ($(CC),gcc)
PDP10_CC1_DEP != "$(PDP10_GCC)" -print-prog-name=cc1
PDP10_CC_DEP += $(PDP10_CC1_DEP)
endif
# Switching compiler must invalidate generated code, regardless of mtime.
COMPILER_STAMP = $(BUILD)/.compiler-v326-$(notdir $(CC))
$(COMPILER_STAMP):
	@mkdir -p "$(BUILD)"
	@rm -f "$(BUILD)"/.compiler-v326-*
	@touch "$@"
MKBOOTBANNER ?= mkbootbanner
MKBOOTBANNER_DEP != command -v "${MKBOOTBANNER}" 2>/dev/null || echo "${MKBOOTBANNER}"
KINIT_DEBUG ?= 0
KINIT_STACK_RESERVE_WORDS ?= 0400
KINIT_STACK_WATERMARK ?= 0
KINIT_STACK_MODE_STAMP = ${BUILD}/.kinit-stack-v655-${KINIT_STACK_RESERVE_WORDS}-${KINIT_STACK_WATERMARK}

${KINIT_STACK_MODE_STAMP}:
	@mkdir -p ${BUILD}
	@rm -f ${BUILD}/.kinit-stack-v655-*
	@touch $@
KINIT_BADMAP ?= 1
KINIT_FULL ?= 1
KINIT_DRM_ENABLED ?= $(KINIT_FULL)
KINIT_TAPE_BOOT ?= $(KINIT_FULL)
KINIT_TAPE_MODE_STAMP = ${BUILD}/.kinit-tape-v20-mode-${KINIT_TAPE_BOOT}

${KINIT_TAPE_MODE_STAMP}:
	@mkdir -p ${BUILD}
	@rm -f ${BUILD}/.kinit-tape-v20-mode-0 ${BUILD}/.kinit-tape-v20-mode-1
	@touch $@
D6FS_FS_ENABLED ?= 1
BLOCKSET_FS_ENABLED ?= 1
PROC_BOOT_USERS ?= 1
PROC_STACK_WATERMARK ?= 0
PROC_STACK_MODE_STAMP = ${BUILD}/.proc-stack-v1999-${PROC_STACK_WATERMARK}
ifneq ($(PROC_STACK_WATERMARK),0)
ifneq ($(PROC_STACK_WATERMARK),1)
$(error PROC_STACK_WATERMARK must be 0 or 1)
endif
endif
${PROC_STACK_MODE_STAMP}:
	@mkdir -p ${BUILD}
	@rm -f ${BUILD}/.proc-stack-v1999-*
	@touch $@
PROC_SWAP_VERIFY_PURE ?= 0
DAIMOS_PURE_MRES_ENABLED ?= 0
ifneq ($(filter $(DAIMOS_PURE_MRES_ENABLED),0 1),$(DAIMOS_PURE_MRES_ENABLED))
$(error DAIMOS_PURE_MRES_ENABLED must be 0 or 1)
endif
DAIMOS_SWAPLESS_ONLY_V1668 ?= 0
ifneq ($(filter $(DAIMOS_SWAPLESS_ONLY_V1668),0 1),$(DAIMOS_SWAPLESS_ONLY_V1668))
$(error DAIMOS_SWAPLESS_ONLY_V1668 must be 0 or 1)
endif
DAIMOS_PBM_V1667 ?= 0
ifneq ($(filter $(DAIMOS_PBM_V1667),0 1),$(DAIMOS_PBM_V1667))
$(error DAIMOS_PBM_V1667 must be 0 or 1)
endif
ifeq ($(DAIMOS_PBM_V1667),1)
ifneq ($(DAIMOS_PURE_MRES_ENABLED),1)
$(error DAIMOS_PBM_V1667 requires PURE MRES enabled)
endif
endif
# Experimental directory-bitmap package; never select the historical
# interleaved codec or the disk-swap backend in this profile.
DAIMOS_PBM_DIRECTORY_V1983 ?= 0
# Separately staged directory FULL idle rollback; RAW/default unchanged.
DAIMOS_PBM_IDLE_RECOVER_V1990 ?= 0
ifneq ($(filter $(DAIMOS_PBM_IDLE_RECOVER_V1990),0 1),$(DAIMOS_PBM_IDLE_RECOVER_V1990))
$(error DAIMOS_PBM_IDLE_RECOVER_V1990 must be 0 or 1)
endif
ifeq ($(DAIMOS_PBM_IDLE_RECOVER_V1990),1)
ifneq ($(DAIMOS_PBM_DIRECTORY_V1983),1)
$(error idle directory recovery requires DAIMOS_PBM_DIRECTORY_V1983=1)
endif
endif
# Staged dirty DROP recovery requires the directory idle service.
DAIMOS_PBM_DIRTY_DROP_V1993 ?= 0
ifneq ($(filter $(DAIMOS_PBM_DIRTY_DROP_V1993),0 1),$(DAIMOS_PBM_DIRTY_DROP_V1993))
$(error DAIMOS_PBM_DIRTY_DROP_V1993 must be 0 or 1)
endif
ifeq ($(DAIMOS_PBM_DIRTY_DROP_V1993),1)
ifneq ($(DAIMOS_PBM_IDLE_RECOVER_V1990),1)
$(error dirty DROP recovery requires DAIMOS_PBM_IDLE_RECOVER_V1990=1)
endif
endif
ifneq ($(filter $(DAIMOS_PBM_DIRECTORY_V1983),0 1),$(DAIMOS_PBM_DIRECTORY_V1983))
$(error DAIMOS_PBM_DIRECTORY_V1983 must be 0 or 1)
endif
ifeq ($(DAIMOS_PBM_DIRECTORY_V1983),1)
ifneq ($(DAIMOS_PURE_MRES_ENABLED):$(DAIMOS_SWAPLESS_ONLY_V1668):$(DAIMOS_PBM_V1667):$(KINIT_TAPE_BOOT),1:1:0:1)
$(error directory bitmap requires strict swapless TSFS PURE and no v1667)
endif
endif

KINIT_PURE_MODE_STAMP = ${BUILD}/.pure-mres-mode-v1611-${DAIMOS_PURE_MRES_ENABLED}-${DAIMOS_PBM_V1667}-${DAIMOS_SWAPLESS_ONLY_V1668}-${DAIMOS_PBM_DIRECTORY_V1983}-${DAIMOS_PBM_IDLE_RECOVER_V1990}-${DAIMOS_PBM_DIRTY_DROP_V1993}
${KINIT_PURE_MODE_STAMP}:
	@mkdir -p ${BUILD}
	@rm -f ${BUILD}/.pure-mres-mode-v1611-*
	@touch $@
VM_BACKEND ?= pdp6
# Source selection is a compile/link-time choice, never runtime dispatch.
# KA10 shares the aligned contiguous VM representation.
include arch/pdp6_source_map_v1605.mk
MACHINE_STAMP = ${BUILD}/.machine-${DAIMOS_MACHINE}
ifneq ($(filter-out ${MACHINE_STAMP},$(wildcard ${BUILD}/.machine-*)),)
$(error BUILD belongs to another machine; use a separate directory)
endif
ifeq ($(DAIMOS_MACHINE),ka10)
ifeq ($(wildcard ${MACHINE_STAMP}),)
ifneq ($(wildcard ${BUILD}/*.s),)
$(error KA10 requires an empty or KA10-marked BUILD directory)
endif
endif
endif
${MACHINE_STAMP}:
	@mkdir -p ${BUILD}
	@touch $@

VM_BACKEND_C = proc/vm_${VM_BACKEND}.c
VM_BACKEND_H = proc/vm_${VM_BACKEND}.h
VM_BACKEND_FIXED = proc/vm_${VM_BACKEND}.s
VM_SWAP_C = proc/vm_${VM_BACKEND}_swap.c
VERSION_FILE = ${PROJECT_ROOT}/VERSION
DAIMON_VERSION != cat ${VERSION_FILE}
INCLUDES = -I. -Iboot -Icore -Idrivers -Ifs -Iipc -Imm -Imodules -Iproc -Istorage -I${PDP10_PREFIX}/include

KERNEL_HEADERS = boot/kinit.h \
	boot/root_select.h \
	boot/tsfs_boot.h \
	core/kcore.h \
	core/kcore_pi.h \
	drivers/card.h \
	drivers/clk.h \
	drivers/cty.h \
	drivers/dcs.h \
	drivers/dpy.h \
	drivers/dsk270.h \
	drivers/drm236.h \
	drivers/ge.h \
	drivers/ocnsls.h \
	drivers/pt.h \
	drivers/lpt.h \
	drivers/pclk.h \
	drivers/slv.h \
	drivers/tty.h \
	drivers/wcnsls.h \
	fs/d6fs.h \
	boot/d6fs_boot.h \
	fs/d6fs_provider.h \
	fs/monitorfs.h \
	fs/dtfs.h \
	fs/dtfs_media.h \
	fs/tsfs.h \
	fs/file.h \
	fs/fs_mres.h \
	fs/memfs.h \
	fs/vfs.h \
	ipc/pipe.h \
	mm/mm.h \
	mm/mm_internal.h \
	mm/mres.h \
	mm/mres_reloc.h \
	modules/module.h \
	modules/module_runtime.h \
	proc/exec.h \
	proc/mach_user.h \
	proc/proc.h \
	proc/proc_swap.h \
	proc/syscall.h \
	proc/vm.h \
	${VM_BACKEND_H} \
	storage/blockset.h \
	storage/badmap.h \
	storage/blockset_boot.h \
	storage/blockset_layout.h \
	storage/blockset_mres.h \
	storage/auxstore.h \
	storage/bcache.h \
	storage/bstore.h \
	storage/fs_backing.h \
	storage/logstore.h \
	storage/storage.h

KINIT_SRCS = boot/kinit.c \
        boot/vfs_mount_slab_v4.c \
        boot/vfs_mount_capacity_v1.c \
        fs/vfs_mount_layout_v3.c \
	boot/kinit_diag.c \
	modules/module_minit.c \
	boot/kinit_boot.c \
	boot/root_select.c \
	boot/tsfs_boot.c \
	boot/d6fs_boot.c \
	boot/d6fs_super_boot.c \
	storage/blockset_boot.c \
	storage/auxstore_boot.c \
	storage/logstore_boot.c \
	storage/logstore.c \
	proc/proc_boot.c \
	proc/proc_swap_boot.c

KINIT_C_ASM = $(BUILD)/kinit.s \
        $(BUILD)/vfs_mount_slab_v4.s \
        $(BUILD)/vfs_mount_capacity_v1.s \
        $(BUILD)/vfs_mount_layout_v3.s \
	$(BUILD)/kinit_diag.s \
	$(BUILD)/module_minit.s \
	$(BUILD)/kinit_boot.s \
	$(BUILD)/root_select.s \
	$(BUILD)/tsfs_boot.s \
	$(BUILD)/d6fs_boot.s \
	$(BUILD)/d6fs_super_boot.s \
	$(BUILD)/blockset_boot.s \
	$(BUILD)/auxstore_boot.s \
	$(BUILD)/logstore_boot.s \
	$(BUILD)/logstore.s \
	$(BUILD)/proc_boot.s \
	$(BUILD)/proc_swap_boot.s

KINIT_LATE_SRCS = proc/proc_late.c \
	mm/mm_boot.c \
	boot/kinit_late.c

KINIT_LATE_C_ASM = $(BUILD)/proc_late.s \
	$(BUILD)/mm_boot.s \
	$(BUILD)/kinit_late.s

KINIT_FIXED_SRCS = ${DAIMOS_CPU_KINIT_IO_SOURCE} \
	modules/module_io.s \
	${DAIMOS_CPU_KINIT_LATE_SOURCE} \
	boot/kinit_late_end.s

KINIT_ASM = ${KINIT_C_ASM} ${KINIT_LATE_C_ASM} ${BUILD}/kinit_io_pdp6.s ${BUILD}/module_io.s ${BUILD}/bootbanner_generated.s ${BUILD}/kinit_late_begin_pdp6.s ${BUILD}/kinit_late_end.s

KCORE_C_SRCS = proc/proc.c \
	fs/file.c \
	drivers/wall_clock.c

KCORE_C_ASM = $(BUILD)/proc.s \
	$(BUILD)/file.s \
	$(BUILD)/wall_clock.s

KCORE_VM_ASM = $(BUILD)/vm_backend.s \
	$(BUILD)/proc_swap.s

PDP10_CC_ASM = ${KINIT_C_ASM} ${KINIT_LATE_C_ASM} ${KCORE_C_ASM} \
	${BUILD}/exec.s ${BUILD}/module_runtime.s ${KCORE_VM_ASM} \
	${BUILD}/dtfs.s ${BUILD}/tsfs.s

${PDP10_CC_ASM}: ${PDP10_CC_DEP} $(COMPILER_STAMP)

KCORE_FIXED_SRCS = core/ret.s \
	drivers/dsk270.s \
	drivers/drm236.s \
	${DAIMOS_CPU_KFMT_SOURCE} \
	core/s6rec.s \
	fs/vfs.s \
	fs/fs_mres.s \
	fs/tsfs_runtime.s \
	fs/file_runtime.s \
	ipc/pipe.s \
	${DAIMOS_CPU_PROCESS_SOURCE} \
	proc/proc_run.s \
	drivers/device_state.s \
	proc/syscall_info.s \
	drivers/pclk.s \
	drivers/lpt_io.s \
	${DAIMOS_CPU_SYSCALL_SOURCE} \
	${DAIMOS_CPU_TRAP_SOURCE} \
	${DAIMOS_CPU_PI_SOURCE} \
	storage/backstore.s \
	${DAIMOS_CPU_BCACHE_SOURCE} \
	storage/storage_router.s \
	core/kcore_end.s

KCORE_FIXED_ASM = $(BUILD)/d6block_fixed_v1458.s \
	$(BUILD)/exec.s \
	$(BUILD)/d6block_v1458.s \
	$(BUILD)/mm.s \
	$(BUILD)/proc.s \
	$(BUILD)/backstore.s \
	$(BUILD)/file.s \
	$(BUILD)/wall_clock.s \
	$(BUILD)/vm_backend.s \
	$(BUILD)/proc_swap.s \
	$(BUILD)/ret.s \
	$(BUILD)/dsk270.s \
	$(BUILD)/drm236.s \
	$(BUILD)/kfmt_pdp6.s \
	$(BUILD)/s6rec.s \
	$(BUILD)/vfs.s \
	$(BUILD)/fs_mres.s \
	$(BUILD)/tsfs_runtime.s \
	$(BUILD)/file_runtime.s \
	$(BUILD)/pipe.s \
	$(BUILD)/monitorfs_runtime.s \
	$(BUILD)/proc_pdp6.s \
	$(BUILD)/proc_run.s \
	$(BUILD)/device_state.s \
	$(BUILD)/syscall_info.s \
	$(BUILD)/pclk.s \
	$(BUILD)/lpt_io.s \
	$(BUILD)/syscall_dispatch_pdp6.s \
	$(BUILD)/mach_user_pdp6.s \
	$(BUILD)/vm_backend_pdp6.s \
	$(BUILD)/kcore_pi_pdp6.s \
	$(BUILD)/bcache_pdp6.s \
	$(BUILD)/storage_router.s \
	$(BUILD)/kcore_end.s
KCORE_FIXED_ASM += $(BUILD)/proc_swap_entry_v481.s

MRES_C_SRCS = fs/tsfs.c

MRES_C_ASM = $(BUILD)/dpy_text.s \
	$(BUILD)/tsfs.s

MRES_FIXED_SRCS = fs/d6fs_validate.s \
	fs/d6fs_provider_namespace_pdp6.s \
	fs/memfs_data_pdp6.s \
	fs/memfs_snapshot_pdp6.s \
	drivers/cty_io.s \
	drivers/clk_io.s \
	drivers/ptr_io.s \
	drivers/ptp_io.s \
	drivers/cr_io.s \
	drivers/cp_io.s \
	storage/blockset_dispatch.s \
	storage/badmap_dispatch.s \
	storage/fs_backing.s \
	storage/logstore_runtime.s \
	drivers/dcs_io.s \
	drivers/ge_io.s \
	drivers/dpy_io.s \
	drivers/tty_io.s \
	fs/dtfs_runtime.s \
	fs/tsfs_runtime.s \
	fs/memfs_runtime.s \
	fs/d6fs_runtime.s \
	drivers/wcnsls_io.s \
	drivers/ocnsls_io.s \
	drivers/dsk_io.s \
	drivers/drm236_io.s \
	drivers/rm10_io_v1970.s \
	drivers/tape_io.s \
	drivers/slv_io.s

MRES_ASM = $(BUILD)/dtfs.s \
	$(BUILD)/tsfs.s \
	$(BUILD)/d6fs_provider.s \
	$(BUILD)/dpy_text.s \
	$(BUILD)/memfs_data.s \
	$(BUILD)/memfs_snapshot.s \
	$(BUILD)/d6fs_validate.s \
	$(BUILD)/cty_io.s \
	$(BUILD)/clk_io.s \
	$(BUILD)/ptr_io.s \
	$(BUILD)/ptp_io.s \
	$(BUILD)/cr_io.s \
	$(BUILD)/cp_io.s \
	$(BUILD)/blockset_dispatch.s \
	$(BUILD)/badmap_dispatch.s \
	$(BUILD)/fs_backing.s \
	$(BUILD)/logstore_runtime.s \
	$(BUILD)/dcs_io.s \
	$(BUILD)/ge_io.s \
	$(BUILD)/dpy_io.s \
	$(BUILD)/tty_io.s \
	$(BUILD)/dtfs_runtime.s \
	$(BUILD)/tsfs_runtime.s \
	$(BUILD)/memfs_runtime.s \
	$(BUILD)/d6fs_runtime.s \
	$(BUILD)/wcnsls_io.s \
	$(BUILD)/ocnsls_io.s \
	$(BUILD)/dsk_io.s \
	$(BUILD)/drm236_io.s \
	$(BUILD)/tape_io.s \
	$(BUILD)/slv_io.s

.PHONY: kinit kcore clean

kinit: ${MACHINE_STAMP} ${KINIT_ASM}

kcore: ${MACHINE_STAMP} ${KCORE_FIXED_ASM} ${MRES_ASM} ${BUILD}/proc_swap_mres_v481.s
kcore: ${BUILD}/backstore_entry_v484.s ${BUILD}/backstore_mres_v484.s
${BUILD}/backstore_entry_v484.s: storage/backstore_entry_v484.s
	@mkdir -p ${BUILD}
	cp $< $@
${BUILD}/backstore_mres_v484.s: storage/backstore.s Makefile
	@mkdir -p ${BUILD}
	# Export the existing read-only bitmap verifier through SWAP.
	sed '/^[[:space:]]*\.bss[[:space:]]*$$/,$$d' $< | \
	  sed -e 's/\<backstore_bitmap_words\>/backstore_mres_bitmap_words_v484/g' \
	      -e 's/\<backstore_init\>/backstore_mres_init_v484/g' \
	      -e 's/\<backstore_alloc\>/backstore_mres_alloc_v484/g' \
	      -e 's/\<backstore_free\>/backstore_mres_free_v484/g' \
	      -e 's/\<backstore_verify_allocated_v795\>/backstore_mres_verify_allocated_v880/g' > $@

${KINIT_C_ASM} ${KINIT_LATE_C_ASM}: ${KINIT_SRCS} ${KINIT_LATE_SRCS} ${KERNEL_HEADERS} ${VERSION_FILE} ${MONITORFS_MODE_STAMP} ${KINIT_TAPE_MODE_STAMP} ${KINIT_STACK_MODE_STAMP} ${KINIT_PURE_MODE_STAMP} ${PROC_STACK_MODE_STAMP}
	@mkdir -p ${BUILD}
	@base=`basename "$@" .s`; src=; for d in boot core drivers fs ipc mm modules proc storage; do if test -f "$$d/$$base.c"; then src="$$d/$$base.c"; break; fi; done; test -n "$$src"; debug=; if test "${KINIT_DEBUG}" = 1; then debug=-DKINIT_DEBUG; fi; ${PDP10_CC} ${PDP10_CFLAGS} ${DAIMOS_CPU_CFLAGS} -DDAIMON_VERSION_TEXT='"V${DAIMON_VERSION}  "' -DKINIT_STACK_RESERVE_WORDS=${KINIT_STACK_RESERVE_WORDS} -DKINIT_STACK_WATERMARK=${KINIT_STACK_WATERMARK} -DKINIT_BADMAP=${KINIT_BADMAP} -DKINIT_FULL=${KINIT_FULL} -DKINIT_DRM_ENABLED=${KINIT_DRM_ENABLED} -DKINIT_TAPE_BOOT=${KINIT_TAPE_BOOT} -DMONITORFS_MRES_ENABLED=${MONITORFS_MRES_ENABLED} -DD6FS_FS_ENABLED=${D6FS_FS_ENABLED} -DDAIMOS_PURE_MRES_ENABLED=${DAIMOS_PURE_MRES_ENABLED} -DDAIMOS_SWAPLESS_ONLY_V1668=${DAIMOS_SWAPLESS_ONLY_V1668} -DBLOCKSET_FS_ENABLED=${BLOCKSET_FS_ENABLED} -DPROC_BOOT_USERS=${PROC_BOOT_USERS} -DPROC_STACK_WATERMARK=${PROC_STACK_WATERMARK} $$debug ${INCLUDES} -S "$$src" -o "$@"

${BUILD}/bootbanner_generated.s: ${VERSION_FILE} ${MKBOOTBANNER_DEP}
	@mkdir -p ${BUILD}
	${MKBOOTBANNER} -v '${DAIMON_VERSION}' -o $@

${KCORE_C_ASM}: ${KCORE_C_SRCS} ${KERNEL_HEADERS}
	@mkdir -p ${BUILD}
	@base=`basename "$@" .s`; src=; extra=; for d in boot core drivers fs ipc mm modules proc storage; do if test -f "$$d/$$base.c"; then src="$$d/$$base.c"; break; fi; done; test -n "$$src"; if test "$$base" = wall_clock; then extra="-DWALL_CLOCK_HZ=${WALL_CLOCK_HZ} -Dwall_clock_set=softclock_mres_set"; fi; ${PDP10_CC} ${PDP10_CFLAGS} -DPROC_BOOT_USERS=${PROC_BOOT_USERS} $$extra ${INCLUDES} -S "$$src" -o "$@"

${BUILD}/mm.s: ${DAIMOS_VM_CONTIG_MM_SOURCE} ${KERNEL_HEADERS}
	@mkdir -p ${BUILD}
	cp ${DAIMOS_VM_CONTIG_MM_SOURCE} $@


${BUILD}/d6block_fixed_v1458.s: ../stand/pdp6/common/block_decompressor_v1458.inc arch/pdp6_source_map_v1605.mk arch/ka10_lowcore_v1968.s
	@mkdir -p ${BUILD}
ifeq ($(DAIMOS_MACHINE),ka10)
	cat $< arch/ka10_lowcore_v1968.s > $@
else
	cp $< $@
endif

${BUILD}/exec.s: ${DAIMOS_CPU_EXEC_LOW_SOURCE} proc/exec_load.s ${KERNEL_HEADERS}
	@mkdir -p ${BUILD}
	cat ${DAIMOS_CPU_EXEC_LOW_SOURCE} proc/exec_load.s > $@

${BUILD}/d6block_v1458.s: core/d6block_vfs_fixed_v1458.s
	@mkdir -p ${BUILD}
	cp core/d6block_vfs_fixed_v1458.s $@

${BUILD}/module_runtime.s: modules/module_runtime.c ${DAIMOS_CPU_MODULE_RUNTIME_SOURCE} ${KERNEL_HEADERS}
	@mkdir -p ${BUILD}
	${PDP10_CC} ${PDP10_CFLAGS} -DPROC_BOOT_USERS=${PROC_BOOT_USERS} ${INCLUDES} -S modules/module_runtime.c -o $@.c
	cat $@.c ${DAIMOS_CPU_MODULE_RUNTIME_SOURCE} > $@
	rm -f $@.c

${BUILD}/vm_backend.s: ${KERNEL_HEADERS} $(if $(filter pdp6,${VM_BACKEND}),,${VM_BACKEND_C})
	@mkdir -p ${BUILD}
	@if test "${VM_BACKEND}" = pdp6; then printf ' .text\n' > $@; else ${PDP10_CC} ${PDP10_CFLAGS} -DPROC_BOOT_USERS=${PROC_BOOT_USERS} ${INCLUDES} -S ${VM_BACKEND_C} -o $@; fi

${BUILD}/proc_swap.s: ${VM_SWAP_C} ${DAIMOS_VM_SWAP_SOURCE} ${DAIMOS_VM_BACKING_SOURCE} proc/proc_storage_runtime_v30.s proc/proc_pure_attach.c proc/proc_storage_map_v28.h ${KERNEL_HEADERS}
	@mkdir -p ${BUILD}
	${PDP10_CC} ${PDP10_CFLAGS} -DPROC_BOOT_USERS=${PROC_BOOT_USERS} \
	    -DPROC_SWAP_VERIFY_PURE=${PROC_SWAP_VERIFY_PURE} \
	    ${INCLUDES} -S ${VM_SWAP_C} -o $@.c
	{ cat $@.c; printf '%s\n' '.equ PROC_SWAP_TEXT_SHIFT,026' \
	  '.equ PROC_SWAP_TEXT_MASK,037777' '.equ PROC_SWAP_MOUNT_SHIFT,022' \
	  '.equ PROC_SWAP_BACKING_OFFSET,0506' '.equ EXEC_DXR_F_COMPRESSED,0100000' \
	  '.equ EXEC_USER_ORIGIN,020'; \
	  cat ${DAIMOS_VM_BACKING_SOURCE} proc/proc_storage_runtime_v30.s; } > $@
	rm -f $@.c

${BUILD}/proc_swap_mres_v481.s: ${DAIMOS_VM_SWAP_SOURCE}
	@mkdir -p ${BUILD}
	{ printf '.equ PROC_SWAP_VERIFY_PURE,%s\n' '${PROC_SWAP_VERIFY_PURE}'; \
	  cat ${DAIMOS_VM_SWAP_SOURCE}; } > $@
MRES_ASM += $(BUILD)/proc_swap_mres_v481.s

# v1612: PURE MRES is a *separate* compile-time PDP-6 service.
# Its source transactions do not add a single fixed KCORE word.
ifeq ($(DAIMOS_PURE_MRES_ENABLED),1)
MRES_ASM += $(BUILD)/proc_pure_service_v1612.s \
    $(BUILD)/proc_pure_drop_v1611.s \
    $(BUILD)/proc_pure_prefix_v1611.s \
    $(BUILD)/proc_pure_full_v1611.s
# The kcore target's prerequisites were expanded before these late rules.
# Explicitly include every new generated source in that target.
kcore: $(BUILD)/proc_pure_service_v1612.s \
    $(BUILD)/proc_pure_drop_v1611.s \
    $(BUILD)/proc_pure_prefix_v1611.s \
    $(BUILD)/proc_pure_full_v1611.s
endif

$(BUILD)/proc_pure_service_v1612.s: $(DAIMOS_VM_PURE_SERVICE_SOURCE) $(KERNEL_HEADERS) $(KINIT_PURE_MODE_STAMP) proc/proc_pure_full_escrow_v1989.h $(PDP10_CC_DEP) $(COMPILER_STAMP)
	@mkdir -p $(BUILD)
	$(PDP10_CC) $(PDP10_CFLAGS) -DDAIMOS_PBM_V1667=$(DAIMOS_PBM_V1667) $(PBM_SERVICE_FLAGS_V1983) $(INCLUDES) -S $< -o $@

ifeq ($(DAIMOS_PBM_DIRECTORY_V1983),1)
PBM_SERVICE_FLAGS_V1983 = -DDAIMOS_PBM_COMMIT_V1979=1 -DDAIMOS_PBM_RESTORE_V1980=1
PBM_DROP_FLAGS_V1983 = -DDAIMOS_PBM_PREFIX_V1978=1 -DDAIMOS_PBM_COMMIT_V1979=1 -DDAIMOS_PBM_PLACE_V1985=1
PBM_FULL_FLAGS_V1983 = -DDAIMOS_PBM_RESTORE_V1980=1 -DDAIMOS_PBM_TERM_V1982=1 -DDAIMOS_PBM_PLACE_V1985=1
PBM_VM_PREFIX_V1983 = .equ DAIMOS_PBM_VM_TERM_V1982,1
ifeq ($(DAIMOS_PBM_IDLE_RECOVER_V1990),1)
PBM_SERVICE_FLAGS_V1983 += -DDAIMOS_PBM_FULL_ESCROW_V1989=1 -DDAIMOS_PBM_IDLE_RECOVER_V1990=1
PBM_FULL_FLAGS_V1983 += -DDAIMOS_PBM_FULL_ESCROW_V1989=1 -DDAIMOS_PBM_IDLE_RECOVER_V1990=1
endif
ifeq ($(DAIMOS_PBM_DIRTY_DROP_V1993),1)
PBM_DROP_FLAGS_V1983 += -DDAIMOS_PBM_DIRTY_DROP_V1993=1
PBM_SERVICE_FLAGS_V1983 += -DDAIMOS_PBM_DIRTY_DROP_V1993=1
endif
kcore: $(BUILD)/proc_pure_bitmap_directory_v1977.s
$(BUILD)/proc_pure_bitmap_directory_v1977.s: proc/proc_pure_bitmap_directory_v1977.c $(KERNEL_HEADERS) $(PDP10_CC_DEP) $(COMPILER_STAMP)
	@mkdir -p $(BUILD)
	$(PDP10_CC) $(PDP10_CFLAGS) $(INCLUDES) -S $< -o $@
endif

# Source-linked opt-in bitmap MRES helpers. The fixed kernel and the
# default PURE MRES contain none of these code words.
ifeq ($(DAIMOS_PBM_V1667),1)
MRES_ASM += $(BUILD)/proc_pure_term_v1667.s \
    $(BUILD)/proc_pure_bitmap_terminal_v1667.s \
    $(BUILD)/proc_pure_bitmap_restore_v1667.s \
    $(BUILD)/proc_pure_bitmap_decode_v1667.s
kcore: $(BUILD)/proc_pure_term_v1667.s \
    $(BUILD)/proc_pure_bitmap_terminal_v1667.s \
    $(BUILD)/proc_pure_bitmap_restore_v1667.s \
    $(BUILD)/proc_pure_bitmap_decode_v1667.s

$(BUILD)/proc_pure_term_v1667.s: proc/proc_pure_term_v1667.c $(KERNEL_HEADERS) $(PDP10_CC_DEP) $(COMPILER_STAMP)
	@mkdir -p $(BUILD)
	$(PDP10_CC) $(PDP10_CFLAGS) -DDAIMOS_PBM_V1667=1 $(INCLUDES) -S $< -o $@

$(BUILD)/proc_pure_bitmap_terminal_v1667.s: proc/proc_pure_bitmap_terminal_v1661.c $(KERNEL_HEADERS) $(PDP10_CC_DEP) $(COMPILER_STAMP)
	@mkdir -p $(BUILD)
	$(PDP10_CC) $(PDP10_CFLAGS) -DDAIMOS_PURE_BITMAP_TERMINAL_V1661=1 $(INCLUDES) -S $< -o $@

$(BUILD)/proc_pure_bitmap_restore_v1667.s: proc/proc_pure_bitmap_restore_v1664.c $(KERNEL_HEADERS) $(PDP10_CC_DEP) $(COMPILER_STAMP)
	@mkdir -p $(BUILD)
	$(PDP10_CC) $(PDP10_CFLAGS) -DDAIMOS_PBR_V1664=1 -DDAIMOS_PBM_V1667=1 $(INCLUDES) -S $< -o $@

$(BUILD)/proc_pure_bitmap_decode_v1667.s: proc/proc_pure_bitmap_decode_v1660.c $(KERNEL_HEADERS) $(PDP10_CC_DEP) $(COMPILER_STAMP)
	@mkdir -p $(BUILD)
	$(PDP10_CC) $(PDP10_CFLAGS) -DDAIMOS_PURE_BITMAP_DECODE_V1660=1 $(INCLUDES) -S $< -o $@
endif

$(BUILD)/proc_pure_drop_v1611.s: proc/proc_pure_ram_v1381.c $(KERNEL_HEADERS) $(KINIT_PURE_MODE_STAMP) $(PDP10_CC_DEP) $(COMPILER_STAMP)
	@mkdir -p $(BUILD)
	$(PDP10_CC) $(PDP10_CFLAGS) -DDAIMOS_SWAPLESS_PURE_RAM_V1381=1 \
	    -DDAIMOS_PURE_DROP_ONLY_V1611=1 $(PBM_DROP_FLAGS_V1983) $(INCLUDES) -S $< -o $@

$(BUILD)/proc_pure_prefix_v1611.s: proc/proc_pure_restore_v1384.c $(KERNEL_HEADERS) $(PDP10_CC_DEP) $(COMPILER_STAMP)
	@mkdir -p $(BUILD)
	$(PDP10_CC) $(PDP10_CFLAGS) -DDAIMOS_SWAPLESS_PREFIX_V1384=1 \
	    $(INCLUDES) -S $< -o $@

$(BUILD)/proc_pure_full_v1611.s: proc/proc_pure_ram_restore_v1391.c $(KERNEL_HEADERS) $(KINIT_PURE_MODE_STAMP) proc/proc_pure_full_escrow_v1989.h $(PDP10_CC_DEP) $(COMPILER_STAMP)
	@mkdir -p $(BUILD)
	$(PDP10_CC) $(PDP10_CFLAGS) -DDAIMOS_PURE_FULL_V1391=1 $(PBM_FULL_FLAGS_V1983) \
	    $(INCLUDES) -S $< -o $@

${BUILD}/proc_swap_entry_v481.s: proc/proc_swap_entry_v481.s
	@mkdir -p ${BUILD}
	cp $< $@

${BUILD}/vm_backend_pdp6.s: ${VM_BACKEND_FIXED} arch/pdp6_source_map_v1605.mk $(KINIT_PURE_MODE_STAMP)
	@mkdir -p ${BUILD}
	{ printf '%s\n' '${DAIMOS_CPU_ASM_PREFIX}' '$(PBM_VM_PREFIX_V1983)'; cat ${VM_BACKEND_FIXED}; } > $@

${BUILD}/dpy_text.s: drivers/dpy_text_control_pdp6.s drivers/dpy_text_blocks_pdp6.s ${KERNEL_HEADERS}
	@mkdir -p ${BUILD}
	cat drivers/dpy_text_control_pdp6.s drivers/dpy_text_blocks_pdp6.s > $@
${BUILD}/memfs_data.s: fs/memfs_data_pdp6.s ${KERNEL_HEADERS}
	@mkdir -p ${BUILD}
	cp fs/memfs_data_pdp6.s $@

${BUILD}/memfs_snapshot.s: fs/memfs_snapshot_pdp6.s ${KERNEL_HEADERS}
	@mkdir -p ${BUILD}
	cp fs/memfs_snapshot_pdp6.s $@

${BUILD}/d6fs_provider.s: fs/d6fs_provider_namespace_pdp6.s fs/d6fs_provider_mutation.s ${KERNEL_HEADERS}
	@mkdir -p ${BUILD}
	cat fs/d6fs_provider_namespace_pdp6.s fs/d6fs_provider_mutation.s > $@

# PDP-6 production builds use native DTFS only.  TENEX/ITS compatibility is
# disabled to keep the resident DECtape filesystem compact.  The target keeps
# the hand-maintained assembly resize implementation independently.
${BUILD}/dtfs.s: Makefile fs/dtfs.c fs/dtfs_chain_walk.s fs/dtfs_resize.s ${KERNEL_HEADERS}
	@mkdir -p ${BUILD}
	${PDP10_CC} ${PDP10_CFLAGS} -DDTFS_ENABLE_TENEX=0 -DDTFS_ENABLE_ITS=0 ${INCLUDES} -S fs/dtfs.c -o $@.c
	@cat $@.c fs/dtfs_chain_walk.s > $@; { echo ".set DTFS_ENABLE_TENEX,0"; echo ".set DTFS_ENABLE_ITS,0"; cat fs/dtfs_resize.s; } >> $@; rm -f $@.c

${BUILD}/tsfs.s: fs/tsfs.c ${KERNEL_HEADERS}
	@mkdir -p ${BUILD}
	${PDP10_CC} ${PDP10_CFLAGS} ${INCLUDES} -S fs/tsfs.c -o $@

${BUILD}/kinit_io_pdp6.s: ${DAIMOS_CPU_KINIT_IO_SOURCE} ${KINIT_STACK_MODE_STAMP} arch/pdp6_source_map_v1605.mk
	@mkdir -p ${BUILD}
	{ printf '%s\n' '${DAIMOS_CPU_ASM_PREFIX}'; echo ".set KINIT_STACK_WATERMARK,${KINIT_STACK_WATERMARK}"; echo ".set KINIT_STACK_RESERVE_WORDS,${KINIT_STACK_RESERVE_WORDS}"; cat ${DAIMOS_CPU_KINIT_IO_SOURCE}; } > $@

${BUILD}/proc_pdp6.s: ${DAIMOS_CPU_PROCESS_SOURCE} arch/pdp6_source_map_v1605.mk ${PROC_STACK_MODE_STAMP}
	@mkdir -p ${BUILD}
	{ printf '%s\n' '${DAIMOS_CPU_ASM_PREFIX}'; echo ".set PROC_STACK_WATERMARK,${PROC_STACK_WATERMARK}"; echo ".set KINIT_STACK_WATERMARK,${KINIT_STACK_WATERMARK}"; cat ${DAIMOS_CPU_PROCESS_SOURCE}; } > $@

${BUILD}/proc_run.s: proc/proc_run.s ${PROC_STACK_MODE_STAMP}
	@mkdir -p ${BUILD}
	{ echo ".set PROC_STACK_WATERMARK,${PROC_STACK_WATERMARK}"; cat proc/proc_run.s; } > $@

${BUILD}/dtfs_runtime.s: Makefile fs/dtfs_runtime.s fs/dtfs_intent_validate_v1550.s fs/dtfs_v2_mount_exclusive_v1557.s fs/dtfs_intent_mount_gate_v1561.s fs/dtfs_intent_first_write_v1553.s fs/dtfs_intent_owned_arm_v1552.s fs/dtfs_intent_arm_v1551.s fs/dtfs_intent_verify_v1554.s fs/dtfs_intent_clean_v1566.s fs/dtfs_intent_mount_seal_v1566.s
	@mkdir -p ${BUILD}
	@{ echo ".set DTFS_ENABLE_TENEX,0"; echo ".set DTFS_ENABLE_ITS,0"; echo ".set DTFS_ENABLE_FOREIGN,0"; cat fs/dtfs_runtime.s fs/dtfs_intent_validate_v1550.s fs/dtfs_v2_mount_exclusive_v1557.s fs/dtfs_intent_mount_gate_v1561.s fs/dtfs_intent_first_write_v1553.s fs/dtfs_intent_owned_arm_v1552.s fs/dtfs_intent_arm_v1551.s fs/dtfs_intent_verify_v1554.s fs/dtfs_intent_clean_v1566.s fs/dtfs_intent_mount_seal_v1566.s; } > $@

COPY_ASM_SRCS = core/ret.s \
	fs/monitorfs_dispatch_v14.s \
	drivers/dsk270.s \
	drivers/drm236.s \
	${DAIMOS_CPU_KFMT_SOURCE} \
	core/s6rec.s \
	fs/vfs.s \
	fs/fs_mres.s \
	fs/tsfs_runtime.s \
	fs/file_runtime.s \
	ipc/pipe.s \
		drivers/device_state.s \
	proc/syscall_info.s \
	drivers/pclk.s \
	drivers/lpt_io.s \
	${DAIMOS_CPU_SYSCALL_SOURCE} \
	${DAIMOS_CPU_TRAP_SOURCE} \
	${DAIMOS_CPU_PI_SOURCE} \
	storage/backstore.s \
	storage/storage_router.s \
	core/kcore_end.s \
	fs/d6fs_validate.s \
	drivers/cty_io.s \
	drivers/clk_io.s \
	drivers/ptr_io.s \
	drivers/ptp_io.s \
	drivers/cr_io.s \
	drivers/cp_io.s \
	storage/blockset_dispatch.s \
	storage/badmap_dispatch.s \
	storage/fs_backing.s \
	storage/logstore_runtime.s \
	drivers/dcs_io.s \
	drivers/ge_io.s \
	drivers/dpy_io.s \
	drivers/tty_io.s \
	fs/memfs_runtime.s \
	fs/d6fs_runtime.s \
	drivers/wcnsls_io.s \
	drivers/ocnsls_io.s \
	drivers/dsk_io.s \
	drivers/drm236_io.s \
	drivers/rm10_io_v1970.s \
	drivers/tape_io.s \
	drivers/slv_io.s \
	modules/module_io.s \
	boot/kinit_late_begin_pdp6.s \
	boot/kinit_late_end.s

COPY_ASM_TARGETS = $(BUILD)/ret.s \
	$(BUILD)/dsk270.s \
	$(BUILD)/drm236.s \
	$(BUILD)/kfmt_pdp6.s \
	$(BUILD)/s6rec.s \
	$(BUILD)/vfs.s \
	$(BUILD)/fs_mres.s \
	$(BUILD)/tsfs_runtime.s \
	$(BUILD)/file_runtime.s \
	$(BUILD)/pipe.s \
	$(BUILD)/device_state.s \
	$(BUILD)/syscall_info.s \
	$(BUILD)/pclk.s \
	$(BUILD)/lpt_io.s \
	$(BUILD)/syscall_dispatch_pdp6.s \
	$(BUILD)/mach_user_pdp6.s \
	$(BUILD)/kcore_pi_pdp6.s \
	$(BUILD)/backstore.s \
	$(BUILD)/bcache_pdp6.s \
	$(BUILD)/storage_router.s \
	$(BUILD)/kcore_end.s \
	$(BUILD)/d6fs_validate.s \
	$(BUILD)/cty_io.s \
	$(BUILD)/clk_io.s \
	$(BUILD)/ptr_io.s \
	$(BUILD)/ptp_io.s \
	$(BUILD)/cr_io.s \
	$(BUILD)/cp_io.s \
	$(BUILD)/blockset_dispatch.s \
	$(BUILD)/badmap_dispatch.s \
	$(BUILD)/fs_backing.s \
	$(BUILD)/logstore_runtime.s \
	$(BUILD)/dcs_io.s \
	$(BUILD)/ge_io.s \
	$(BUILD)/dpy_io.s \
	$(BUILD)/tty_io.s \
	$(BUILD)/memfs_runtime.s \
	$(BUILD)/d6fs_runtime.s \
	$(BUILD)/wcnsls_io.s \
	$(BUILD)/ocnsls_io.s \
	$(BUILD)/dsk_io.s \
	$(BUILD)/drm236_io.s \
	$(BUILD)/tape_io.s \
	$(BUILD)/slv_io.s \
	$(BUILD)/module_io.s \
	$(BUILD)/kinit_late_begin_pdp6.s \
	$(BUILD)/kinit_late_end.s

${COPY_ASM_TARGETS}: ${COPY_ASM_SRCS} arch/pdp6_source_map_v1605.mk
	@mkdir -p ${BUILD}
	@base=`basename "$@"`; src=; for d in boot core drivers fs ipc mm modules proc storage; do if test -f "$$d/$$base"; then src="$$d/$$base"; break; fi; done; test -n "$$src"; if test "$$base" = monitorfs_runtime.s && test "${MONITORFS_MRES_ENABLED}" = 1; then src=fs/monitorfs_dispatch_v14.s; fi; if test "$$base" = drm236_io.s && test "${DAIMOS_MACHINE}" = ka10; then src=drivers/rm10_io_v1970.s; fi; case "$$base" in mach_user_pdp6.s|clk_io.s|module_io.s|dcs_io.s) { printf '%s\n' '${DAIMOS_CPU_ASM_PREFIX}'; cat "$$src"; } > "$@" ;; *) cp "$$src" "$@" ;; esac

${BUILD}/monitorfs_runtime.s: ${MONITORFS_MODE_STAMP} fs/monitorfs_dispatch_v14.s ${KERNEL_HEADERS}
	@mkdir -p ${BUILD}
	cp fs/monitorfs_dispatch_v14.s '$@'

clean:
	rm -rf ${BUILD}
