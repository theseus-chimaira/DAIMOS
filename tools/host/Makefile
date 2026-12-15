PROJECT_ROOT := $(abspath ../..)
BUILD_ROOT ?= $(PROJECT_ROOT)/build
BUILD := $(BUILD_ROOT)/tools/host
PDP10_PREFIX ?= /usr/local
DESTDIR ?=
CC ?= cc
CFLAGS ?= -O2
PKG_CONFIG ?= pkg-config
MAGICKWAND_CFLAGS ?= $(shell $(PKG_CONFIG) --cflags MagickWand)
MAGICKWAND_LIBS ?= $(shell $(PKG_CONFIG) --libs MagickWand)

TOOLS = d6block mkdsk mkd6fs mkauxstore d6fsck packfs d6bad logstore d6swap \
	mkdt mkdtfs dta2dtr mktsfs tsfscheck mkstream mktap words2pt dlink darc \
	p10run p10job pdp10-objdump p10fold p10objopt mkinitfs0 mkbootbanner \
	sixmd-check csix img2dpic
PROGRAMS = $(addprefix $(BUILD)/,$(TOOLS))
ALIASES = pdp10-dec-none-darc pdp10-dec-none-objdump mkinitfs
STALE_TOOLS = d6block-v1452 p10super pdp10-dec-none-ar pdp10-dec-none-ranlib dxr2rim mkrim mkrim.py \
	p10bare p10bare.py
INSTALL_ROOT = $(DESTDIR)$(PDP10_PREFIX)
# p10run and d6lz are owned by daimos-tools. A fresh DAIMOS-only
# prefix receives the identical canonical runner as a bootstrap.
INSTALL_PROGRAMS = $(filter-out $(BUILD)/p10run,$(PROGRAMS))

.DEFAULT_GOAL := build
.PHONY: all build install uninstall clean

all: build
build: $(PROGRAMS)

$(BUILD):
	mkdir -p $@

$(BUILD)/d6block: d6block.c d6block-codec.c d6block-codec.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ d6block.c d6block-codec.c

$(BUILD)/mkdsk: mkdsk.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ mkdsk.c

$(BUILD)/mkd6fs: mkd6fs.c d6maint.c d6maint.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ mkd6fs.c d6maint.c

$(BUILD)/mkauxstore: mkauxstore.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ mkauxstore.c

$(BUILD)/d6fsck: d6fsck.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ d6fsck.c

$(BUILD)/packfs: packfs.c d6maint.c d6maint.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ packfs.c d6maint.c

$(BUILD)/d6bad: d6bad.c d6maint.c d6maint.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ d6bad.c d6maint.c

$(BUILD)/logstore: logstore.c d6maint.c d6maint.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ logstore.c d6maint.c

$(BUILD)/d6swap: d6swap.c d6maint.c d6maint.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ d6swap.c d6maint.c

$(BUILD)/mkdt: mkdt.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ mkdt.c

$(BUILD)/dta2dtr: dta2dtr.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ dta2dtr.c

$(BUILD)/mktsfs: mktsfs.c tsfs-format.c tsfs-format.h d6block-codec.c d6block-codec.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ mktsfs.c tsfs-format.c d6block-codec.c

$(BUILD)/mkdtfs: mkdtfs.c tsfs-format.h \
	../../system/kernel/fs/dtfs_identity.h \
	../../system/kernel/fs/dtfs_intent.h ../../userland/libc/volume_id.h \
	../../userland/libc/volume_id.c ../../userland/libc/volume_id_time.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ mkdtfs.c \
	    ../../userland/libc/volume_id.c ../../userland/libc/volume_id_time.c

$(BUILD)/tsfscheck: tsfscheck.c tsfs-format.c tsfs-format.h d6block-codec.c d6block-codec.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ tsfscheck.c tsfs-format.c d6block-codec.c

$(BUILD)/mkstream: mkstream.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ mkstream.c

$(BUILD)/mktap: mktap.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ mktap.c

$(BUILD)/words2pt: words2pt.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ words2pt.c

$(BUILD)/dlink: dlink.c dlink-strip.inc dobj.c dobj.h p10stack-policy.inc | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ dlink.c dobj.c

$(BUILD)/darc: darc.c dobj.c dobj.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ darc.c dobj.c

$(BUILD)/p10run: p10run.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ p10run.c

$(BUILD)/p10job: p10job.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ p10job.c

$(BUILD)/pdp10-objdump: pdp10-objdump.c dobj.c dobj.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ pdp10-objdump.c dobj.c

$(BUILD)/p10fold: p10fold.c dobj.c dobj.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ p10fold.c dobj.c

$(BUILD)/p10objopt: p10objopt.c dobj.c dobj.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ p10objopt.c dobj.c

$(BUILD)/mkinitfs0: mkinitfs0.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ mkinitfs0.c

$(BUILD)/mkbootbanner: mkbootbanner.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ mkbootbanner.c

SIXMD_DESC = ../../userland/libhelp/sixmd-desc.c
$(BUILD)/sixmd-check: sixmd-check.c $(SIXMD_DESC) ../../userland/libhelp/sixmd-desc.h ../../userland/libhelp/sixmd-bundle.h | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -I../../userland/libhelp -o $@ sixmd-check.c $(SIXMD_DESC)

$(BUILD)/csix: csix.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -o $@ csix.c

$(BUILD)/img2dpic: img2dpic.c | $(BUILD)
	$(CC) $(CFLAGS) -std=c99 -Wall -Wextra -Werror $(MAGICKWAND_CFLAGS) \
		-o $@ img2dpic.c $(MAGICKWAND_LIBS)

install: build
	$(MAKE) install-built

.PHONY: install-built
install-built:
	mkdir -p $(INSTALL_ROOT)/bin $(INSTALL_ROOT)/include \
		$(INSTALL_ROOT)/share/daimos/simh
	@for f in $(STALE_TOOLS); do rm -f $(INSTALL_ROOT)/bin/$$f; done
	@for f in $(INSTALL_PROGRAMS); do install -m 755 "$$f" "$(INSTALL_ROOT)/bin/$${f##*/}" || exit 1; done
	@if [ ! -x "$(INSTALL_ROOT)/bin/p10run" ]; then \
	    install -m 755 "$(BUILD)/p10run" "$(INSTALL_ROOT)/bin/p10run" && \
	    printf '%s\n' daimos-p10run-bootstrap > "$(INSTALL_ROOT)/share/daimos/p10run-bootstrap-owner.txt"; \
	fi
	ln -sf darc $(INSTALL_ROOT)/bin/pdp10-dec-none-darc
	ln -sf pdp10-objdump $(INSTALL_ROOT)/bin/pdp10-dec-none-objdump
	ln -sf mkinitfs0 $(INSTALL_ROOT)/bin/mkinitfs
	cp pdp10-sixbit.h tsfs-format.h $(INSTALL_ROOT)/include/
	cp simh/*.ini $(INSTALL_ROOT)/share/daimos/simh/
	@printf '%s\n' daimos-host-tools > "$(INSTALL_ROOT)/share/daimos/host-tools-owner.txt"

uninstall:
	@for f in $(filter-out p10run,$(TOOLS)) $(ALIASES) $(STALE_TOOLS); do rm -f $(INSTALL_ROOT)/bin/$$f; done
	@if [ -f "$(INSTALL_ROOT)/share/daimos/p10run-bootstrap-owner.txt" ]; then \
	    rm -f "$(INSTALL_ROOT)/bin/p10run" "$(INSTALL_ROOT)/share/daimos/p10run-bootstrap-owner.txt"; \
	fi
	rm -f "$(INSTALL_ROOT)/share/daimos/host-tools-owner.txt"
	rm -f $(INSTALL_ROOT)/include/pdp10-sixbit.h $(INSTALL_ROOT)/include/tsfs-format.h
	@for f in simh/*.ini; do rm -f $(INSTALL_ROOT)/share/daimos/simh/$${f##*/}; done

clean:
	rm -rf $(BUILD)
