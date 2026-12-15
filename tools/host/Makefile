PROJECT_ROOT := $(abspath ../..)
BUILD_ROOT ?= $(PROJECT_ROOT)/build
BUILD := $(BUILD_ROOT)/tools/host
PDP10_PREFIX ?= /usr/local
DESTDIR ?=
CC ?= cc
CFLAGS ?= -O2

# Common host tools and shared sources are installed by daimos-tools.
TOOLS = mkauxstore mkdtfs csix
PROGRAMS = $(addprefix $(BUILD)/,$(TOOLS))
INSTALL_ROOT = $(DESTDIR)$(PDP10_PREFIX)
COMMON_TOOLS = d6block mkdsk mkd6fs d6fsck mkdt dta2dtr mktsfs tsfscheck \
    mkstream mktap words2pt dlink darc p10run pdp10-objdump p10fold \
    p10objopt mkinitfs0 mkbootbanner sixmd-check img2dpic logstore
COMMON_FILES = include/pdp10-sixbit.h include/tsfs-format.h \
    share/daimos-tools/libhelp/sixmd-desc.c \
    share/daimos-tools/libhelp/sixmd-desc.h \
    share/daimos-tools/libhelp/sixmd-bundle.h

.DEFAULT_GOAL := build
.PHONY: all build check-tools install install-built uninstall clean

all: build
build: check-tools $(PROGRAMS)

check-tools:
	@set -e; for f in $(COMMON_TOOLS); do \
	    test -x "$(PDP10_PREFIX)/bin/$$f" || { echo "Install daimos-tools first: missing $(PDP10_PREFIX)/bin/$$f" >&2; exit 1; }; \
	done; for f in $(COMMON_FILES); do \
	    test -r "$(PDP10_PREFIX)/$$f" || { echo "Install daimos-tools first: missing $(PDP10_PREFIX)/$$f" >&2; exit 1; }; \
	done

$(BUILD):
	mkdir -p $@

$(BUILD)/mkauxstore: mkauxstore.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ mkauxstore.c

$(BUILD)/mkdtfs: mkdtfs.c $(PDP10_PREFIX)/include/tsfs-format.h \
	../../system/kernel/fs/dtfs_identity.h \
	../../system/kernel/fs/dtfs_intent.h ../../userland/libc/volume_id.h \
	../../userland/libc/volume_id.c ../../userland/libc/volume_id_time.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -I$(PDP10_PREFIX)/include -o $@ mkdtfs.c \
	    ../../userland/libc/volume_id.c ../../userland/libc/volume_id_time.c

$(BUILD)/csix: csix.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ csix.c

install: build
	$(MAKE) install-built

install-built: check-tools
	mkdir -p "$(INSTALL_ROOT)/bin"
	@for f in $(PROGRAMS); do install -m 755 "$$f" "$(INSTALL_ROOT)/bin/$${f##*/}" || exit 1; done

uninstall:
	@for f in $(TOOLS); do rm -f "$(INSTALL_ROOT)/bin/$$f"; done

clean:
	rm -rf $(BUILD)
