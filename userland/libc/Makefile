# DAIMOS PDP-10 C runtime library. Compatible with GNU make and BSD make.
PDP10_PREFIX ?=
P10_COMMON_LIBC_DIR ?= $(PDP10_PREFIX)/lib/kcc/freestanding
LIBC_ROOT != pwd
BUILD_ROOT ?= $(LIBC_ROOT)/../build
BUILD = $(BUILD_ROOT)/libc
# Use the target compiler, not make's built-in host CC=cc.
CC = kcc
DAS = das
DASFLAGS ?= -F
DARC = darc
CFLAGS = -Pgnu99 -O -x=pdp6 -m=gas
CPPFLAGS = -I$(LIBC_ROOT) -I$(PDP10_PREFIX)/lib/kcc/include \
	-I$(LIBC_ROOT)/../../system/kernel/core \
	-I$(LIBC_ROOT)/../../system/kernel/fs \
	-I$(LIBC_ROOT)/../../system/kernel/proc \
	-I$(LIBC_ROOT)/../../system/kernel/storage \
	-I$(PDP10_PREFIX)/include

ASM_SRCS = s6_getopt.s sprintf.s dformat-f0.s s6_join.s s6_slice.s s6_find.s s6_digit.s s6_match.s s6_uint.s uint-s6.s \
	puts.s put-s6.s put-octal.s put-uint.s qsort.s
C_SRCS = stdlib.c printf.c stat_time.c process_ctype.c u.c volume_id.c volume_id_time.c volume_id_text.c
ASM_OBJS = $(BUILD)/s6_getopt.dobj $(BUILD)/memcpy.dobj $(BUILD)/memmove.dobj \
	$(BUILD)/memset.dobj $(BUILD)/memcmp.dobj \
	$(BUILD)/strlen.dobj $(BUILD)/strcmp.dobj \
	$(BUILD)/strncmp.dobj \
	$(BUILD)/sprintf.dobj $(BUILD)/dformat-f0.dobj \
	$(BUILD)/s6_join.dobj $(BUILD)/s6_slice.dobj $(BUILD)/s6_find.dobj $(BUILD)/s6_digit.dobj $(BUILD)/s6_match.dobj $(BUILD)/s6_uint.dobj $(BUILD)/uint-s6.dobj \
	$(BUILD)/puts.dobj $(BUILD)/put-s6.dobj $(BUILD)/put-octal.dobj $(BUILD)/put-uint.dobj \
	$(BUILD)/strcpy.dobj $(BUILD)/strncpy.dobj $(BUILD)/strcat.dobj $(BUILD)/strncat.dobj \
	$(BUILD)/strchr.dobj $(BUILD)/strrchr.dobj $(BUILD)/strcspn.dobj $(BUILD)/strtok.dobj \
	$(BUILD)/qsort.dobj
C_OBJS = $(BUILD)/stdlib.dobj \
	$(BUILD)/printf.dobj \
	$(BUILD)/stat_time.dobj $(BUILD)/process_ctype.dobj $(BUILD)/u.dobj $(BUILD)/volume_id.dobj \
	$(BUILD)/volume_id_time.dobj $(BUILD)/volume_id_text.dobj
OBJS = $(ASM_OBJS) $(C_OBJS)
LIBC = $(BUILD)/libc.a
LIBSYS = $(BUILD)/libsys.a
SYS_OBJS = $(BUILD)/syscall.dobj $(BUILD)/syscall_helpers.dobj

.PHONY: build install clean check-prefix
build: check-prefix $(LIBC) $(LIBSYS)

check-prefix:
	@test -n "$(PDP10_PREFIX)" || { echo "PDP10_PREFIX must be set" >&2; exit 1; }
	@command -v "$(CC)" >/dev/null 2>&1 || { echo "missing compiler: $(CC)" >&2; exit 1; }
	@command -v "$(DAS)" >/dev/null 2>&1 || { echo "missing assembler: $(DAS)" >&2; exit 1; }
	@command -v "$(DARC)" >/dev/null 2>&1 || { echo "missing archiver: $(DARC)" >&2; exit 1; }

# Explicit dependencies avoid dialect-specific pattern rules. Preserve
# the DAIMOS object names while assembling the common memory and string sources.
$(ASM_OBJS) $(SYS_OBJS):
	@mkdir -p "$(BUILD)"
	@src="$@"; src=$${src##*/}; src=$${src%.dobj}.s; \
		case "$$src" in memcpy.s|memmove.s|memset.s|memcmp.s|strlen.s|strcmp.s|strncmp.s|strcpy.s|strncpy.s|strcat.s|strncat.s|strchr.s|strrchr.s|strcspn.s|strtok.s) \
		    src="$(P10_COMMON_LIBC_DIR)/kcc-libc-$$src";; esac; \
		"$(DAS)" $(DASFLAGS) -C -O "$@" "$$src"

$(C_OBJS):
	@mkdir -p "$(BUILD)"
	@src="$@"; src=$${src##*/}; src=$${src%.dobj}; \
		case "$$src" in u) extra=-DU_LIBC_NATIVE_OUTPUT;; *) extra=;; esac; \
		"$(CC)" $(CFLAGS) $(CPPFLAGS) $$extra -S "$$src.c" -o "$(BUILD)/$$src.s"
	@src="$@"; src=$${src%.dobj}.s; \
		"$(DAS)" $(DASFLAGS) -C -O "$@" "$$src"

$(BUILD)/memcpy.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-memcpy.s
$(BUILD)/memmove.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-memmove.s
$(BUILD)/memset.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-memset.s
$(BUILD)/memcmp.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-memcmp.s
$(BUILD)/strlen.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-strlen.s
$(BUILD)/strcmp.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-strcmp.s
$(BUILD)/strncmp.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-strncmp.s
$(BUILD)/syscall.dobj: syscall.s
$(BUILD)/syscall_helpers.dobj: syscall_helpers.s
$(BUILD)/sprintf.dobj: sprintf.s
$(BUILD)/dformat-f0.dobj: dformat-f0.s
$(BUILD)/s6_join.dobj: s6_join.s
$(BUILD)/s6_slice.dobj: s6_slice.s
$(BUILD)/s6_find.dobj: s6_find.s
$(BUILD)/s6_match.dobj: s6_match.s
$(BUILD)/s6_uint.dobj: s6_uint.s
$(BUILD)/uint-s6.dobj: uint-s6.s
$(BUILD)/puts.dobj: puts.s
$(BUILD)/put-s6.dobj: put-s6.s
$(BUILD)/put-octal.dobj: put-octal.s
$(BUILD)/put-uint.dobj: put-uint.s
$(BUILD)/stdlib.dobj: stdlib.c
$(BUILD)/qsort.dobj: qsort.s
$(BUILD)/strcpy.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-strcpy.s
$(BUILD)/strncpy.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-strncpy.s
$(BUILD)/strcat.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-strcat.s
$(BUILD)/strncat.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-strncat.s
$(BUILD)/strchr.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-strchr.s
$(BUILD)/strrchr.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-strrchr.s
$(BUILD)/strcspn.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-strcspn.s
$(BUILD)/strtok.dobj: $(P10_COMMON_LIBC_DIR)/kcc-libc-strtok.s
$(BUILD)/printf.dobj: printf.c
$(BUILD)/stat_time.dobj: stat_time.c
$(BUILD)/volume_id.dobj: volume_id.c volume_id.h
$(BUILD)/volume_id_time.dobj: volume_id_time.c volume_id.h
$(BUILD)/volume_id_text.dobj: volume_id_text.c volume_id.h
$(BUILD)/process_ctype.dobj: process_ctype.c
$(BUILD)/u.dobj: u.c u.h Makefile
$(BUILD)/s6_getopt.dobj: s6_getopt.s s6_getopt.h

$(LIBSYS): $(SYS_OBJS) Makefile
	"$(DARC)" -o "$@" $(SYS_OBJS)

$(LIBC): $(OBJS) Makefile
	"$(DARC)" -o "$@" $(OBJS)

install: build
	$(MAKE) install-built

.PHONY: install-built
install-built:
	mkdir -p "$(PDP10_PREFIX)/lib"
	install -m 644 "$(LIBC)" "$(PDP10_PREFIX)/lib/libc.a"
	install -m 644 "$(LIBSYS)" "$(PDP10_PREFIX)/lib/libsys.a"

clean:
	rm -rf "$(BUILD)"
