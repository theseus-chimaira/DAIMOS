PROJECT_ROOT := $(abspath ..)
BUILD_ROOT ?= $(PROJECT_ROOT)/build
USERLAND_BUILD := $(BUILD_ROOT)/userland
PDP10_PREFIX ?= $(HOME)/cross
KCC ?= kcc
# The historical KCC variable names remain recipe aliases; COMPILER selects
# the actual target compiler for every userspace translation unit.
COMPILER ?= $(if $(filter ka10,$(DAIMOS_MACHINE)),kcc,gcc)
PDP10_GCC ?= $(PDP10_PREFIX)/bin/pdp10-dec-none-gcc
GCCFLAGS ?= -std=gnu99 -Os -march=pdp6 -mcpu=pdp6
ifeq ($(COMPILER),gcc)
override KCC = $(PDP10_GCC)
override KCCFLAGS = $(GCCFLAGS)
# Use the same architecture and integer ABI as the compilation.
GCC_LINK_LIB != $(PDP10_GCC) $(GCCFLAGS) -print-libgcc-file-name
ifeq ($(strip $(GCC_LINK_LIB)),)
$(error Cannot locate GCC runtime for $(GCCFLAGS))
endif
ifeq ($(wildcard $(GCC_LINK_LIB)),)
$(error Missing GCC runtime $(GCC_LINK_LIB))
endif
TARGET_LINK_LIBS = $(GCC_LINK_LIB)
GCC_STARTUP_SRC = libc/gcc_startup.s
else ifneq ($(COMPILER),kcc)
$(error COMPILER must be gcc or kcc)
endif
DAS ?= das
DASFLAGS ?= -F
DLINK ?= dlink
DXRCHECK ?= dxrcheck
DARC ?= darc
P10FOLD ?= p10fold
SIXMD_CHECK ?= sixmd-check
KCC_TOOL_DEP != command -v "$(KCC)" 2>/dev/null || echo "$(KCC)"
ifeq ($(COMPILER),gcc)
GCC_CC1_DEP != "$(PDP10_GCC)" -print-prog-name=cc1
KCC_TOOL_DEP += $(GCC_CC1_DEP)
endif
COMPILER_STAMP = $(USERLAND_BUILD)/.compiler-v326-$(COMPILER)
$(COMPILER_STAMP):
	@mkdir -p "$(USERLAND_BUILD)"
	@rm -f "$(USERLAND_BUILD)"/.compiler-v326-*
	@touch "$@"
P10FOLD_TOOL_DEP != command -v "$(P10FOLD)" 2>/dev/null || echo "$(P10FOLD)"
CPPFLAGS = -I$(PROJECT_ROOT)/system/kernel/boot -I$(PROJECT_ROOT)/system/kernel/core -I$(PROJECT_ROOT)/system/kernel/drivers -I$(PROJECT_ROOT)/system/kernel/fs -I$(PROJECT_ROOT)/system/kernel/mm -I$(PROJECT_ROOT)/system/kernel/modules -I$(PROJECT_ROOT)/system/kernel/proc -I$(PROJECT_ROOT)/system/kernel/storage -I$(PROJECT_ROOT)/userland/libc -I$(PROJECT_ROOT)/userland/exec -I$(PDP10_PREFIX)/include
KCCFLAGS ?= -Pgnu99 -O -x=pdp6 -m=gas
KCC_HEADERS = $(wildcard $(PROJECT_ROOT)/userland/libc/*.h) \
	$(wildcard $(PROJECT_ROOT)/userland/edcore/*.h) \
	$(wildcard $(PROJECT_ROOT)/userland/exec/*.h) \
	$(wildcard $(PROJECT_ROOT)/userland/toolchain/*.h) \
	$(wildcard $(PROJECT_ROOT)/userland/dsh/*.h) \
	$(wildcard $(PROJECT_ROOT)/userland/init/*.h) \
	$(wildcard $(PROJECT_ROOT)/userland/login/*.h) \
	$(wildcard $(PROJECT_ROOT)/userland/tsfs/*.h) \
	$(wildcard $(PROJECT_ROOT)/userland/dtfs/*.h) \
	$(wildcard $(PROJECT_ROOT)/userland/logstore/*.h) \
	$(wildcard $(PROJECT_ROOT)/system/kernel/boot/*.h) \
	$(wildcard $(PROJECT_ROOT)/system/kernel/core/*.h) \
	$(wildcard $(PROJECT_ROOT)/system/kernel/drivers/*.h) \
	$(wildcard $(PROJECT_ROOT)/system/kernel/fs/*.h) \
	$(wildcard $(PROJECT_ROOT)/system/kernel/mm/*.h) \
	$(wildcard $(PROJECT_ROOT)/system/kernel/modules/*.h) \
	$(wildcard $(PROJECT_ROOT)/system/kernel/proc/*.h) \
	$(wildcard $(PROJECT_ROOT)/system/kernel/storage/*.h) \
	$(wildcard $(PDP10_PREFIX)/include/*.h)

CHECK_SRCS = dsh/dsh_s6_copy_v257.c libc/u.c libc/text.c libc/s6_getopt-v1.c exec/commands.c exec/standalone.c exec/utility.c exec/utility_standalone.c exec/xargs.c exec/sed.c exec/configctl.c exec/make.c dsh/dsh.c dsh/dsh_interactive.c dsh/dsh_s6.c dsh/dsh_s6_text_v257.c dsh/dsh_lex.c dsh/dsh_postfix_parse_v197.c dsh/dsh_env.c dsh/dsh_exec.c dsh/dsh_init.c init/init.c login/login.c tsfs/tsfs_scan.c tsfs/tsfsprobe.c dtfs/dtfs_probe.c dtfs/dtfsprobe.c logstore/logdrain.c logstore/logcompat.c toolchain/dobj.c toolchain/darc.c toolchain/dlink.c toolchain/objdump.c
CHECK_ASMS = $(CHECK_SRCS:%.c=$(USERLAND_BUILD)/check/%.s) $(USERLAND_BUILD)/check/edcore/edcore_s6.s $(USERLAND_BUILD)/check/edcore/edcore_a7.s $(USERLAND_BUILD)/check/edcore/edcore_line_s6.s $(USERLAND_BUILD)/check/edcore/edcore_line_a7.s
COMMON_C_SRCS = libc/u.c libc/text.c
COMMON_S_SRCS = libc/crt0.s libc/syscall.s libc/syscall_helpers.s $(GCC_STARTUP_SRC)

INIT_PROFILE ?= full
ifneq ($(filter $(INIT_PROFILE),full minimal),$(INIT_PROFILE))
$(error INIT_PROFILE must be full or minimal)
endif
INIT_FEATURE_STAMP_V2 = $(USERLAND_BUILD)/.init-profile-v2-$(INIT_PROFILE)
INIT_C_SRCS = libc/u.c
INIT_SYSCALL_NAMES_V2 = dsys_exit dsys_stat dsys_writechar dsys_run \
        dsys_wait dsys_getpid dsys_sleep dsys_ttyctl
INIT_FEATURE_FLAGS_V2 = -DU_LIBC_CONFIG_V20261211_1 -DU_LIBC_PACKED_ONLY -DU_LIBC_NATIVE_OUTPUT -DULOG_STACK_RECORD_V20261211_3
ifeq ($(INIT_PROFILE),minimal)
INIT_INITTAB_TEXT ?= $(PROJECT_ROOT)/userland/config/inittab.lowmem
INIT_GENERATED_DIR_V4 = $(USERLAND_BUILD)/init/generated-v20261211-4
INIT_GENERATED_HEADER_V4 = $(INIT_GENERATED_DIR_V4)/inittab-generated-v20261211-4.h
INIT_FEATURE_FLAGS_V2 += -Dminimal -I$(INIT_GENERATED_DIR_V4)
else
INIT_C_SRCS += libc/text_direct_v331.c libc/config_s6_v20261211_3.c libc/logevent.c
INIT_SYSCALL_NAMES_V2 += dsys_open dsys_close dsys_read_words dsys_gettime dsys_logctl dsys_storagectl
endif
INIT_C_SRCS += init/init.c
INIT_C_OBJS = $(INIT_C_SRCS:%.c=$(USERLAND_BUILD)/init/%.dobj)
INIT_S_OBJS = $(filter-out %/libc/syscall_helpers.dobj,$(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/init/%.dobj)) \
        $(addprefix $(USERLAND_BUILD)/init/libc/,uint-s6-v1.dobj put-s6-v1.dobj)
ifeq ($(INIT_PROFILE),full)
INIT_S_OBJS += $(addprefix $(USERLAND_BUILD)/init/libc/,s6_find-v1.dobj s6_slice-v1.dobj s6_uint-v1.dobj)
endif
INIT_DXR = $(USERLAND_BUILD)/init.dxr
INIT_MAP = $(USERLAND_BUILD)/init.map

MOUNTALL_C_SRCS = $(COMMON_C_SRCS) init/mountall.c
MOUNTALL_C_OBJS = $(MOUNTALL_C_SRCS:%.c=$(USERLAND_BUILD)/mountall/%.dobj)
MOUNTALL_S_SRCS = $(COMMON_S_SRCS) init/memfs_mount.s
MOUNTALL_S_OBJS = $(MOUNTALL_S_SRCS:%.s=$(USERLAND_BUILD)/mountall/%.dobj)
MOUNTALL_DXR = $(USERLAND_BUILD)/mountall.dxr
MOUNTALL_MAP = $(USERLAND_BUILD)/mountall.map

LOGIN_C_SRCS = $(COMMON_C_SRCS) libc/logevent.c login/login.c
LOGIN_C_OBJS = $(LOGIN_C_SRCS:%.c=$(USERLAND_BUILD)/login/%.dobj)
LOGIN_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/login/%.dobj)
LOGIN_DXR = $(USERLAND_BUILD)/login.dxr
LOGIN_MAP = $(USERLAND_BUILD)/login.map

include dsh/dsh_features.mk

DSH_C_SRCS = libc/u.c libc/text.c libc/s6_getopt-v1.c dsh/dsh_s6.c dsh/dsh_s6_text_v257.c dsh/dsh_lex.c dsh/dsh_postfix_parse_v197.c dsh/dsh_env.c dsh/dsh_heap.c dsh/dsh_exec.c dsh/dsh.c dsh/dsh_interactive.c dsh/dsh_init.c
ifeq ($(DSH_ENABLE_EDITOR),1)
DSH_C_SRCS += edcore/edcore_s6.c edcore/edcore_line_s6.c
endif
ifeq ($(DSH_ENABLE_COMPLETION),1)
DSH_C_SRCS += dsh/dsh_complete_v44.c dsh/dsh_semantic_v193.c libhelp/sixmd-desc-v189.c libhelp/sixmd-bundle-v192.c
endif
ifneq ($(COMPILER),gcc)
DSH_C_SRCS += dsh/dsh_s6_copy_v257.c
endif
DSH_C_OBJS = $(DSH_C_SRCS:%.c=$(USERLAND_BUILD)/dsh/%.dobj)
# Private V297 experiment: keep the original object order and C reference.
# Only the GCC minimal profile selects the native library implementations.
ifeq ($(COMPILER):$(DSH_PROFILE),gcc:minimal)
DSH_C_OBJS := $(patsubst %/libc/s6_getopt-v1.dobj,%/libc/s6_getopt_pdp6_v297.dobj,$(DSH_C_OBJS)) $(USERLAND_BUILD)/dsh/libc/u_s6_truncate_pdp6_v297.dobj
DSH_C_OBJS := $(patsubst %/libc/text.dobj,%/libc/text_direct_v331.dobj,$(DSH_C_OBJS))
DSH_C_OBJS += $(USERLAND_BUILD)/dsh/dsh/dsh_heap_padding_v378.dobj
endif
# Only DSH's required syscall veneers, including its pinned overlays.
# Generate from the shared authoritative assembly, never duplicate UUOs.
DSH_SYSCALL_NAMES = dsys_exit dsys_open dsys_close dsys_chdir \
        dsys_stat dsys_dirread dsys_read_words dsys_write_words \
        dsys_readchar dsys_writechar dsys_dup dsys_run dsys_wait dsys_exec \
        dsys_getpid dsys_procctl dsys_pipe dsys_brk dsys_dup2 dsys_sleep
ifneq ($(DSH_PROFILE),minimal)
DSH_SYSCALL_NAMES += dsys_getcwd dsys_seek
endif
ifeq ($(DSH_ENABLE_COMPLETION),1)
DSH_SYSCALL_NAMES += dsys_procinfo dsys_meminfo
endif
DSH_S_SRCS = $(filter-out libc/syscall_helpers.s,$(COMMON_S_SRCS)) dsh/dsh_var_pdp6.s libc/s6_uint-v1.s libc/s6_slice-v1.s libc/s6_find-v1.s libc/s6_join-v1.s libc/put-s6-v1.s
# Both compilers disable the C output helpers with U_LIBC_NATIVE_OUTPUT.
# The replacement library uses the common native calling convention.
DSH_S_SRCS += libc/puts-v1.s libc/put-uint-v1.s libc/put-octal-v1.s libc/uint-s6-v1.s
ifeq ($(COMPILER),gcc)
DSH_S_SRCS += dsh/dsh_s6_pdp6_v20.s dsh/dsh_s6_copy_pdp6_v257.s dsh/dsh_env_encode_pdp6_v65.s dsh/dsh_run_append_pdp6_v65.s dsh/dsh_argv_pdp6_v87.s
else
# KCC emits a memset call for the aggregate initialization in dsh_init.
DSH_S_SRCS += libc/memset-v1.s
endif
DSH_S_OBJS = $(DSH_S_SRCS:%.s=$(USERLAND_BUILD)/dsh/%.dobj)
DSH_DXR = $(USERLAND_BUILD)/dsh.dxr
DSH_MAP = $(USERLAND_BUILD)/dsh.map
DSH_FOLD_PLAN = $(USERLAND_BUILD)/dsh.fold
DSH_FEATURE_STAMP = $(USERLAND_BUILD)/.dsh-features-v198

COMMAND_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/command/%.dobj)

UTILITY_C_SRCS = $(COMMON_C_SRCS) exec/utility.c exec/utility_standalone.c
UTILITY_MISC_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/utility-misc/%.dobj)
UTILITY_TEXT_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/utility-text/%.dobj)
UTILITY_DOC_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/utility-doc/%.dobj)

XARGS_C_SRCS = exec/xargs.c
XARGS_C_OBJS = $(XARGS_C_SRCS:%.c=$(USERLAND_BUILD)/xargs/%.dobj)
XARGS_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/xargs/%.dobj)
XARGS_DXR = $(USERLAND_BUILD)/xargs.dxr
XARGS_MAP = $(USERLAND_BUILD)/xargs.map

SED_C_SRCS = $(COMMON_C_SRCS) exec/sed.c
SED_C_OBJS = $(SED_C_SRCS:%.c=$(USERLAND_BUILD)/sed/%.dobj)
SED_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/sed/%.dobj)
SED_DXR = $(USERLAND_BUILD)/sed.dxr
SED_MAP = $(USERLAND_BUILD)/sed.map

CONFIGCTL_C_SRCS = $(COMMON_C_SRCS) exec/configctl.c
CONFIGCTL_C_OBJS = $(CONFIGCTL_C_SRCS:%.c=$(USERLAND_BUILD)/configctl/%.dobj)
CONFIGCTL_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/configctl/%.dobj)
CONFIGCTL_DXR = $(USERLAND_BUILD)/configctl.dxr
CONFIGCTL_MAP = $(USERLAND_BUILD)/configctl.map

MAKE_C_SRCS = $(COMMON_C_SRCS) libc/stdlib.c exec/make.c
MAKE_C_OBJS = $(MAKE_C_SRCS:%.c=$(USERLAND_BUILD)/make/%.dobj)
MAKE_S_SRCS = $(COMMON_S_SRCS) libc/memcpy.s \
	libc/memset-v1.s libc/memcmp-v2.s libc/strlen-v1.s \
	libc/strcmp-v1.s libc/strncmp-v1.s
MAKE_S_OBJS = $(MAKE_S_SRCS:%.s=$(USERLAND_BUILD)/make/%.dobj)
MAKE_STRING_SRCS = libc/strcpy-v2.s libc/strncpy-v2.s libc/strcat-v2.s libc/strncat-v2.s \
        libc/strchr-v1.s libc/strrchr-v1.s libc/strcspn-v1.s libc/strtok-v1.s
MAKE_STRING_OBJS = $(MAKE_STRING_SRCS:%.s=$(USERLAND_BUILD)/make/%.dobj)
MAKE_STRING_LIB = $(USERLAND_BUILD)/make/string-v73.a
MAKE_DXR = $(USERLAND_BUILD)/make.dxr
MAKE_MAP = $(USERLAND_BUILD)/make.map

LOGD_C_SRCS = $(COMMON_C_SRCS) libc/logevent.c logstore/logcompat.c
LOGDUMP_C_SRCS = $(COMMON_C_SRCS) logstore/logcompat.c
LOGD_DXR = $(USERLAND_BUILD)/program/LOGD.dxr
LOGDUMP_DXR = $(USERLAND_BUILD)/program/LOGDUMP.dxr

# Public commands are ordinary executables.  Their implementation objects are
# kept in static archives so shared implementation code is a link-time detail,
# not a runtime command-map ABI.  The archives can later become shared
# libraries without changing /SYSTEM/EXEC or command lookup semantics.
COMMAND_PROGRAMS = ECHO CAT LS MKDIR RM PWD STAT TOUCH DATE RMDIR CP CHMOD INSTALL \
	CHOWN MKFS.DTFS FSCK.DTFS MOUNT MOUNT.DTFS UNMOUNT MV HEXDUMP PS DEVS \
	MODS MOUNTS FREE MEMSTAT DF TTYOUT HALT CLEAR DPYVIEW KILL
UTILITY_MISC_PROGRAMS = TRUE FALSE CHECK BASENAME DIRNAME ENV WHICH EXPR BC \
	TEST BRACKET CAL
UTILITY_TEXT_PROGRAMS = CMP HEAD GREP WC TEE TAIL CUT SORT DD STRINGS
UTILITY_DOC_PROGRAMS = MAN HELP APROPOS TREE FIND DU

COMMAND_LIB = $(USERLAND_BUILD)/libcommand.darc
UTILITY_MISC_LIB = $(USERLAND_BUILD)/libutility-misc.darc
UTILITY_TEXT_LIB = $(USERLAND_BUILD)/libutility-text.darc
UTILITY_DOC_LIB = $(USERLAND_BUILD)/libutility-doc.darc
HELP_LIB = $(USERLAND_BUILD)/libhelp-v1.darc
HELP_LIB_OBJS = $(addprefix $(USERLAND_BUILD)/utility-doc/libhelp/,sixmd-render-v1.dobj sixmd-topic-v1.dobj)
COMMAND_MEMBER_OBJS = $(addprefix $(USERLAND_BUILD)/command-member/,$(addsuffix .dobj,$(COMMAND_PROGRAMS)))
COMMAND_COMMON_OBJS = $(COMMON_C_SRCS:%.c=$(USERLAND_BUILD)/command/%.dobj)
# CAT's long-line stream forwarding is needed only by CAT.  A separate
# archive member avoids adding its TEXT to unrelated commands and MAKE.
COMMAND_CAT_STREAM_OBJ = $(USERLAND_BUILD)/command/libc/cat_stream_v1814.dobj
COMMAND_LIB_OBJS = $(COMMAND_MEMBER_OBJS) $(COMMAND_COMMON_OBJS) $(COMMAND_CAT_STREAM_OBJ) \
	$(addprefix $(USERLAND_BUILD)/command/libc/,cat_format-v20261212-1.dobj cat-copy-line-v20261212-3.dobj)
UTILITY_MISC_MEMBER_OBJS = $(addprefix $(USERLAND_BUILD)/utility-member-misc/,$(addsuffix .dobj,$(UTILITY_MISC_PROGRAMS)))
UTILITY_TEXT_MEMBER_OBJS = $(addprefix $(USERLAND_BUILD)/utility-member-text/,$(addsuffix .dobj,$(UTILITY_TEXT_PROGRAMS)))
UTILITY_DOC_MEMBER_OBJS = $(addprefix $(USERLAND_BUILD)/utility-member-doc/,$(addsuffix .dobj,$(UTILITY_DOC_PROGRAMS)))
UTILITY_MISC_COMMON_OBJS = $(COMMON_C_SRCS:%.c=$(USERLAND_BUILD)/utility-misc/%.dobj)
UTILITY_TEXT_COMMON_OBJS = $(COMMON_C_SRCS:%.c=$(USERLAND_BUILD)/utility-text/%.dobj)
UTILITY_DOC_COMMON_OBJS = $(COMMON_C_SRCS:%.c=$(USERLAND_BUILD)/utility-doc/%.dobj)
UTILITY_MISC_LIB_OBJS = $(UTILITY_MISC_MEMBER_OBJS) $(UTILITY_MISC_COMMON_OBJS)
UTILITY_TEXT_LIB_OBJS = $(UTILITY_TEXT_MEMBER_OBJS) $(UTILITY_TEXT_COMMON_OBJS) \
	$(addprefix $(USERLAND_BUILD)/utility-text/libc/,cmp-v20261212-1.dobj)
UTILITY_DOC_LIB_OBJS = $(UTILITY_DOC_MEMBER_OBJS) $(UTILITY_DOC_COMMON_OBJS)

# Compact stream programs use the same libc implementations, but omit
# unrelated string conversion/dirent code and unused syscall veneers.
# Ordinary command and utility libraries remain unchanged.
STREAM_SYSCALL_NAMES_V3 = dsys_exit dsys_open dsys_close dsys_read_words \
        dsys_write_words dsys_writechar dsys_procctl
# Automatic host DLINK stack sizing for qualified compact stream programs.
STACK_LINK_V2 = --stack-auto
STACK_LINK_DEP_V2 != command -v "$(DLINK)" 2>/dev/null || echo "$(DLINK)"
STREAM_ROOT_V3 = $(USERLAND_BUILD)/stream-v20261212-3/libc
STREAM_COMMON_V3 = $(addprefix $(STREAM_ROOT_V3)/,crt0.dobj syscall.dobj \
        $(notdir $(GCC_STARTUP_SRC:.s=.dobj)) u.dobj puts-v1.dobj \
        put-s6-v1.dobj s6-getflags-v20261212-3.dobj write-words-all-v20261212-3.dobj)
STREAM_CMP_V3 = $(STREAM_COMMON_V3) $(addprefix $(STREAM_ROOT_V3)/, \
        put-uint-v1.dobj put-octal-v1.dobj uint-s6-v1.dobj \
        word-equal-prefix-v20261212-3.dobj s6-decimal36-v20261212-3.dobj)
STREAM_CAT_V3 = $(STREAM_COMMON_V3) $(STREAM_ROOT_V3)/uint-s6-v1.dobj

COMMAND_PROGRAM_DXRS = $(addprefix $(USERLAND_BUILD)/program/,$(addsuffix .dxr,$(COMMAND_PROGRAMS)))
UTILITY_MISC_PROGRAM_DXRS = $(addprefix $(USERLAND_BUILD)/program/,$(addsuffix .dxr,$(UTILITY_MISC_PROGRAMS)))
UTILITY_TEXT_PROGRAM_DXRS = $(addprefix $(USERLAND_BUILD)/program/,$(addsuffix .dxr,$(UTILITY_TEXT_PROGRAMS)))
UTILITY_DOC_PROGRAM_DXRS = $(addprefix $(USERLAND_BUILD)/program/,$(addsuffix .dxr,$(UTILITY_DOC_PROGRAMS)))
NATIVE_TOOL_PROGRAMS = TR UNIQ REV OD ASCII2SIX SIX2ASCII DIS DXRINFO BENCH \
	CPUSPEED ARGS SLEEP YES FACTOR PRIME RAND SUM CRC ID TTY SEQ MKFIFO LN
NATIVE_TOOL_DXRS = $(addprefix $(USERLAND_BUILD)/program/,$(addsuffix .dxr,$(NATIVE_TOOL_PROGRAMS)))

PUBLIC_PROGRAM_DXRS = $(NATIVE_TOOL_DXRS) $(COMMAND_PROGRAM_DXRS) $(UTILITY_MISC_PROGRAM_DXRS) \
	$(UTILITY_TEXT_PROGRAM_DXRS) $(UTILITY_DOC_PROGRAM_DXRS)

TSFSPROBE_C_SRCS = $(COMMON_C_SRCS) tsfs/tsfs_scan.c tsfs/tsfsprobe.c
TSFSPROBE_C_OBJS = $(TSFSPROBE_C_SRCS:%.c=$(USERLAND_BUILD)/tsfsprobe/%.dobj)
TSFSPROBE_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/tsfsprobe/%.dobj)
TSFSPROBE_DXR = $(USERLAND_BUILD)/tsfsprobe.dxr
TSFSPROBE_MAP = $(USERLAND_BUILD)/tsfsprobe.map

DTFSPROBE_C_SRCS = $(COMMON_C_SRCS) dtfs/dtfs_probe.c dtfs/dtfsprobe.c
DTFSPROBE_C_OBJS = $(DTFSPROBE_C_SRCS:%.c=$(USERLAND_BUILD)/dtfsprobe/%.dobj)
DTFSPROBE_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/dtfsprobe/%.dobj)
DTFSPROBE_DXR = $(USERLAND_BUILD)/dtfsprobe.dxr
DTFSPROBE_MAP = $(USERLAND_BUILD)/dtfsprobe.map

LOGDRAIN_C_SRCS = $(COMMON_C_SRCS) logstore/logdrain.c
LOGDRAIN_C_OBJS = $(LOGDRAIN_C_SRCS:%.c=$(USERLAND_BUILD)/logdrain/%.dobj)
LOGDRAIN_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/logdrain/%.dobj)
LOGDRAIN_DXR = $(USERLAND_BUILD)/logdrain.dxr
LOGDRAIN_MAP = $(USERLAND_BUILD)/logdrain.map

TOOLCHAIN_COMMON_C_SRCS = libc/u.c toolchain/dobj.c
TOOLCHAIN_S_SRCS = $(COMMON_S_SRCS)

DARC_C_SRCS = $(TOOLCHAIN_COMMON_C_SRCS) toolchain/darc.c
DARC_C_OBJS = $(DARC_C_SRCS:%.c=$(USERLAND_BUILD)/darc/%.dobj)
DARC_S_OBJS = $(TOOLCHAIN_S_SRCS:%.s=$(USERLAND_BUILD)/darc/%.dobj)
DARC_DXR = $(USERLAND_BUILD)/darc.dxr
DARC_MAP = $(USERLAND_BUILD)/darc.map

DLINK_C_SRCS = $(TOOLCHAIN_COMMON_C_SRCS) libc/stdlib.c toolchain/dlink.c
DLINK_C_OBJS = $(DLINK_C_SRCS:%.c=$(USERLAND_BUILD)/dlink/%.dobj)
DLINK_S_OBJS = $(TOOLCHAIN_S_SRCS:%.s=$(USERLAND_BUILD)/dlink/%.dobj) \
	$(USERLAND_BUILD)/dlink/libc/memcpy.dobj $(USERLAND_BUILD)/dlink/libc/memset-v1.dobj
DLINK_DXR = $(USERLAND_BUILD)/dlink.dxr
DLINK_MAP = $(USERLAND_BUILD)/dlink.map

OBJDUMP_C_SRCS = $(TOOLCHAIN_COMMON_C_SRCS) toolchain/objdump.c
OBJDUMP_C_OBJS = $(OBJDUMP_C_SRCS:%.c=$(USERLAND_BUILD)/objdump/%.dobj)
OBJDUMP_S_OBJS = $(TOOLCHAIN_S_SRCS:%.s=$(USERLAND_BUILD)/objdump/%.dobj)
OBJDUMP_DXR = $(USERLAND_BUILD)/objdump.dxr
OBJDUMP_MAP = $(USERLAND_BUILD)/objdump.map

.DEFAULT_GOAL := build
.PHONY: build check manual-check clean native-tools native-tools-host-check

# Runtime library replacement must invalidate every GCC link.
$(INIT_DXR) $(MOUNTALL_DXR) $(LOGIN_DXR) $(DSH_DXR) $(PUBLIC_PROGRAM_DXRS) $(XARGS_DXR) $(SED_DXR) $(CONFIGCTL_DXR) $(MAKE_DXR) $(LOGD_DXR) $(LOGDUMP_DXR) $(TSFSPROBE_DXR) $(DTFSPROBE_DXR) $(LOGDRAIN_DXR) $(DARC_DXR) $(DLINK_DXR) $(OBJDUMP_DXR): $(TARGET_LINK_LIBS) $(COMPILER_STAMP)


build: manual-check $(INIT_DXR) $(MOUNTALL_DXR) $(LOGIN_DXR) $(DSH_DXR) $(PUBLIC_PROGRAM_DXRS) $(XARGS_DXR) $(SED_DXR) $(CONFIGCTL_DXR) $(MAKE_DXR) $(LOGD_DXR) $(LOGDUMP_DXR) $(TSFSPROBE_DXR) $(DTFSPROBE_DXR) $(LOGDRAIN_DXR) $(DARC_DXR) $(DLINK_DXR) $(OBJDUMP_DXR)

# Focused entry points also work when unrelated programs cannot be built.
native-tools: manual-check $(NATIVE_TOOL_DXRS)

native-tools-host-check:
	DAIMOS_REPO="$(PROJECT_ROOT)" sh "$(PROJECT_ROOT)/../daimos-testkit/tests/host/daimos-native-tools-v1.sh"

PUBLIC_MANUAL_NAMES = $(COMMAND_PROGRAMS) $(UTILITY_MISC_PROGRAMS) \
	$(UTILITY_TEXT_PROGRAMS) $(UTILITY_DOC_PROGRAMS) $(NATIVE_TOOL_PROGRAMS) LOGD LOGDUMP \
	INIT LOGIN DSH XARGS SED CONFIGCTL MAKE TSFSPROBE DTFSPROBE \
	LOGDRAIN DARC DLINK OBJDUMP
PUBLIC_MANUAL_FILES = $(addprefix manual/,$(addsuffix .SIXMD,$(PUBLIC_MANUAL_NAMES)))
PUBLIC_MANUAL_FILES += manual/MOUNTALL.SIXMD \
	manual/MKSWAP.SIXMD

manual-check: $(PUBLIC_MANUAL_FILES)
	@set -eu; for f in $(PUBLIC_MANUAL_FILES); do \
		n=$$(basename "$$f" .SIXMD); \
		$(SIXMD_CHECK) "$$f" "$$n"; \
	done

check: $(CHECK_ASMS) build manual-check

$(USERLAND_BUILD)/check/%.s: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $@

$(USERLAND_BUILD)/check/edcore/edcore_s6.s $(USERLAND_BUILD)/check/edcore/edcore_a7.s: edcore/edcore.h edcore/edcore_packed_v171.inc
$(USERLAND_BUILD)/check/edcore/edcore_line_s6.s $(USERLAND_BUILD)/check/edcore/edcore_line_a7.s: edcore/edcore.h edcore/edcore_line_v171.inc

$(INIT_FEATURE_STAMP_V2):
	@mkdir -p $(dir $@)
	@rm -f $(USERLAND_BUILD)/.init-profile-v2-*
	@touch $@

ifeq ($(INIT_PROFILE),minimal)
.PHONY: force-init-config-v20261211-4
$(INIT_GENERATED_HEADER_V4): $(INIT_INITTAB_TEXT) init/inittab-header-v20261211-4.py force-init-config-v20261211-4
	@mkdir -p $(dir $@)
	python3 init/inittab-header-v20261211-4.py "$(INIT_INITTAB_TEXT)" "$@"

$(USERLAND_BUILD)/init/init/init.dobj: $(INIT_GENERATED_HEADER_V4)
endif

$(USERLAND_BUILD)/init/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP) $(INIT_FEATURE_STAMP_V2) Makefile
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) $(INIT_FEATURE_FLAGS_V2) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/init/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(USERLAND_BUILD)/init/libc/syscall.dobj: libc/syscall.s libc/syscall-select-v1.awk Makefile $(INIT_FEATURE_STAMP_V2)
	@mkdir -p $(dir $@)
	awk -v names='$(INIT_SYSCALL_NAMES_V2)' -f libc/syscall-select-v1.awk $< > $(@:.dobj=-selected-v2.s).new
	mv $(@:.dobj=-selected-v2.s).new $(@:.dobj=-selected-v2.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=-selected-v2.s)

$(USERLAND_BUILD)/login/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/login/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

.PHONY: force-dsh-features-v198
$(DSH_FEATURE_STAMP): force-dsh-features-v198
	@mkdir -p $(dir $@)
	@set -e; printf '%s\n' '$(DSH_FEATURE_KEY)' > $@.new; \
	if cmp -s $@.new $@; then rm -f $@.new; else mv $@.new $@; fi

$(USERLAND_BUILD)/dsh/%.dobj: %.c $(DSH_FEATURE_STAMP) $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(filter-out -DDSH_MINIMAL_PROFILE=% -DDSH_ENABLE_EDITOR=% -DDSH_ENABLE_HISTORY=% -DDSH_ENABLE_COMPLETION=%,$(KCCFLAGS)) $(DSH_FEATURE_FLAGS) $(DSH_LIBC_FLAGS) $(DSH_NATIVE_FLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/dsh/libc/syscall.dobj: libc/syscall.s libc/syscall-select-v1.awk Makefile $(DSH_FEATURE_STAMP)
	mkdir -p $(dir $@)
	awk -v names='$(DSH_SYSCALL_NAMES)' -f libc/syscall-select-v1.awk $< > $(@:.dobj=-selected-v1.s).new
	mv $(@:.dobj=-selected-v1.s).new $(@:.dobj=-selected-v1.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=-selected-v1.s)

ifeq ($(COMPILER):$(DSH_PROFILE),gcc:minimal)
$(USERLAND_BUILD)/dsh/dsh/dsh_var_pdp6.dobj: dsh/dsh_var_pdp6.s $(DSH_FEATURE_STAMP) Makefile
	mkdir -p $(dir $@)
	{ printf '.equ DSH_SPARSE_V384,1\n'; cat $<; } > $(@:.dobj=-sparse-v384.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=-sparse-v384.s)
endif

$(USERLAND_BUILD)/dsh/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(INIT_DXR): $(INIT_C_OBJS) $(INIT_S_OBJS) $(INIT_FEATURE_STAMP_V2) Makefile
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(INIT_MAP) $(INIT_S_OBJS) $(INIT_C_OBJS) $(TARGET_LINK_LIBS)

$(USERLAND_BUILD)/mountall/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/mountall/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(MOUNTALL_DXR): $(MOUNTALL_C_OBJS) $(MOUNTALL_S_OBJS)
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(MOUNTALL_MAP) $(MOUNTALL_S_OBJS) $(MOUNTALL_C_OBJS) $(TARGET_LINK_LIBS)

$(LOGIN_DXR): $(LOGIN_C_OBJS) $(LOGIN_S_OBJS)
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(LOGIN_MAP) $(LOGIN_S_OBJS) $(LOGIN_C_OBJS) $(TARGET_LINK_LIBS)

# DSH uses the same relocation-safe two-word folding floor as KCORE.
# One-word runs are intentionally excluded; two-word runs keep the KCC
# image below the EXEC limit without removing shell features or BSS.
$(DSH_FOLD_PLAN): $(DSH_S_OBJS) $(DSH_C_OBJS) $(P10FOLD_TOOL_DEP) $(DSH_FEATURE_STAMP) Makefile
	$(P10FOLD) -m 2 -P $@ $(DSH_S_OBJS) $(DSH_C_OBJS) >/dev/null

# Shared parser/argument structure sizes are ABI within the shell build.
# DSH consumes native packed records; leave full C-string helpers in
# all other userland builds. Both profiles use the same packed API.
ifeq ($(COMPILER),gcc)
$(USERLAND_BUILD)/dsh/dsh/dsh_exec.dobj: DSH_NATIVE_FLAGS = -DDSH_NATIVE_RUN_V202 -DDSH_NATIVE_ARGV_V204 $(if $(filter minimal,$(DSH_PROFILE)),-DDSH_NATIVE_TRUNCATE_V297)
$(USERLAND_BUILD)/dsh/dsh/dsh_s6.dobj: DSH_NATIVE_FLAGS = -DDSH_NATIVE_S6 -DDSH_NATIVE_OUTPUT_V200
$(USERLAND_BUILD)/dsh/dsh/dsh_env.dobj: DSH_NATIVE_FLAGS = -DDSH_NATIVE_OUTPUT_V200
endif
$(USERLAND_BUILD)/dsh/dsh/dsh_s6.dobj: Makefile
$(USERLAND_BUILD)/dsh/libc/u.dobj $(USERLAND_BUILD)/dsh/libc/text.dobj: DSH_LIBC_FLAGS = -DU_LIBC_PACKED_ONLY
$(USERLAND_BUILD)/dsh/libc/u.dobj: DSH_NATIVE_FLAGS = -DU_LIBC_NATIVE_OUTPUT $(if $(and $(filter gcc,$(COMPILER)),$(filter minimal,$(DSH_PROFILE))),-DU_TEXT_SINK_ALLOC_V369=dsh_heap_alloc -DU_TEXT_SINK_FREE_V369=dsh_heap_free)
$(USERLAND_BUILD)/dsh/libc/u.dobj $(USERLAND_BUILD)/dsh/libc/text.dobj: libc/u.h libc/text.h Makefile
$(USERLAND_BUILD)/dsh/libc/s6_getopt-v1.dobj $(USERLAND_BUILD)/dsh/dsh/dsh_exec.dobj: libc/s6_getopt-v1.h
$(USERLAND_BUILD)/dsh/libc/s6_getopt_pdp6_v297.dobj: libc/s6_getopt-v1.h
$(USERLAND_BUILD)/dsh/libc/u_s6_truncate_pdp6_v297.dobj: libc/u.h
$(USERLAND_BUILD)/dsh/libc/text_packed_pdp6_v298b.dobj: libc/text.h libc/u.h
$(USERLAND_BUILD)/dsh/dsh/dsh_heap_pdp6_v299.dobj: dsh/dsh_heap.h
$(USERLAND_BUILD)/dsh/dsh/dsh_exec.dobj: Makefile dsh/dsh_pipe_worker_v155.h dsh/dsh_pipe_functions_v140.h dsh/dsh_pipe_ir_v140.h dsh/dsh_postfix_v197.h

$(filter-out %/libc/u.dobj %/libc/text.dobj,$(DSH_C_OBJS)): dsh/dsh.h dsh/dsh_parse.h dsh/dsh_lex.h $(PROJECT_ROOT)/system/kernel/proc/syscall.h
$(filter %/dsh/dsh_heap.dobj %/dsh/dsh_exec.dobj %/dsh/dsh.dobj %/dsh/dsh_interactive.dobj,$(DSH_C_OBJS)): dsh/dsh_heap.h
$(filter %/dsh/dsh_interactive.dobj %/edcore/edcore_s6.dobj %/edcore/edcore_line_s6.dobj,$(DSH_C_OBJS)): edcore/edcore.h edcore/edcore_packed_v171.inc edcore/edcore_line_v171.inc
$(filter %/dsh/dsh.dobj %/dsh/dsh_interactive.dobj,$(DSH_C_OBJS)): dsh/dsh_interactive.h
$(filter %/dsh/dsh.dobj %/dsh/dsh_init.dobj,$(DSH_C_OBJS)): dsh/dsh_init.h
$(filter %/exec/make.dobj,$(MAKE_C_OBJS)) $(filter %/exec/xargs.dobj,$(XARGS_C_OBJS)): $(PROJECT_ROOT)/system/kernel/proc/syscall.h

$(filter %/dsh_semantic_v193.dobj %/dsh_complete_v44.dobj %/sixmd-desc-v189.dobj %/sixmd-bundle-v192.dobj,$(DSH_C_OBJS)): libhelp/sixmd-desc-v189.h libhelp/sixmd-bundle-v192.h

# Monolithic minimal image has only its CRT entry and symbolic imports.
# Overlay and other profile links retain their existing policy.
DSH_STRIP_V257 = $(if $(filter minimal,$(DSH_PROFILE)),--strip-unused)
ifeq ($(COMPILER):$(DSH_PROFILE),gcc:minimal)
DSH_LAYOUT_TOOLS_V359 = $(addprefix $(PROJECT_ROOT)/tools/host/,dsh-layout-v378.py p10frame-share-v300.py p10frame-extend-v301.py)
DSH_LAYOUT_INPUT_V359 = $(firstword $(DSH_S_OBJS)) $(filter-out $(firstword $(DSH_S_OBJS)) %/dsh_argv_pdp6_v87.dobj,$(DSH_S_OBJS)) $(DSH_C_OBJS)
$(DSH_DXR): $(DSH_LAYOUT_INPUT_V359) $(DSH_LAYOUT_TOOLS_V359) $(P10FOLD_TOOL_DEP) Makefile
	python3 $(firstword $(DSH_LAYOUT_TOOLS_V359)) --output $@ --map $(DSH_MAP) --fold $(DSH_FOLD_PLAN) --linker $(DLINK) --fold-tool $(P10FOLD) $(DSH_LAYOUT_INPUT_V359)
else
$(DSH_DXR): $(DSH_C_OBJS) $(DSH_S_OBJS) $(DSH_FOLD_PLAN) Makefile
	$(DLINK) $(DSH_STRIP_V257) --daimos-uuo-relax -b 020 --fold-plan $(DSH_FOLD_PLAN) -o $@ -M $(DSH_MAP) $(DSH_S_OBJS) $(DSH_C_OBJS) $(TARGET_LINK_LIBS)
endif
ifeq ($(COMPILER),gcc)
	@set -e; report=`$(DXRCHECK) "$@"` || { rm -f "$@"; exit 1; }; \
	image=`printf '%s\n' "$$report" | sed -n 's/^DXR image=\([0-7][0-7]*\).*/\1/p'`; \
	bss=`printf '%s\n' "$$report" | sed -n 's/^.* bss=\([0-7][0-7]*\).*/\1/p'`; \
	test -n "$$image" && test -n "$$bss" || { rm -f "$@"; exit 1; }; \
	total=$$((0$$image + 0$$bss + 02020)); \
	if test "$$total" -gt $$((040000)) || test "$$((0$$image))" -gt $$((036000)); then \
		echo "DSH exceeds 16K initial VM or 036000 image limit: $$report, initial=$$total words" >&2; \
		rm -f "$@"; exit 1; \
	fi; \
	echo "DSH GCC: $$total/16384 initial VM words (including editor, BSS and EXEC stack)"
endif

# Experimental tape overlay pair, not yet selected by boot packaging.
# Share the existing DAS DOVL02 implementation and verified packer.
DAS_REPO ?= $(PROJECT_ROOT)/../das
DSH_OVL_DIR = $(USERLAND_BUILD)/dsh-overlay-v8
# V198 GCC flat lexer/postfix parser: 1623 TEXT plus 3 words slack.
DSH_OVL_WINDOW ?= 1626
DSH_OVL_RESIDENT = $(filter-out %/dsh/dsh_init.dobj %/dsh/dsh_lex.dobj %/dsh/dsh_postfix_parse_v197.dobj,$(DSH_C_OBJS))
DSH_OVL_HEADERS = dsh/dsh_overlay_v8.h dsh/dsh_init.h dsh/dsh_lex.h dsh/dsh_parse.h dsh/dsh_postfix_v197.h dsh/dsh.h
DSH_OVL_FLAGS = $(GCCFLAGS) $(DSH_FEATURE_FLAGS) $(CPPFLAGS) -I$(DAS_REPO) -DDAS_OVL_STREAM_V2

# Experimental conditional interactive window, minimal profile only.
DSH_DYNAMIC_INTERACTIVE ?= 0
ifneq ($(filter 1 2,$(DSH_DYNAMIC_INTERACTIVE)),)
DSH_OVL_DIR = $(USERLAND_BUILD)/dsh-overlay-v31
DSH_OVL_RESIDENT := $(filter-out %/dsh/dsh_interactive.dobj,$(DSH_OVL_RESIDENT))
DSH_OVL_FLAGS += -DDSH_DYNAMIC_INTERACTIVE
DSH_OVL_HEADERS += dsh/dsh_interactive_overlay_v31.h dsh/dsh_interactive.h
ifeq ($(DSH_DYNAMIC_INTERACTIVE),2)
DSH_INT_CAPACITY ?= 429
else
DSH_INT_CAPACITY ?= 512
endif
DSH_INT_DISPATCH = $(DSH_OVL_DIR)/interactive-dispatch.dobj
ifeq ($(DSH_DYNAMIC_INTERACTIVE),2)
DSH_OVL_DIR = $(USERLAND_BUILD)/dsh-overlay-v32
DSH_OVL_FLAGS += -DDAS_OVL_CHAIN_V32
endif
endif

.PHONY: dsh-overlay-v8
ifeq ($(COMPILER)-$(DSH_FEATURE_KEY),gcc-minimal-000)
dsh-overlay-v8: $(DSH_OVL_DIR)/dsh.dxr $(DSH_OVL_DIR)/DSHOVL02

$(DSH_OVL_DIR)/init.s: dsh/dsh_overlay_stage_v8.c dsh/dsh_init.c $(DSH_OVL_HEADERS) $(KCC_TOOL_DEP) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(PDP10_GCC) $(DSH_OVL_FLAGS) -DDSH_OVERLAY_STAGE=0 -S $< -o $@
	printf '\n\t.entry dsh_init_entry_v8\n' >> $@

$(DSH_OVL_DIR)/parse.s: dsh/dsh_overlay_stage_v8.c dsh/dsh_lex.c dsh/dsh_postfix_parse_v197.c $(DSH_OVL_HEADERS) $(KCC_TOOL_DEP) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(PDP10_GCC) $(DSH_OVL_FLAGS) -DDSH_OVERLAY_STAGE=1 -S $< -o $@
	printf '\n\t.entry dsh_parse_entry_v8\n' >> $@

$(DSH_OVL_DIR)/dispatch.s: dsh/dsh_overlay_v8.c $(DSH_OVL_HEADERS) $(DAS_REPO)/das_overlay_v1.h $(KCC_TOOL_DEP) Makefile $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(PDP10_GCC) $(DSH_OVL_FLAGS) -DDSH_OVERLAY_WINDOW=$(DSH_OVL_WINDOW) -S $< -o $@

$(DSH_OVL_DIR)/loader.s: $(DAS_REPO)/das_overlay_v1.c $(DAS_REPO)/das_overlay_v1.h $(KCC_TOOL_DEP) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(PDP10_GCC) $(DSH_OVL_FLAGS) -S $< -o $@

$(DSH_OVL_DIR)/%.dobj: $(DSH_OVL_DIR)/%.s
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(DSH_OVL_DIR)/placeholder.s: $(DAS_REPO)/das_overlay_pack_v1.py
	mkdir -p $(dir $@)
	python3 $< --placeholder $@ --count 2

DSH_OVL_LINK = $(DSH_S_OBJS) $(DSH_OVL_RESIDENT) $(DSH_OVL_DIR)/dispatch.dobj $(DSH_OVL_DIR)/loader.dobj $(DSH_INT_DISPATCH)
$(DSH_OVL_DIR)/resident.fold: $(DSH_OVL_LINK) Makefile
	$(P10FOLD) -m 2 -P $@ $(DSH_OVL_LINK) >/dev/null

ifneq ($(filter 1 2,$(DSH_DYNAMIC_INTERACTIVE)),)
include dsh/dsh-overlay-v31.mk
else
$(DSH_OVL_DIR)/dsh.dxr $(DSH_OVL_DIR)/DSHOVL02 &: $(DSH_OVL_LINK) $(DSH_OVL_DIR)/resident.fold $(DSH_OVL_DIR)/placeholder.dobj $(DSH_OVL_DIR)/init.dobj $(DSH_OVL_DIR)/parse.dobj $(DAS_REPO)/das_overlay_pack_v1.py Makefile
	@set -eu; work=$$(mktemp -d '$(DSH_OVL_DIR)/pair-v8.XXXXXX'); \
	$(DLINK) --daimos-uuo-relax -b 020 --fold-plan $(DSH_OVL_DIR)/resident.fold -o "$$work/pre.dxr" -M "$$work/pre.map" $(DSH_OVL_LINK) $(DSH_OVL_DIR)/placeholder.dobj $(TARGET_LINK_LIBS); \
	python3 $(DAS_REPO)/das_overlay_pack_v1.py --stream-order 0,1 --capacity $(DSH_OVL_WINDOW) --resident-map "$$work/pre.map" --resident-image "$$work/pre.dxr" --dlink "$(shell command -v $(DLINK))" --out "$$work/overlays" $(DSH_OVL_DIR)/init.dobj $(DSH_OVL_DIR)/parse.dobj; \
	$(DAS) $(DASFLAGS) -C -O "$$work/manifest.dobj" "$$work/overlays/manifest-v1.s"; \
	$(DLINK) --daimos-uuo-relax -b 020 --fold-plan $(DSH_OVL_DIR)/resident.fold -o "$$work/dsh.dxr" -M "$$work/dsh.map" $(DSH_OVL_LINK) "$$work/manifest.dobj" $(TARGET_LINK_LIBS); \
	python3 $(DAS_REPO)/das_overlay_pack_v1.py --stream-order 0,1 --verify-bundle "$$work/overlays/DOVL02" --resident-map "$$work/pre.map" --resident-image "$$work/pre.dxr" --final-map "$$work/dsh.map" --final-image "$$work/dsh.dxr"; \
	cp "$$work/dsh.map" $(DSH_OVL_DIR)/dsh.map; \
	cp "$$work/overlays/DOVL02" $(DSH_OVL_DIR)/DSHOVL02; \
	cp "$$work/dsh.dxr" $(DSH_OVL_DIR)/dsh.dxr; \
	printf 'DSH overlay evidence: %s\n' "$$work"
endif
else
dsh-overlay-v8:
	@echo 'dsh-overlay-v8 requires COMPILER=gcc DSH_PROFILE=minimal' >&2
	@exit 1
endif

$(USERLAND_BUILD)/command/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/command/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(COMMAND_LIB): $(COMMAND_LIB_OBJS)
	$(DARC) -o $@ $(COMMAND_LIB_OBJS)

$(UTILITY_MISC_LIB): $(UTILITY_MISC_LIB_OBJS)
	$(DARC) -o $@ $(UTILITY_MISC_LIB_OBJS)

$(UTILITY_TEXT_LIB): $(UTILITY_TEXT_LIB_OBJS)
	$(DARC) -o $@ $(UTILITY_TEXT_LIB_OBJS)

$(HELP_LIB): $(HELP_LIB_OBJS)
	$(DARC) -o $@ $(HELP_LIB_OBJS)

$(HELP_LIB_OBJS): libhelp/sixmd-v1.h libc/text.h libc/u.h

$(UTILITY_DOC_LIB): $(UTILITY_DOC_LIB_OBJS)
	$(DARC) -o $@ $(UTILITY_DOC_LIB_OBJS)

# Every small tool is compiled to its own main; shared libc objects are linked
# normally. No runtime dispatcher or optional source installation is required.
NATIVE_TOOL_COMMON = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/native-tools/%.dobj) \
	$(USERLAND_BUILD)/native-tools/libc/u.dobj

$(NATIVE_TOOL_COMMON) $(USERLAND_BUILD)/native-tools/libc/text.dobj: Makefile
$(USERLAND_BUILD)/native-tools/libc/text.dobj: NATIVE_LIBC_FLAGS = -DU_LIBC_PACKED_ONLY

$(USERLAND_BUILD)/native-tools/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) $(NATIVE_LIBC_FLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/native-tools/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

define NATIVE_TOOL_template
$(USERLAND_BUILD)/native-tools/$(1).dobj: exec/native_tools.c exec/native_tools.h Makefile $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $$(dir $$@)
	$$(KCC) $$(KCCFLAGS) $$(CPPFLAGS) -DNATIVE_TOOL=NATIVE_$(1) -S $$< -o $$(@:.dobj=.s)
	$$(DAS) $$(DASFLAGS) -C -O $$@ $$(@:.dobj=.s)

$(USERLAND_BUILD)/program/$(1).dxr: $(USERLAND_BUILD)/native-tools/$(1).dobj $(NATIVE_TOOL_COMMON) Makefile $$(if $$(filter TR UNIQ REV SIX2ASCII,$(1)),$$(USERLAND_BUILD)/native-tools/libc/text.dobj)
	mkdir -p $$(dir $$@)
	$$(DLINK) --daimos-uuo-relax -b 020 -o $$@ -M $$(@:.dxr=.map) $$(NATIVE_TOOL_COMMON) $$< $$(if $$(filter TR UNIQ REV SIX2ASCII,$(1)),$$(USERLAND_BUILD)/native-tools/libc/text.dobj) $$(TARGET_LINK_LIBS)
endef
$(foreach p,$(NATIVE_TOOL_PROGRAMS),$(eval $(call NATIVE_TOOL_template,$(p))))

define COMMAND_PROGRAM_template
$(USERLAND_BUILD)/command-member/$(1).dobj: exec/commands.c exec/cmd.h $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $$(dir $$@)
	$$(KCC) $$(KCCFLAGS) $$(CPPFLAGS) \
	    -DDAIMOS_CMD_PROGRAM=CMD_PROGRAM_$(subst .,_,$(1)) \
	    -DDAIMOS_CMD_TOKEN=$(subst .,_,$(1)) \
	    -S $$< -o $$(@:.dobj=.s)
	$$(DAS) $$(DASFLAGS) -C -O $$@ $$(@:.dobj=.s)

$(USERLAND_BUILD)/program/$(1).dobj: exec/standalone.c exec/cmd.h $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $$(dir $$@)
	$$(KCC) $$(KCCFLAGS) $$(CPPFLAGS) \
	    -DDAIMOS_CMD_PROGRAM=CMD_PROGRAM_$(subst .,_,$(1)) \
	    -DDAIMOS_CMD_TOKEN=$(subst .,_,$(1)) \
	    -S $$< -o $$(@:.dobj=.s)
	$$(DAS) $$(DASFLAGS) -C -O $$@ $$(@:.dobj=.s)

$(USERLAND_BUILD)/program/$(1).dxr: $(USERLAND_BUILD)/program/$(1).dobj $$(if $$(filter CAT,$(1)),$$(STREAM_CAT_V3) $$(STACK_LINK_DEP_V2),$(COMMAND_S_OBJS)) $(COMMAND_LIB)
	$$(DLINK) $$(if $$(filter CAT,$(1)),$$(STACK_LINK_V2)) -o $$@ --daimos-uuo-relax -b 020 -M $$(@:.dxr=.map) $$(if $$(filter CAT,$(1)),$$(STREAM_CAT_V3),$$(COMMAND_S_OBJS)) $$< $$(COMMAND_LIB) $$(TARGET_LINK_LIBS)
endef
$(foreach p,$(COMMAND_PROGRAMS),$(eval $(call COMMAND_PROGRAM_template,$(p))))

define UTILITY_PROGRAM_template
$(USERLAND_BUILD)/utility-member-$(2)/$(1).dobj: exec/utility.c exec/utility.h libhelp/sixmd-v1.h $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $$(dir $$@)
	$$(KCC) $$(KCCFLAGS) $$(CPPFLAGS) -DUTIL_GROUP=$(4) \
	    -DDAIMOS_UTILITY_PROGRAM=UTILITY_PROGRAM_$(subst .,_,$(1)) \
	    -DDAIMOS_UTILITY_TOKEN=$(subst .,_,$(1)) \
	    -S $$< -o $$(@:.dobj=.s)
	$$(DAS) $$(DASFLAGS) -C -O $$@ $$(@:.dobj=.s)

$(USERLAND_BUILD)/program/$(1).dobj: exec/utility_standalone.c exec/utility.h $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $$(dir $$@)
	$$(KCC) $$(KCCFLAGS) $$(CPPFLAGS) \
	    -DDAIMOS_UTILITY_PROGRAM=UTILITY_PROGRAM_$(subst .,_,$(1)) \
	    -DDAIMOS_UTILITY_TOKEN=$(subst .,_,$(1)) \
	    -S $$< -o $$(@:.dobj=.s)
	$$(DAS) $$(DASFLAGS) -C -O $$@ $$(@:.dobj=.s)

$(USERLAND_BUILD)/program/$(1).dxr: $(USERLAND_BUILD)/program/$(1).dobj $$(if $$(filter CMP,$(1)),$$(STREAM_CMP_V3) $$(STACK_LINK_DEP_V2),$(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/utility-$(2)/%.dobj)) $(UTILITY_$(3)_LIB) $$(if $$(filter MAN HELP,$(1)),$$(HELP_LIB))
	$$(DLINK) $$(if $$(filter CMP,$(1)),$$(STACK_LINK_V2)) -o $$@ --daimos-uuo-relax -b 020 -M $$(@:.dxr=.map) $$(if $$(filter CMP,$(1)),$$(STREAM_CMP_V3),$$(COMMON_S_SRCS:%.s=$$(USERLAND_BUILD)/utility-$(2)/%.dobj)) $$< $$(UTILITY_$(3)_LIB) $$(if $$(filter MAN HELP,$(1)),$$(HELP_LIB)) $$(TARGET_LINK_LIBS)
endef
$(foreach p,$(UTILITY_MISC_PROGRAMS),$(eval $(call UTILITY_PROGRAM_template,$(p),misc,MISC,1)))
$(foreach p,$(UTILITY_TEXT_PROGRAMS),$(eval $(call UTILITY_PROGRAM_template,$(p),text,TEXT,2)))
$(foreach p,$(UTILITY_DOC_PROGRAMS),$(eval $(call UTILITY_PROGRAM_template,$(p),doc,DOC,3)))

$(STREAM_ROOT_V3)/u.dobj: STREAM_FLAGS_V3 = -DU_LIBC_NATIVE_OUTPUT -DU_LIBC_PACKED_ONLY -DU_LIBC_STREAM_V20261212_3
$(STREAM_ROOT_V3)/%.dobj: libc/%.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP) Makefile
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) $(STREAM_FLAGS_V3) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(STREAM_ROOT_V3)/syscall.dobj: libc/syscall.s libc/syscall-select-v1.awk Makefile
	mkdir -p $(dir $@)
	awk -v names='$(STREAM_SYSCALL_NAMES_V3)' -f libc/syscall-select-v1.awk $< > $(@:.dobj=-selected-v3.s).new
	mv $(@:.dobj=-selected-v3.s).new $(@:.dobj=-selected-v3.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=-selected-v3.s)

$(STREAM_ROOT_V3)/%.dobj: libc/%.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(USERLAND_BUILD)/utility-misc/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -DUTIL_GROUP=1 -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/utility-misc/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(USERLAND_BUILD)/utility-text/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -DUTIL_GROUP=2 -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/utility-text/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(USERLAND_BUILD)/utility-doc/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -DUTIL_GROUP=3 -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/utility-doc/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(USERLAND_BUILD)/xargs/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/xargs/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(XARGS_DXR): $(XARGS_C_OBJS) $(XARGS_S_OBJS)
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(XARGS_MAP) $(XARGS_S_OBJS) $(XARGS_C_OBJS) $(TARGET_LINK_LIBS)

$(USERLAND_BUILD)/sed/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/sed/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(SED_DXR): $(SED_C_OBJS) $(SED_S_OBJS)
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(SED_MAP) $(SED_S_OBJS) $(SED_C_OBJS) $(TARGET_LINK_LIBS)

$(USERLAND_BUILD)/configctl/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/configctl/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(CONFIGCTL_DXR): $(CONFIGCTL_C_OBJS) $(CONFIGCTL_S_OBJS)
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(CONFIGCTL_MAP) $(CONFIGCTL_S_OBJS) $(CONFIGCTL_C_OBJS) $(TARGET_LINK_LIBS)

$(USERLAND_BUILD)/make/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/make/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(MAKE_STRING_LIB): $(MAKE_STRING_OBJS)
	$(DARC) -o $@ $(MAKE_STRING_OBJS)

$(MAKE_DXR): $(MAKE_C_OBJS) $(MAKE_S_OBJS) $(MAKE_STRING_LIB)
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(MAKE_MAP) $(MAKE_S_OBJS) $(MAKE_C_OBJS) $(MAKE_STRING_LIB) $(TARGET_LINK_LIBS)

$(USERLAND_BUILD)/logcompat/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/logcompat/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

define LOGCOMPAT_PROGRAM_template
$(USERLAND_BUILD)/logcompat-$(1)/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $$(dir $$@)
	$$(KCC) $$(KCCFLAGS) $$(CPPFLAGS) -DLOGCOMPAT_PROGRAM=$(2) -S $$< -o $$(@:.dobj=.s)
	$$(DAS) $$(DASFLAGS) -C -O $$@ $$(@:.dobj=.s)

$(USERLAND_BUILD)/logcompat-$(1)/%.dobj: %.s
	mkdir -p $$(dir $$@)
	$$(DAS) $$(DASFLAGS) -C -O $$@ $$<

$(USERLAND_BUILD)/program/$(1).dxr: $$($(3)_C_SRCS:%.c=$(USERLAND_BUILD)/logcompat-$(1)/%.dobj) $$(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/logcompat-$(1)/%.dobj)
	mkdir -p $$(dir $$@)
	$$(DLINK) --daimos-uuo-relax -b 020 -o $$@ -M $$(@:.dxr=.map) $$(COMMON_S_SRCS:%.s=$$(USERLAND_BUILD)/logcompat-$(1)/%.dobj) $$($(3)_C_SRCS:%.c=$$(USERLAND_BUILD)/logcompat-$(1)/%.dobj) $$(TARGET_LINK_LIBS)
endef
$(eval $(call LOGCOMPAT_PROGRAM_template,LOGD,1,LOGD))
$(eval $(call LOGCOMPAT_PROGRAM_template,LOGDUMP,2,LOGDUMP))

$(USERLAND_BUILD)/tsfsprobe/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/tsfsprobe/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(TSFSPROBE_DXR): $(TSFSPROBE_C_OBJS) $(TSFSPROBE_S_OBJS)
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(TSFSPROBE_MAP) $(TSFSPROBE_S_OBJS) $(TSFSPROBE_C_OBJS) $(TARGET_LINK_LIBS)

$(USERLAND_BUILD)/dtfsprobe/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/dtfsprobe/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(DTFSPROBE_DXR): $(DTFSPROBE_C_OBJS) $(DTFSPROBE_S_OBJS)
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(DTFSPROBE_MAP) $(DTFSPROBE_S_OBJS) $(DTFSPROBE_C_OBJS) $(TARGET_LINK_LIBS)

$(USERLAND_BUILD)/logdrain/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/logdrain/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(LOGDRAIN_DXR): $(LOGDRAIN_C_OBJS) $(LOGDRAIN_S_OBJS)
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(LOGDRAIN_MAP) $(LOGDRAIN_S_OBJS) $(LOGDRAIN_C_OBJS) $(TARGET_LINK_LIBS)

define TOOLCHAIN_PROGRAM_template
$(USERLAND_BUILD)/$(1)/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $$(dir $$@)
	$$(KCC) $$(KCCFLAGS) $$(CPPFLAGS) -I$$(PROJECT_ROOT)/userland/toolchain -S $$< -o $$(@:.dobj=.s)
	$$(DAS) $$(DASFLAGS) -C -O $$@ $$(@:.dobj=.s)

$(USERLAND_BUILD)/$(1)/%.dobj: %.s
	mkdir -p $$(dir $$@)
	$$(DAS) $$(DASFLAGS) -C -O $$@ $$<

$$($(2)_DXR): $$($(2)_C_OBJS) $$($(2)_S_OBJS)
	$$(DLINK) --daimos-uuo-relax -b 020 -o $$@ -M $$($(2)_MAP) $$($(2)_S_OBJS) $$($(2)_C_OBJS) $$(TARGET_LINK_LIBS)
endef

$(eval $(call TOOLCHAIN_PROGRAM_template,darc,DARC))
$(eval $(call TOOLCHAIN_PROGRAM_template,dlink,DLINK))
$(eval $(call TOOLCHAIN_PROGRAM_template,objdump,OBJDUMP))

# All consumers share the on-stack nd_obj layout. Rebuild them together
# when the native object-reader interface changes.
$(filter %/toolchain/dobj.dobj %/toolchain/darc.dobj %/toolchain/dlink.dobj %/toolchain/objdump.dobj,$(DARC_C_OBJS) $(DLINK_C_OBJS) $(OBJDUMP_C_OBJS)): toolchain/dobj.h

clean:
	rm -rf $(USERLAND_BUILD)
