PROJECT_ROOT := $(abspath ..)
BUILD_ROOT ?= $(PROJECT_ROOT)/build
USERLAND_BUILD := $(BUILD_ROOT)/userland
PDP10_PREFIX ?= $(HOME)/cross
SIXMD_SOURCE_DIR ?= $(PDP10_PREFIX)/share/daimos-tools/libhelp
P10_COMMON_LIBC_DIR ?= $(PDP10_PREFIX)/lib/kcc/freestanding
P10_COMMON_LIBC = $(P10_COMMON_LIBC_DIR)/libp10c.a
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
COMPILER_STAMP = $(USERLAND_BUILD)/.compiler-$(COMPILER)
$(COMPILER_STAMP):
	@mkdir -p "$(USERLAND_BUILD)"
	@rm -f "$(USERLAND_BUILD)"/.compiler-*
	@touch "$@"
P10FOLD_TOOL_DEP != command -v "$(P10FOLD)" 2>/dev/null || echo "$(P10FOLD)"
CPPFLAGS = -I$(PROJECT_ROOT)/system/kernel/boot -I$(PROJECT_ROOT)/system/kernel/core -I$(PROJECT_ROOT)/system/kernel/drivers -I$(PROJECT_ROOT)/system/kernel/fs -I$(PROJECT_ROOT)/system/kernel/mm -I$(PROJECT_ROOT)/system/kernel/modules -I$(PROJECT_ROOT)/system/kernel/proc -I$(PROJECT_ROOT)/system/kernel/storage -I$(PROJECT_ROOT)/userland/libc -I$(PROJECT_ROOT)/userland/exec -I$(SIXMD_SOURCE_DIR) -I$(PDP10_PREFIX)/include
KCCFLAGS ?= -Pgnu99 -O -x=pdp6 -m=gas
ifeq ($(COMPILER),kcc)
KCC_INCLUDE_DIR ?= $(PDP10_PREFIX)/lib/kcc/include
CPPFLAGS += -I$(KCC_INCLUDE_DIR)/
endif
KCC_HEADERS = $(if $(filter kcc,$(COMPILER)),$(wildcard $(KCC_INCLUDE_DIR)/string.h $(KCC_INCLUDE_DIR)/stddef.h)) \
	$(wildcard $(PROJECT_ROOT)/userland/libc/*.h) \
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

CHECK_SRCS = libc/u.c libc/text.c exec/commands.c exec/standalone.c exec/utility.c exec/utility_standalone.c exec/xargs.c exec/sed.c exec/configctl.c exec/make.c dsh/dsh.c dsh/dsh_interactive.c dsh/dsh_s6.c dsh/dsh_s6_text.c dsh/dsh_lex.c dsh/dsh_postfix_parse.c dsh/dsh_env.c dsh/dsh_exec.c dsh/dsh_init.c init/init.c login/login.c tsfs/tsfs_scan.c tsfs/tsfsprobe.c dtfs/dtfs_probe.c dtfs/dtfsprobe.c logstore/logdrain.c logstore/logcompat.c toolchain/dobj.c toolchain/darc.c toolchain/dlink.c toolchain/objdump.c
CHECK_ASMS = $(CHECK_SRCS:%.c=$(USERLAND_BUILD)/check/%.s) $(USERLAND_BUILD)/check/edcore/edcore_s6.s $(USERLAND_BUILD)/check/edcore/edcore_a7.s $(USERLAND_BUILD)/check/edcore/edcore_line_s6.s $(USERLAND_BUILD)/check/edcore/edcore_line_a7.s $(USERLAND_BUILD)/check/edcore/edcore_s6_transform.s
COMMON_C_SRCS = libc/u.c libc/text.c
COMMON_S_SRCS = libc/crt0.s libc/syscall.s libc/syscall_helpers.s $(GCC_STARTUP_SRC)

INIT_PROFILE ?= full
ifneq ($(filter $(INIT_PROFILE),full minimal),$(INIT_PROFILE))
$(error INIT_PROFILE must be full or minimal)
endif
INIT_FEATURE_STAMP = $(USERLAND_BUILD)/.init-profile-$(INIT_PROFILE)
INIT_C_SRCS = libc/u.c
INIT_SYSCALL_NAMES = dsys_exit dsys_stat dsys_writechar dsys_run \
        dsys_wait dsys_getpid dsys_sleep dsys_ttyctl
INIT_FEATURE_FLAGS = -DU_LIBC_CONFIG -DU_LIBC_PACKED_ONLY -DU_LIBC_NATIVE_OUTPUT -DULOG_STACK_RECORD
ifeq ($(INIT_PROFILE),minimal)
INIT_INITTAB_TEXT ?= $(PROJECT_ROOT)/userland/config/inittab.lowmem
INIT_GENERATED_DIR = $(USERLAND_BUILD)/init/generated
INIT_GENERATED_HEADER = $(INIT_GENERATED_DIR)/inittab-generated.h
INIT_FEATURE_FLAGS += -Dminimal -I$(INIT_GENERATED_DIR)
else
INIT_C_SRCS += libc/text_direct.c libc/config_s6.c libc/logevent.c
INIT_SYSCALL_NAMES += dsys_open dsys_close dsys_read_words dsys_gettime dsys_logctl dsys_storagectl
endif
INIT_C_SRCS += init/init.c
INIT_C_OBJS = $(INIT_C_SRCS:%.c=$(USERLAND_BUILD)/init/%.dobj)
INIT_S_OBJS = $(filter-out %/libc/syscall_helpers.dobj,$(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/init/%.dobj)) \
        $(addprefix $(USERLAND_BUILD)/init/libc/,uint-s6.dobj put-s6.dobj)
ifeq ($(INIT_PROFILE),full)
INIT_S_OBJS += $(addprefix $(USERLAND_BUILD)/init/libc/,s6_find.dobj s6_slice.dobj s6_uint.dobj)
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
LOGIN_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/login/%.dobj) \
	$(USERLAND_BUILD)/login/libc/s6_uint.dobj
LOGIN_DXR = $(USERLAND_BUILD)/login.dxr
LOGIN_MAP = $(USERLAND_BUILD)/login.map

include dsh/dsh_features.mk

DSH_C_SRCS = libc/u.c libc/text.c dsh/dsh_s6.c dsh/dsh_s6_text.c dsh/dsh_lex.c dsh/dsh_postfix_parse.c dsh/dsh_env.c dsh/dsh_heap.c dsh/dsh_exec.c dsh/dsh.c dsh/dsh_interactive.c dsh/dsh_init.c libregsix/regsix-glob.c
ifneq ($(DSH_PROFILE),minimal)
DSH_C_SRCS += dsh/dsh_regex.c libregsix/regsix-comp.c libregsix/regsix-exec.c libregsix/regsix-capture.c
endif
ifeq ($(DSH_ENABLE_EDITOR),1)
DSH_C_SRCS += edcore/edcore_line_s6.c
endif
ifeq ($(DSH_ENABLE_COMPLETION),1)
DSH_C_SRCS += dsh/dsh_complete.c dsh/dsh_semantic.c
endif
DSH_C_OBJS = $(DSH_C_SRCS:%.c=$(USERLAND_BUILD)/dsh/%.dobj)
# The native option scanner is shared by GCC and KCC. Preserve its
# established link position in the closed-C minimal image.
DSH_C_OBJS := $(word 1,$(DSH_C_OBJS)) $(word 2,$(DSH_C_OBJS)) $(USERLAND_BUILD)/dsh/libc/s6_getopt.dobj $(wordlist 3,999,$(DSH_C_OBJS))
ifeq ($(COMPILER):$(DSH_PROFILE),gcc:minimal)
DSH_C_OBJS += $(USERLAND_BUILD)/dsh/libc/u_s6_truncate.dobj
DSH_C_OBJS := $(patsubst %/libc/text.dobj,%/libc/text_direct.dobj,$(DSH_C_OBJS))
DSH_C_OBJS += $(USERLAND_BUILD)/dsh/dsh/dsh_heap_padding.dobj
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
DSH_S_SRCS = $(filter-out libc/syscall_helpers.s,$(COMMON_S_SRCS)) dsh/dsh_var_pdp6.s libc/s6_uint.s libc/s6_slice.s libc/s6_find.s libc/s6_digit.s libc/s6_join.s libc/put-s6.s
ifneq ($(DSH_PROFILE),minimal)
DSH_S_SRCS += libregsix/regsix-boundary.s libregsix/regsix-expand.s
endif
ifeq ($(DSH_ENABLE_EDITOR),1)
DSH_S_SRCS += edcore/edcore_s6.s
endif
ifeq ($(DSH_ENABLE_COMPLETION),1)
DSH_S_SRCS += libhelp/sixmd-desc.s libhelp/sixmd-bundle.s
endif
ifneq ($(filter 1,$(DSH_ENABLE_HISTORY) $(DSH_ENABLE_COMPLETION)),)
DSH_S_SRCS += libc/s6_match.s
endif
# Both compilers disable the C output helpers with U_LIBC_NATIVE_OUTPUT.
# The replacement library uses the common native calling convention.
DSH_S_SRCS += libc/puts.s libc/put-uint.s libc/put-octal.s libc/uint-s6.s
DSH_S_SRCS += dsh/dsh_s6_pdp6.s dsh/dsh_s6_copy.s
ifeq ($(COMPILER),gcc)
DSH_S_SRCS += dsh/dsh_env_encode_pdp6.s dsh/dsh_run_append_pdp6.s dsh/dsh_argv_pdp6.s
else
# KCC emits a memset call for the aggregate initialization in dsh_init.
DSH_COMMON_LIBC_OBJS = $(USERLAND_BUILD)/dsh/libc/memset.dobj
endif
DSH_S_OBJS = $(DSH_S_SRCS:%.s=$(USERLAND_BUILD)/dsh/%.dobj) $(DSH_COMMON_LIBC_OBJS)
DSH_DXR = $(USERLAND_BUILD)/dsh.dxr
DSH_MAP = $(USERLAND_BUILD)/dsh.map
DSH_FOLD_PLAN = $(USERLAND_BUILD)/dsh.fold
DSH_FEATURE_STAMP = $(USERLAND_BUILD)/.dsh-features

COMMON_STARTUP_SRCS = $(filter-out libc/syscall.s libc/syscall_helpers.s,$(COMMON_S_SRCS))
COMMAND_S_OBJS = $(COMMON_STARTUP_SRCS:%.s=$(USERLAND_BUILD)/common/%.dobj)

UTILITY_C_SRCS = $(COMMON_C_SRCS) exec/utility.c exec/utility_standalone.c
UTILITY_MISC_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/utility-misc/%.dobj)
UTILITY_TEXT_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/utility-text/%.dobj)
UTILITY_DOC_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/utility-doc/%.dobj)

XARGS_C_SRCS = exec/xargs.c
XARGS_C_OBJS = $(XARGS_C_SRCS:%.c=$(USERLAND_BUILD)/xargs/%.dobj)
XARGS_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/xargs/%.dobj)
XARGS_DXR = $(USERLAND_BUILD)/xargs.dxr
XARGS_MAP = $(USERLAND_BUILD)/xargs.map

SED_C_SRCS = $(COMMON_C_SRCS) libc/stdlib.c exec/sed.c
SED_C_OBJS = $(SED_C_SRCS:%.c=$(USERLAND_BUILD)/sed/%.dobj)
SED_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/sed/%.dobj) \
        $(USERLAND_BUILD)/sed/libc/s6_slice.dobj $(USERLAND_BUILD)/sed/libc/s6_find.dobj $(USERLAND_BUILD)/sed/libc/s6_digit.dobj $(USERLAND_BUILD)/sed/libc/s6_uint.dobj
SED_DXR = $(USERLAND_BUILD)/sed.dxr
SED_MAP = $(USERLAND_BUILD)/sed.map

CONFIGCTL_C_SRCS = $(COMMON_C_SRCS) exec/configctl.c
CONFIGCTL_C_OBJS = $(CONFIGCTL_C_SRCS:%.c=$(USERLAND_BUILD)/configctl/%.dobj)
CONFIGCTL_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/configctl/%.dobj)
CONFIGCTL_DXR = $(USERLAND_BUILD)/configctl.dxr
CONFIGCTL_MAP = $(USERLAND_BUILD)/configctl.map

MAKE_C_SRCS = $(COMMON_C_SRCS) libc/stdlib.c exec/make.c
MAKE_C_OBJS = $(MAKE_C_SRCS:%.c=$(USERLAND_BUILD)/make/%.dobj)
MAKE_S_SRCS = $(COMMON_S_SRCS)
MAKE_COMMON_LIBC_OBJS = $(addprefix $(USERLAND_BUILD)/make/libc/,memcpy.dobj memset.dobj memcmp.dobj strlen.dobj strcmp.dobj strncmp.dobj)
MAKE_S_OBJS = $(MAKE_S_SRCS:%.s=$(USERLAND_BUILD)/make/%.dobj) $(MAKE_COMMON_LIBC_OBJS)
MAKE_STRING_COMMON_LIBC_OBJS = $(addprefix $(USERLAND_BUILD)/make/libc/,strcpy.dobj strncpy.dobj strcat.dobj strncat.dobj strchr.dobj strrchr.dobj strcspn.dobj strtok.dobj)
MAKE_STRING_LIB = $(USERLAND_BUILD)/make/string.a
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
COMMAND_PROGRAMS = ECHO CAT LS MKDIR RM PWD READLINK REALPATH STAT TOUCH DATE RMDIR CP CHMOD INSTALL \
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
REGSIX_LIB = $(USERLAND_BUILD)/libregsix.darc
REGSIX_OBJS = $(addprefix $(USERLAND_BUILD)/libregsix/,regsix-comp.dobj regsix-exec.dobj regsix-capture.dobj regsix-expand.dobj regsix-glob.dobj regsix-boundary.dobj)

HELP_LIB = $(USERLAND_BUILD)/libhelp.darc
HELP_LIB_OBJS = $(addprefix $(USERLAND_BUILD)/utility-doc/libhelp/,sixmd-render.dobj sixmd-topic.dobj)
COMMAND_MEMBER_OBJS = $(addprefix $(USERLAND_BUILD)/command-member/,$(addsuffix .dobj,$(COMMAND_PROGRAMS)))
# Common ordinary utility library, built once per target compiler.
# Compact stream and DSH profiles retain their explicitly selected objects.
USER_LIBC = $(USERLAND_BUILD)/libc.a
USER_LIBSYS = $(USERLAND_BUILD)/libsys.a
USER_LIBSYS_OBJS = $(addprefix $(USERLAND_BUILD)/common/libc/,syscall.dobj syscall_helpers.dobj)
USER_LIBC_OBJS = $(COMMON_C_SRCS:%.c=$(USERLAND_BUILD)/common/%.dobj) \
        $(addprefix $(USERLAND_BUILD)/common/libc/,word-copy.dobj word-skip.dobj s6_find.dobj s6_digit.dobj s6_slice.dobj s6_uint.dobj cat_stream.dobj s6rec-prefix.dobj cat_format.dobj cat-copy-line.dobj volume_id.dobj volume_id_time.dobj cmp.dobj s6-getflags.dobj s6_getopt.dobj)
COMMAND_LIB_OBJS = $(COMMAND_MEMBER_OBJS)
UTILITY_MISC_MEMBER_OBJS = $(addprefix $(USERLAND_BUILD)/utility-member-misc/,$(addsuffix .dobj,$(UTILITY_MISC_PROGRAMS)))
UTILITY_TEXT_MEMBER_OBJS = $(addprefix $(USERLAND_BUILD)/utility-member-text/,$(addsuffix .dobj,$(UTILITY_TEXT_PROGRAMS)))
UTILITY_DOC_MEMBER_OBJS = $(addprefix $(USERLAND_BUILD)/utility-member-doc/,$(addsuffix .dobj,$(UTILITY_DOC_PROGRAMS)))
UTILITY_MISC_LIB_OBJS = $(UTILITY_MISC_MEMBER_OBJS)
UTILITY_TEXT_LIB_OBJS = $(UTILITY_TEXT_MEMBER_OBJS)
UTILITY_DOC_LIB_OBJS = $(UTILITY_DOC_MEMBER_OBJS)

# Compact stream programs use the same libc implementations, but omit
# unrelated string conversion/dirent code and unused syscall veneers.
# Ordinary command and utility libraries remain unchanged.
STREAM_SYSCALL_NAMES = dsys_exit dsys_open dsys_close dsys_read_words \
        dsys_write_words dsys_writechar dsys_procctl
# Automatic host DLINK stack sizing for qualified compact stream programs.
STACK_LINK = --stack-auto
STACK_LINK_DEP != command -v "$(DLINK)" 2>/dev/null || echo "$(DLINK)"
STREAM_ROOT = $(USERLAND_BUILD)/stream/libc
STREAM_COMMON = $(addprefix $(STREAM_ROOT)/,crt0.dobj syscall.dobj \
        $(notdir $(GCC_STARTUP_SRC:.s=.dobj)) u.dobj puts.dobj \
        put-s6.dobj s6-getflags.dobj write-words-all.dobj)
STREAM_CMP = $(STREAM_COMMON) $(addprefix $(STREAM_ROOT)/, \
        put-uint.dobj put-octal.dobj uint-s6.dobj \
        word-equal-prefix.dobj s6-decimal36.dobj)
STREAM_CAT = $(STREAM_COMMON) $(STREAM_ROOT)/uint-s6.dobj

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
LOGDRAIN_S_OBJS = $(COMMON_S_SRCS:%.s=$(USERLAND_BUILD)/logdrain/%.dobj) \
	$(USERLAND_BUILD)/logdrain/libc/s6_uint.dobj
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
DLINK_COMMON_LIBC_OBJS = $(addprefix $(USERLAND_BUILD)/dlink/libc/,memcpy.dobj memset.dobj)
DLINK_S_OBJS = $(TOOLCHAIN_S_SRCS:%.s=$(USERLAND_BUILD)/dlink/%.dobj) $(DLINK_COMMON_LIBC_OBJS)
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
	DAIMOS_REPO="$(PROJECT_ROOT)" sh "$(PROJECT_ROOT)/../daimos-testkit/tests/host/daimos-native-tools.sh"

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

$(USERLAND_BUILD)/check/edcore/edcore_s6.s $(USERLAND_BUILD)/check/edcore/edcore_a7.s: edcore/edcore.h edcore/edcore_packed.inc
$(USERLAND_BUILD)/check/edcore/edcore_a7.s: edcore/edcore_splice.inc
$(USERLAND_BUILD)/check/edcore/edcore_s6_transform.s: edcore/edcore.h edcore/edcore_splice.inc
$(USERLAND_BUILD)/check/edcore/edcore_line_s6.s $(USERLAND_BUILD)/check/edcore/edcore_line_a7.s: edcore/edcore.h edcore/edcore_line.inc

$(INIT_FEATURE_STAMP):
	@mkdir -p $(dir $@)
	@rm -f $(USERLAND_BUILD)/.init-profile-*
	@touch $@

ifeq ($(INIT_PROFILE),minimal)
.PHONY: force-init-config
$(INIT_GENERATED_HEADER): $(INIT_INITTAB_TEXT) init/inittab-header.py force-init-config
	@mkdir -p $(dir $@)
	python3 init/inittab-header.py "$(INIT_INITTAB_TEXT)" "$@"

$(USERLAND_BUILD)/init/init/init.dobj: $(INIT_GENERATED_HEADER)
endif

$(USERLAND_BUILD)/init/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP) $(INIT_FEATURE_STAMP) Makefile
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) $(INIT_FEATURE_FLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/init/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(USERLAND_BUILD)/init/libc/syscall.dobj: libc/syscall.s libc/syscall-select.awk Makefile $(INIT_FEATURE_STAMP)
	@mkdir -p $(dir $@)
	awk -v names='$(INIT_SYSCALL_NAMES)' -f libc/syscall-select.awk $< > $(@:.dobj=-selected.s).new
	mv $(@:.dobj=-selected.s).new $(@:.dobj=-selected.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=-selected.s)

$(USERLAND_BUILD)/login/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/login/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

.PHONY: force-dsh-features
$(DSH_FEATURE_STAMP): force-dsh-features
	@mkdir -p $(dir $@)
	@set -e; printf '%s\n' '$(DSH_FEATURE_KEY)' > $@.new; \
	if cmp -s $@.new $@; then rm -f $@.new; else mv $@.new $@; fi

define DSH_COMPILE_C
	mkdir -p $(dir $@)
	$(KCC) $(filter-out -DDSH_MINIMAL_PROFILE=% -DDSH_ENABLE_EDITOR=% -DDSH_ENABLE_HISTORY=% -DDSH_ENABLE_COMPLETION=%,$(KCCFLAGS)) $(DSH_FEATURE_FLAGS) $(DSH_LIBC_FLAGS) $(DSH_NATIVE_FLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)
endef

$(USERLAND_BUILD)/dsh/%.dobj: %.c $(DSH_FEATURE_STAMP) $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	$(DSH_COMPILE_C)

# Native decoder and lookup use the same SIXMD format as the installed
# daimos-tools host reference. Select assembly explicitly.
$(addprefix $(USERLAND_BUILD)/dsh/libhelp/,sixmd-desc.dobj sixmd-bundle.dobj): $(USERLAND_BUILD)/dsh/libhelp/%.dobj: libhelp/%.s $(SIXMD_SOURCE_DIR)/sixmd-desc.h $(SIXMD_SOURCE_DIR)/sixmd-bundle.h Makefile
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(USERLAND_BUILD)/dsh/libc/syscall.dobj: libc/syscall.s libc/syscall-select.awk Makefile $(DSH_FEATURE_STAMP)
	mkdir -p $(dir $@)
	awk -v names='$(DSH_SYSCALL_NAMES)' -f libc/syscall-select.awk $< > $(@:.dobj=-selected.s).new
	mv $(@:.dobj=-selected.s).new $(@:.dobj=-selected.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=-selected.s)

ifeq ($(COMPILER):$(DSH_PROFILE),gcc:minimal)
$(USERLAND_BUILD)/dsh/dsh/dsh_var_pdp6.dobj: dsh/dsh_var_pdp6.s $(DSH_FEATURE_STAMP) Makefile
	mkdir -p $(dir $@)
	{ printf '.equ DSH_SPARSE,1\n'; cat $<; } > $(@:.dobj=-sparse.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=-sparse.s)
endif

$(USERLAND_BUILD)/dsh/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(INIT_DXR): $(INIT_C_OBJS) $(INIT_S_OBJS) $(INIT_FEATURE_STAMP) Makefile
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(INIT_MAP) $(INIT_S_OBJS) $(INIT_C_OBJS) $(TARGET_LINK_LIBS)

$(USERLAND_BUILD)/mountall/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/mountall/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(MOUNTALL_DXR): $(MOUNTALL_C_OBJS) $(MOUNTALL_S_OBJS) $(P10_COMMON_LIBC)
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(MOUNTALL_MAP) $(MOUNTALL_S_OBJS) $(MOUNTALL_C_OBJS) $(P10_COMMON_LIBC) $(TARGET_LINK_LIBS)

$(LOGIN_DXR): $(LOGIN_C_OBJS) $(LOGIN_S_OBJS) $(P10_COMMON_LIBC)
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(LOGIN_MAP) $(LOGIN_S_OBJS) $(LOGIN_C_OBJS) $(P10_COMMON_LIBC) $(TARGET_LINK_LIBS)

# DSH uses the same relocation-safe two-word folding floor as KCORE.
# One-word runs are intentionally excluded; two-word runs keep the KCC
# image below the EXEC limit without removing shell features or BSS.
$(DSH_FOLD_PLAN): $(DSH_S_OBJS) $(DSH_C_OBJS) $(P10FOLD_TOOL_DEP) $(DSH_FEATURE_STAMP) Makefile
	$(P10FOLD) -m 2 -P $@ $(DSH_S_OBJS) $(DSH_C_OBJS) >/dev/null

# Shared parser/argument structure sizes are ABI within the shell build.
# DSH consumes native packed records; leave full C-string helpers in
# all other userland builds. Both profiles use the same packed API.
ifeq ($(COMPILER),gcc)
$(USERLAND_BUILD)/dsh/dsh/dsh_exec.dobj: DSH_NATIVE_FLAGS = -DDSH_NATIVE_RUN -DDSH_NATIVE_ARGV $(if $(filter minimal,$(DSH_PROFILE)),-DDSH_NATIVE_TRUNCATE)
$(USERLAND_BUILD)/dsh/dsh/dsh_env.dobj: DSH_NATIVE_FLAGS = -DDSH_NATIVE_OUTPUT
endif
$(USERLAND_BUILD)/dsh/dsh/dsh_s6.dobj: DSH_NATIVE_FLAGS = -DDSH_NATIVE_OUTPUT
$(USERLAND_BUILD)/dsh/dsh/dsh_s6.dobj: Makefile
$(USERLAND_BUILD)/dsh/libc/u.dobj $(USERLAND_BUILD)/dsh/libc/text.dobj: DSH_LIBC_FLAGS = -DU_LIBC_PACKED_ONLY
$(USERLAND_BUILD)/dsh/libc/u.dobj: DSH_NATIVE_FLAGS = -DU_LIBC_NATIVE_OUTPUT $(if $(and $(filter gcc,$(COMPILER)),$(filter minimal,$(DSH_PROFILE))),-DU_TEXT_SINK_ALLOC=dsh_heap_alloc -DU_TEXT_SINK_FREE=dsh_heap_free)
$(USERLAND_BUILD)/dsh/libc/u.dobj $(USERLAND_BUILD)/dsh/libc/text.dobj: libc/u.h libc/text.h Makefile
$(USERLAND_BUILD)/dsh/dsh/dsh_exec.dobj: libc/s6_getopt.h libregsix/regsix.h

$(filter %/regsix-glob.dobj %/regsix-comp.dobj %/regsix-exec.dobj %/regsix-capture.dobj,$(DSH_C_OBJS)): libregsix/regsix.h libregsix/regsix-internal.h
$(filter %/dsh_regex.dobj %/dsh_exec.dobj %/dsh_interactive.dobj,$(DSH_C_OBJS)): dsh/dsh_regex.h libregsix/regsix.h
# Production uses native byte-pointer expansion and boundary predicates.
# Select assembly explicitly; C implementations are host references.
$(addprefix $(USERLAND_BUILD)/dsh/libregsix/,regsix-boundary.dobj regsix-expand.dobj): $(USERLAND_BUILD)/dsh/libregsix/%.dobj: libregsix/%.s Makefile
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(USERLAND_BUILD)/dsh/libc/s6_getopt.dobj: libc/s6_getopt.h
$(USERLAND_BUILD)/dsh/libc/u_s6_truncate.dobj: libc/u.h
$(USERLAND_BUILD)/dsh/dsh/dsh_heap_pdp6.dobj: dsh/dsh_heap.h
$(USERLAND_BUILD)/dsh/dsh/dsh_exec.dobj: Makefile dsh/dsh_pipe_worker.h dsh/dsh_pipe_functions.h dsh/dsh_pipe_ir.h dsh/dsh_postfix.h

$(filter-out %/libc/u.dobj %/libc/text.dobj,$(DSH_C_OBJS)): dsh/dsh.h dsh/dsh_parse.h dsh/dsh_lex.h $(PROJECT_ROOT)/system/kernel/proc/syscall.h
$(filter %/dsh/dsh_heap.dobj %/dsh/dsh_exec.dobj %/dsh/dsh.dobj %/dsh/dsh_interactive.dobj %/dsh/dsh_regex.dobj,$(DSH_C_OBJS)): dsh/dsh_heap.h
$(filter %/dsh/dsh_interactive.dobj %/edcore/edcore_line_s6.dobj,$(DSH_C_OBJS)): edcore/edcore.h edcore/edcore_packed.inc edcore/edcore_line.inc
$(filter %/dsh/dsh.dobj %/dsh/dsh_interactive.dobj,$(DSH_C_OBJS)): dsh/dsh_interactive.h
$(filter %/dsh/dsh.dobj %/dsh/dsh_init.dobj,$(DSH_C_OBJS)): dsh/dsh_init.h
$(filter %/exec/make.dobj,$(MAKE_C_OBJS)) $(filter %/exec/xargs.dobj,$(XARGS_C_OBJS)): $(PROJECT_ROOT)/system/kernel/proc/syscall.h

$(filter %/dsh_semantic.dobj %/dsh_complete.dobj,$(DSH_C_OBJS)): $(SIXMD_SOURCE_DIR)/sixmd-desc.h $(SIXMD_SOURCE_DIR)/sixmd-bundle.h

# GCC uses the shared native71 frame passes. Minimal retains its
# PURE startup layout; standard keeps its full reader and
# original non-PURE link. KCC retains its existing link recipe.
DSH_STRIP = $(if $(filter minimal,$(DSH_PROFILE)),--strip-unused)
ifeq ($(COMPILER),gcc)
DSH_LAYOUT_TOOLS = $(addprefix $(PROJECT_ROOT)/tools/host/,dsh-layout.py p10frame-share.py p10frame-extend.py)
ifeq ($(DSH_PROFILE),minimal)
DSH_LAYOUT_INPUT = $(firstword $(DSH_S_OBJS)) $(filter-out $(firstword $(DSH_S_OBJS)) %/dsh_argv_pdp6.dobj,$(DSH_S_OBJS)) $(DSH_C_OBJS)
else
# Use a separate object so overlays with trailing manifest storage
# never inherit the flat shell's exclusive BSS marker contract.
DSH_GAP_HEAP = $(USERLAND_BUILD)/dsh/mapped/dsh_heap.dobj
$(DSH_GAP_HEAP): DSH_NATIVE_FLAGS = -DDSH_HEAP_PADDING
$(DSH_GAP_HEAP): dsh/dsh_heap.c dsh/dsh_heap.h $(DSH_FEATURE_STAMP) $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP) Makefile
	$(DSH_COMPILE_C)
DSH_LAYOUT_INPUT = $(DSH_S_OBJS) $(subst $(USERLAND_BUILD)/dsh/dsh/dsh_heap.dobj,$(DSH_GAP_HEAP),$(DSH_C_OBJS)) $(USERLAND_BUILD)/dsh/dsh/dsh_heap_padding.dobj $(TARGET_LINK_LIBS)
endif
$(DSH_DXR): $(DSH_LAYOUT_INPUT) $(DSH_LAYOUT_TOOLS) $(P10FOLD_TOOL_DEP) Makefile
	python3 $(firstword $(DSH_LAYOUT_TOOLS)) --profile $(DSH_PROFILE) --output $@ --map $(DSH_MAP) --fold $(DSH_FOLD_PLAN) --linker $(DLINK) --fold-tool $(P10FOLD) $(DSH_LAYOUT_INPUT)
else
$(DSH_DXR): $(DSH_C_OBJS) $(DSH_S_OBJS) $(DSH_FOLD_PLAN) Makefile
	$(DLINK) $(DSH_STRIP) --daimos-uuo-relax -b 020 --fold-plan $(DSH_FOLD_PLAN) -o $@ -M $(DSH_MAP) $(DSH_S_OBJS) $(DSH_C_OBJS) $(TARGET_LINK_LIBS)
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
# Share the existing DAS DOVL implementation and verified packer.
DAS_REPO ?= $(PROJECT_ROOT)/../das
PDP10_OVLPACK ?= $(PDP10_PREFIX)/bin/ovlpack
DSH_OVLPACK_FLAGS = --manifest-symbol das_overlay_manifest --window-symbol das_overlay_window
DSH_OVL_DIR = $(USERLAND_BUILD)/dsh-overlay
# V198 GCC flat lexer/postfix parser: 1623 TEXT plus 3 words slack.
DSH_OVL_WINDOW ?= 1626
DSH_OVL_RESIDENT = $(filter-out %/dsh/dsh_init.dobj %/dsh/dsh_lex.dobj %/dsh/dsh_postfix_parse.dobj,$(DSH_C_OBJS))
DSH_OVL_HEADERS = dsh/dsh_overlay.h dsh/dsh_init.h dsh/dsh_lex.h dsh/dsh_parse.h dsh/dsh_postfix.h dsh/dsh.h
DSH_OVL_FLAGS = $(GCCFLAGS) $(DSH_FEATURE_FLAGS) $(CPPFLAGS) -I$(DAS_REPO)

# Experimental conditional interactive window, minimal profile only.
DSH_DYNAMIC_INTERACTIVE ?= 0
ifneq ($(filter 1 2,$(DSH_DYNAMIC_INTERACTIVE)),)
DSH_OVL_DIR = $(USERLAND_BUILD)/dsh-overlay-interactive
DSH_OVL_RESIDENT := $(filter-out %/dsh/dsh_interactive.dobj,$(DSH_OVL_RESIDENT))
DSH_OVL_FLAGS += -DDSH_DYNAMIC_INTERACTIVE
DSH_OVL_HEADERS += dsh/dsh_interactive_overlay.h dsh/dsh_interactive.h
ifeq ($(DSH_DYNAMIC_INTERACTIVE),2)
DSH_INT_CAPACITY ?= 429
else
DSH_INT_CAPACITY ?= 512
endif
DSH_INT_DISPATCH = $(DSH_OVL_DIR)/interactive-dispatch.dobj
ifeq ($(DSH_DYNAMIC_INTERACTIVE),2)
DSH_OVL_DIR = $(USERLAND_BUILD)/dsh-overlay-chained
DSH_OVL_FLAGS += -DDAS_OVL_CHAIN
endif
endif

.PHONY: dsh-overlay
ifeq ($(COMPILER)-$(DSH_FEATURE_KEY),gcc-minimal-000)
dsh-overlay: $(DSH_OVL_DIR)/dsh.dxr $(DSH_OVL_DIR)/DSHOVL

$(DSH_OVL_DIR)/init.s: dsh/dsh_overlay_stage.c dsh/dsh_init.c $(DSH_OVL_HEADERS) $(KCC_TOOL_DEP) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(PDP10_GCC) $(DSH_OVL_FLAGS) -DDSH_OVERLAY_STAGE=0 -S $< -o $@
	printf '\n\t.entry dsh_init_entry\n' >> $@

$(DSH_OVL_DIR)/parse.s: dsh/dsh_overlay_stage.c dsh/dsh_lex.c dsh/dsh_postfix_parse.c $(DSH_OVL_HEADERS) $(KCC_TOOL_DEP) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(PDP10_GCC) $(DSH_OVL_FLAGS) -DDSH_OVERLAY_STAGE=1 -S $< -o $@
	printf '\n\t.entry dsh_parse_entry\n' >> $@

$(DSH_OVL_DIR)/dispatch.s: dsh/dsh_overlay.c $(DSH_OVL_HEADERS) $(DAS_REPO)/das_overlay.h $(KCC_TOOL_DEP) Makefile $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(PDP10_GCC) $(DSH_OVL_FLAGS) -DDSH_OVERLAY_WINDOW=$(DSH_OVL_WINDOW) -S $< -o $@

$(DSH_OVL_DIR)/loader.s: $(DAS_REPO)/das_overlay.c $(DAS_REPO)/das_overlay.h $(KCC_TOOL_DEP) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(PDP10_GCC) $(DSH_OVL_FLAGS) -S $< -o $@

$(DSH_OVL_DIR)/%.dobj: $(DSH_OVL_DIR)/%.s
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(DSH_OVL_DIR)/placeholder.s: $(PDP10_OVLPACK)
	mkdir -p $(dir $@)
	$< $(DSH_OVLPACK_FLAGS) --placeholder $@ --count 2

DSH_OVL_LINK = $(DSH_S_OBJS) $(DSH_OVL_RESIDENT) $(DSH_OVL_DIR)/dispatch.dobj $(DSH_OVL_DIR)/loader.dobj $(DSH_INT_DISPATCH)
$(DSH_OVL_DIR)/resident.fold: $(DSH_OVL_LINK) Makefile
	$(P10FOLD) -m 2 -P $@ $(DSH_OVL_LINK) >/dev/null

ifneq ($(filter 1 2,$(DSH_DYNAMIC_INTERACTIVE)),)
include dsh/dsh-overlay.mk
else
$(DSH_OVL_DIR)/dsh.dxr $(DSH_OVL_DIR)/DSHOVL &: $(DSH_OVL_LINK) $(DSH_OVL_DIR)/resident.fold $(DSH_OVL_DIR)/placeholder.dobj $(DSH_OVL_DIR)/init.dobj $(DSH_OVL_DIR)/parse.dobj $(PDP10_OVLPACK) Makefile
	@set -eu; work=$$(mktemp -d '$(DSH_OVL_DIR)/pair.XXXXXX'); \
	$(DLINK) --daimos-uuo-relax -b 020 --fold-plan $(DSH_OVL_DIR)/resident.fold -o "$$work/pre.dxr" -M "$$work/pre.map" $(DSH_OVL_LINK) $(DSH_OVL_DIR)/placeholder.dobj $(TARGET_LINK_LIBS); \
	$(PDP10_OVLPACK) $(DSH_OVLPACK_FLAGS) --stream-order 0,1 --capacity $(DSH_OVL_WINDOW) --resident-map "$$work/pre.map" --resident-image "$$work/pre.dxr" --dlink "$(shell command -v $(DLINK))" --out "$$work/overlays" $(DSH_OVL_DIR)/init.dobj $(DSH_OVL_DIR)/parse.dobj; \
	$(DAS) $(DASFLAGS) -C -O "$$work/manifest.dobj" "$$work/overlays/manifest.s"; \
	$(DLINK) --daimos-uuo-relax -b 020 --fold-plan $(DSH_OVL_DIR)/resident.fold -o "$$work/dsh.dxr" -M "$$work/dsh.map" $(DSH_OVL_LINK) "$$work/manifest.dobj" $(TARGET_LINK_LIBS); \
	$(PDP10_OVLPACK) $(DSH_OVLPACK_FLAGS) --stream-order 0,1 --verify-bundle "$$work/overlays/DOVL" --resident-map "$$work/pre.map" --resident-image "$$work/pre.dxr" --final-map "$$work/dsh.map" --final-image "$$work/dsh.dxr"; \
	cp "$$work/dsh.map" $(DSH_OVL_DIR)/dsh.map; \
	cp "$$work/overlays/DOVL" $(DSH_OVL_DIR)/DSHOVL; \
	cp "$$work/dsh.dxr" $(DSH_OVL_DIR)/dsh.dxr; \
	printf 'DSH overlay evidence: %s\n' "$$work"
endif
else
dsh-overlay:
	@echo 'dsh-overlay requires COMPILER=gcc DSH_PROFILE=minimal' >&2
	@exit 1
endif

$(USERLAND_BUILD)/command/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/command/%.dobj: %.s
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(USERLAND_BUILD)/common/%.dobj: %.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP) Makefile
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(USERLAND_BUILD)/common/%.dobj: %.s Makefile
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(USER_LIBSYS): $(USER_LIBSYS_OBJS) Makefile
	$(DARC) -o $@ $(USER_LIBSYS_OBJS)

$(USER_LIBC): $(USER_LIBC_OBJS) Makefile
	$(DARC) -o $@ $(USER_LIBC_OBJS)

$(COMMAND_LIB): $(COMMAND_LIB_OBJS) Makefile
	$(DARC) -o $@ $(COMMAND_LIB_OBJS)

$(UTILITY_MISC_LIB): $(UTILITY_MISC_LIB_OBJS) Makefile
	$(DARC) -o $@ $(UTILITY_MISC_LIB_OBJS)

$(UTILITY_TEXT_LIB): $(UTILITY_TEXT_LIB_OBJS) Makefile
	$(DARC) -o $@ $(UTILITY_TEXT_LIB_OBJS)

$(filter-out %/regsix-boundary.dobj %/regsix-expand.dobj,$(REGSIX_OBJS)): $(USERLAND_BUILD)/libregsix/%.dobj: libregsix/%.c libregsix/regsix.h libregsix/regsix-internal.h $(COMPILER_STAMP)
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(addprefix $(USERLAND_BUILD)/libregsix/,regsix-boundary.dobj regsix-expand.dobj): $(USERLAND_BUILD)/libregsix/%.dobj: libregsix/%.s Makefile
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<

$(REGSIX_LIB): $(REGSIX_OBJS) Makefile
	$(DARC) -o $@ $(REGSIX_OBJS)

$(HELP_LIB): $(HELP_LIB_OBJS)
	$(DARC) -o $@ $(HELP_LIB_OBJS)

$(HELP_LIB_OBJS): libhelp/sixmd.h libc/text.h libc/u.h

$(UTILITY_DOC_LIB): $(UTILITY_DOC_LIB_OBJS) Makefile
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

$(USERLAND_BUILD)/program/$(1).dxr: $(USERLAND_BUILD)/program/$(1).dobj $$(if $$(filter CAT,$(1)),$$(STREAM_CAT) $$(STACK_LINK_DEP),$(COMMAND_S_OBJS)) $(COMMAND_LIB) $(USER_LIBC) $$(if $$(filter CAT,$(1)),,$$(USER_LIBSYS))
	$$(DLINK) $$(if $$(filter CAT,$(1)),$$(STACK_LINK)) -o $$@ --daimos-uuo-relax -b 020 -M $$(@:.dxr=.map) $$(if $$(filter CAT,$(1)),$$(STREAM_CAT),$$(COMMAND_S_OBJS)) $$< $$(COMMAND_LIB) $$(USER_LIBC) $$(if $$(filter CAT,$(1)),,$$(USER_LIBSYS)) $$(TARGET_LINK_LIBS)
endef
$(foreach p,$(COMMAND_PROGRAMS),$(eval $(call COMMAND_PROGRAM_template,$(p))))

define UTILITY_PROGRAM_template
$(USERLAND_BUILD)/utility-member-$(2)/$(1).dobj: exec/utility.c exec/utility.h libhelp/sixmd.h $$(if $$(filter GREP,$(1)),libregsix/regsix.h) $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP)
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

$(USERLAND_BUILD)/program/$(1).dxr: $(USERLAND_BUILD)/program/$(1).dobj $$(if $$(filter CMP,$(1)),$$(STREAM_CMP) $$(STACK_LINK_DEP),$(COMMAND_S_OBJS)) $(UTILITY_$(3)_LIB) $$(if $$(filter GREP,$(1)),$$(REGSIX_LIB)) $(USER_LIBC) $$(if $$(filter CMP,$(1)),,$$(USER_LIBSYS)) $$(if $$(filter MAN HELP,$(1)),$$(HELP_LIB)) $$(if $$(filter SORT MAN HELP,$(1)),$$(P10_COMMON_LIBC))
	$$(DLINK) $$(if $$(filter CMP,$(1)),$$(STACK_LINK)) -o $$@ --daimos-uuo-relax -b 020 -M $$(@:.dxr=.map) $$(if $$(filter CMP,$(1)),$$(STREAM_CMP),$$(COMMAND_S_OBJS)) $$< $$(UTILITY_$(3)_LIB) $$(if $$(filter GREP,$(1)),$$(REGSIX_LIB)) $(USER_LIBC) $$(if $$(filter MAN HELP,$(1)),$$(HELP_LIB)) $$(if $$(filter SORT MAN HELP,$(1)),$$(P10_COMMON_LIBC)) $$(if $$(filter CMP,$(1)),,$$(USER_LIBSYS)) $$(TARGET_LINK_LIBS)
endef
$(foreach p,$(UTILITY_MISC_PROGRAMS),$(eval $(call UTILITY_PROGRAM_template,$(p),misc,MISC,1)))
$(foreach p,$(UTILITY_TEXT_PROGRAMS),$(eval $(call UTILITY_PROGRAM_template,$(p),text,TEXT,2)))
$(foreach p,$(UTILITY_DOC_PROGRAMS),$(eval $(call UTILITY_PROGRAM_template,$(p),doc,DOC,3)))

$(STREAM_ROOT)/u.dobj: STREAM_FLAGS = -DU_LIBC_NATIVE_OUTPUT -DU_LIBC_PACKED_ONLY -DU_LIBC_STREAM
$(STREAM_ROOT)/%.dobj: libc/%.c $(KCC_TOOL_DEP) $(KCC_HEADERS) $(COMPILER_STAMP) Makefile
	mkdir -p $(dir $@)
	$(KCC) $(KCCFLAGS) $(CPPFLAGS) $(STREAM_FLAGS) -S $< -o $(@:.dobj=.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=.s)

$(STREAM_ROOT)/syscall.dobj: libc/syscall.s libc/syscall-select.awk Makefile
	mkdir -p $(dir $@)
	awk -v names='$(STREAM_SYSCALL_NAMES)' -f libc/syscall-select.awk $< > $(@:.dobj=-selected.s).new
	mv $(@:.dobj=-selected.s).new $(@:.dobj=-selected.s)
	$(DAS) $(DASFLAGS) -C -O $@ $(@:.dobj=-selected.s)

$(STREAM_ROOT)/%.dobj: libc/%.s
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

$(USERLAND_BUILD)/sed/exec/sed.dobj: libregsix/regsix.h edcore/edcore.h

# Both consumers select the native packed editor; the C variant is the
# host reference. An explicit recipe prevents an implicit C-rule match.
$(USERLAND_BUILD)/dsh/edcore/edcore_s6.dobj $(USERLAND_BUILD)/sed/edcore/edcore_s6.dobj: edcore/edcore_s6.s Makefile
	mkdir -p $(dir $@)
	$(DAS) $(DASFLAGS) -C -O $@ $<
$(USERLAND_BUILD)/sed/edcore/edcore_s6_transform.dobj: edcore/edcore.h edcore/edcore_splice.inc

$(SED_DXR): $(SED_C_OBJS) $(SED_S_OBJS) $(REGSIX_LIB) $(P10_COMMON_LIBC) $(USERLAND_BUILD)/sed/edcore/edcore_s6.dobj $(USERLAND_BUILD)/sed/edcore/edcore_s6_transform.dobj
	$(DLINK) --daimos-uuo-relax -b 020 -o $@ -M $(SED_MAP) $(SED_S_OBJS) $(SED_C_OBJS) $(USERLAND_BUILD)/sed/edcore/edcore_s6.dobj $(USERLAND_BUILD)/sed/edcore/edcore_s6_transform.dobj $(REGSIX_LIB) $(P10_COMMON_LIBC) $(TARGET_LINK_LIBS)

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

# The compiler-neutral sources are already installed by KCC/GCC.
# All native consumers use one assembly rule for the installed sources.
define COMMON_LIBC_RULE
$$($(1)_COMMON_LIBC_OBJS): $(USERLAND_BUILD)/$(2)/libc/%.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-%.s
	mkdir -p $$(dir $$@)
	$$(DAS) $$(DASFLAGS) -C -O $$@ $$<
endef
$(eval $(call COMMON_LIBC_RULE,MAKE,make))
$(eval $(call COMMON_LIBC_RULE,MAKE_STRING,make))
$(eval $(call COMMON_LIBC_RULE,DLINK,dlink))
ifneq ($(DSH_COMMON_LIBC_OBJS),)
$(eval $(call COMMON_LIBC_RULE,DSH,dsh))
endif

$(MAKE_STRING_LIB): $(MAKE_STRING_COMMON_LIBC_OBJS)
	$(DARC) -o $@ $(MAKE_STRING_COMMON_LIBC_OBJS)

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
