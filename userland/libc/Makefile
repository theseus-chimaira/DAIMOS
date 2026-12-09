# DAIMOS PDP-10 C runtime library. Compatible with GNU make and BSD make.
PDP10_PREFIX ?=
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

ASM_SRCS = memcpy.s memmove.s memset-v1.s memcmp-v2.s strlen-v1.s strcmp-v1.s strncmp-v1.s syscall.s sprintf-v33.s dformat-f0-v33.s s6_join-v1.s s6_slice-v1.s s6_find-v1.s s6_uint-v1.s uint-s6-v1.s \
	puts-v1.s put-s6-v1.s put-octal-v1.s put-uint-v1.s \
	strcpy-v2.s strncpy-v2.s strcat-v2.s strncat-v2.s strchr-v1.s strrchr-v1.s strcspn-v1.s strtok-v1.s
C_SRCS = stdlib.c printf.c stat_time.c process_ctype.c u.c s6_getopt-v1.c
ASM_OBJS = $(BUILD)/memcpy.dobj $(BUILD)/memmove.dobj \
	$(BUILD)/memset-v1.dobj $(BUILD)/memcmp-v2.dobj \
	$(BUILD)/strlen-v1.dobj $(BUILD)/strcmp-v1.dobj \
	$(BUILD)/strncmp-v1.dobj $(BUILD)/syscall.dobj \
	$(BUILD)/sprintf-v33.dobj $(BUILD)/dformat-f0-v33.dobj \
	$(BUILD)/s6_join-v1.dobj $(BUILD)/s6_slice-v1.dobj $(BUILD)/s6_find-v1.dobj $(BUILD)/s6_uint-v1.dobj $(BUILD)/uint-s6-v1.dobj \
	$(BUILD)/puts-v1.dobj $(BUILD)/put-s6-v1.dobj $(BUILD)/put-octal-v1.dobj $(BUILD)/put-uint-v1.dobj \
	$(BUILD)/strcpy-v2.dobj $(BUILD)/strncpy-v2.dobj $(BUILD)/strcat-v2.dobj $(BUILD)/strncat-v2.dobj \
	$(BUILD)/strchr-v1.dobj $(BUILD)/strrchr-v1.dobj $(BUILD)/strcspn-v1.dobj $(BUILD)/strtok-v1.dobj
C_OBJS = $(BUILD)/stdlib.dobj \
	$(BUILD)/printf.dobj \
	$(BUILD)/stat_time.dobj $(BUILD)/process_ctype.dobj $(BUILD)/u.dobj $(BUILD)/s6_getopt-v1.dobj
OBJS = $(ASM_OBJS) $(C_OBJS)
LIBC = $(BUILD)/libc.a

.PHONY: build install clean check-prefix
build: check-prefix $(LIBC)

check-prefix:
	@test -n "$(PDP10_PREFIX)" || { echo "PDP10_PREFIX must be set" >&2; exit 1; }
	@command -v "$(CC)" >/dev/null 2>&1 || { echo "missing compiler: $(CC)" >&2; exit 1; }
	@command -v "$(DAS)" >/dev/null 2>&1 || { echo "missing assembler: $(DAS)" >&2; exit 1; }
	@command -v "$(DARC)" >/dev/null 2>&1 || { echo "missing archiver: $(DARC)" >&2; exit 1; }

# Explicit dependencies avoid dialect-specific pattern rules. Shell filename
# expansion lets the shared recipes select their individual source files.
$(ASM_OBJS):
	@mkdir -p "$(BUILD)"
	@src="$@"; src=$${src##*/}; src=$${src%.dobj}.s; \
		"$(DAS)" $(DASFLAGS) -C -O "$@" "$$src"

$(C_OBJS):
	@mkdir -p "$(BUILD)"
	@src="$@"; src=$${src##*/}; src=$${src%.dobj}; \
		case "$$src" in u) extra=-DU_LIBC_NATIVE_OUTPUT;; *) extra=;; esac; \
		"$(CC)" $(CFLAGS) $(CPPFLAGS) $$extra -S "$$src.c" -o "$(BUILD)/$$src.s"
	@src="$@"; src=$${src%.dobj}.s; \
		"$(DAS)" $(DASFLAGS) -C -O "$@" "$$src"

$(BUILD)/memcpy.dobj: memcpy.s
$(BUILD)/memmove.dobj: memmove.s
$(BUILD)/memset-v1.dobj: memset-v1.s
$(BUILD)/memcmp-v2.dobj: memcmp-v2.s
$(BUILD)/strlen-v1.dobj: strlen-v1.s
$(BUILD)/strcmp-v1.dobj: strcmp-v1.s
$(BUILD)/strncmp-v1.dobj: strncmp-v1.s
$(BUILD)/syscall.dobj: syscall.s
$(BUILD)/sprintf-v33.dobj: sprintf-v33.s
$(BUILD)/dformat-f0-v33.dobj: dformat-f0-v33.s
$(BUILD)/s6_join-v1.dobj: s6_join-v1.s
$(BUILD)/s6_slice-v1.dobj: s6_slice-v1.s
$(BUILD)/s6_find-v1.dobj: s6_find-v1.s
$(BUILD)/s6_uint-v1.dobj: s6_uint-v1.s
$(BUILD)/uint-s6-v1.dobj: uint-s6-v1.s
$(BUILD)/puts-v1.dobj: puts-v1.s
$(BUILD)/put-s6-v1.dobj: put-s6-v1.s
$(BUILD)/put-octal-v1.dobj: put-octal-v1.s
$(BUILD)/put-uint-v1.dobj: put-uint-v1.s
$(BUILD)/stdlib.dobj: stdlib.c
$(BUILD)/strcpy-v2.dobj: strcpy-v2.s
$(BUILD)/strncpy-v2.dobj: strncpy-v2.s
$(BUILD)/strcat-v2.dobj: strcat-v2.s
$(BUILD)/strncat-v2.dobj: strncat-v2.s
$(BUILD)/strchr-v1.dobj: strchr-v1.s
$(BUILD)/strrchr-v1.dobj: strrchr-v1.s
$(BUILD)/strcspn-v1.dobj: strcspn-v1.s
$(BUILD)/strtok-v1.dobj: strtok-v1.s
$(BUILD)/printf.dobj: printf.c
$(BUILD)/stat_time.dobj: stat_time.c
$(BUILD)/process_ctype.dobj: process_ctype.c
$(BUILD)/u.dobj: u.c u.h Makefile
$(BUILD)/s6_getopt-v1.dobj: s6_getopt-v1.c s6_getopt-v1.h

$(LIBC): $(OBJS)
	"$(DARC)" -o "$@" $(OBJS)

install: build
	$(MAKE) install-built-v1

.PHONY: install-built-v1
install-built-v1:
	mkdir -p "$(PDP10_PREFIX)/lib"
	install -m 644 "$(LIBC)" "$(PDP10_PREFIX)/lib/libc.a"

clean:
	rm -rf "$(BUILD)"
