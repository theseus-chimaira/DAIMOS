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

ASM_SRCS = s6_getopt.s memcpy.s memmove.s memset.s memcmp.s strlen.s strcmp.s strncmp.s syscall.s sprintf.s dformat-f0.s s6_join.s s6_slice.s s6_find.s s6_uint.s uint-s6.s \
	puts.s put-s6.s put-octal.s put-uint.s \
	strcpy.s strncpy.s strcat.s strncat.s strchr.s strrchr.s strcspn.s strtok.s
C_SRCS = stdlib.c printf.c stat_time.c process_ctype.c u.c volume_id.c volume_id_time.c volume_id_text.c
ASM_OBJS = $(BUILD)/s6_getopt.dobj $(BUILD)/memcpy.dobj $(BUILD)/memmove.dobj \
	$(BUILD)/memset.dobj $(BUILD)/memcmp.dobj \
	$(BUILD)/strlen.dobj $(BUILD)/strcmp.dobj \
	$(BUILD)/strncmp.dobj $(BUILD)/syscall.dobj \
	$(BUILD)/sprintf.dobj $(BUILD)/dformat-f0.dobj \
	$(BUILD)/s6_join.dobj $(BUILD)/s6_slice.dobj $(BUILD)/s6_find.dobj $(BUILD)/s6_uint.dobj $(BUILD)/uint-s6.dobj \
	$(BUILD)/puts.dobj $(BUILD)/put-s6.dobj $(BUILD)/put-octal.dobj $(BUILD)/put-uint.dobj \
	$(BUILD)/strcpy.dobj $(BUILD)/strncpy.dobj $(BUILD)/strcat.dobj $(BUILD)/strncat.dobj \
	$(BUILD)/strchr.dobj $(BUILD)/strrchr.dobj $(BUILD)/strcspn.dobj $(BUILD)/strtok.dobj
C_OBJS = $(BUILD)/stdlib.dobj \
	$(BUILD)/printf.dobj \
	$(BUILD)/stat_time.dobj $(BUILD)/process_ctype.dobj $(BUILD)/u.dobj $(BUILD)/volume_id.dobj \
	$(BUILD)/volume_id_time.dobj $(BUILD)/volume_id_text.dobj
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
$(BUILD)/memset.dobj: memset.s
$(BUILD)/memcmp.dobj: memcmp.s
$(BUILD)/strlen.dobj: strlen.s
$(BUILD)/strcmp.dobj: strcmp.s
$(BUILD)/strncmp.dobj: strncmp.s
$(BUILD)/syscall.dobj: syscall.s
$(BUILD)/sprintf.dobj: sprintf.s
$(BUILD)/dformat-f0.dobj: dformat-f0.s
$(BUILD)/s6_join.dobj: s6_join.s
$(BUILD)/s6_slice.dobj: s6_slice.s
$(BUILD)/s6_find.dobj: s6_find.s
$(BUILD)/s6_uint.dobj: s6_uint.s
$(BUILD)/uint-s6.dobj: uint-s6.s
$(BUILD)/puts.dobj: puts.s
$(BUILD)/put-s6.dobj: put-s6.s
$(BUILD)/put-octal.dobj: put-octal.s
$(BUILD)/put-uint.dobj: put-uint.s
$(BUILD)/stdlib.dobj: stdlib.c
$(BUILD)/strcpy.dobj: strcpy.s
$(BUILD)/strncpy.dobj: strncpy.s
$(BUILD)/strcat.dobj: strcat.s
$(BUILD)/strncat.dobj: strncat.s
$(BUILD)/strchr.dobj: strchr.s
$(BUILD)/strrchr.dobj: strrchr.s
$(BUILD)/strcspn.dobj: strcspn.s
$(BUILD)/strtok.dobj: strtok.s
$(BUILD)/printf.dobj: printf.c
$(BUILD)/stat_time.dobj: stat_time.c
$(BUILD)/volume_id.dobj: volume_id.c volume_id.h
$(BUILD)/volume_id_time.dobj: volume_id_time.c volume_id.h
$(BUILD)/volume_id_text.dobj: volume_id_text.c volume_id.h
$(BUILD)/process_ctype.dobj: process_ctype.c
$(BUILD)/u.dobj: u.c u.h Makefile
$(BUILD)/s6_getopt.dobj: s6_getopt.s s6_getopt.h

$(LIBC): $(OBJS)
	"$(DARC)" -o "$@" $(OBJS)

install: build
	$(MAKE) install-built

.PHONY: install-built
install-built:
	mkdir -p "$(PDP10_PREFIX)/lib"
	install -m 644 "$(LIBC)" "$(PDP10_PREFIX)/lib/libc.a"

clean:
	rm -rf "$(BUILD)"
