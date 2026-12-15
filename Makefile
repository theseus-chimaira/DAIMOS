.DEFAULT_GOAL := build

BUILD_ROOT ?= $(CURDIR)/build
PDP10_PREFIX ?= $(HOME)/cross
TMPDIR ?= $(HOME)/tmp
AAP_EMULATOR ?= $(PDP10_PREFIX)/bin/pdp6-aap-panel
AAP_CONFIG ?= $(PDP10_PREFIX)/share/pdp6-aap/init-full-8dt.ini
AAP_ROOTSET ?= $(ROOTSET)
SIMH_DCS0_PORT ?= 1101
SIMH_GE0_PORT ?= 1201
SIMH_PCLK_MODE ?= REALTIME
ROOT ?= auto
ROOTSET ?= 1

.PHONY: build tools install kinit boot aapboot disk-boot permanent-size clean

tools:
	$(MAKE) -C tools/host build BUILD_ROOT='$(BUILD_ROOT)' PDP10_PREFIX='$(PDP10_PREFIX)'

build: tools
	$(MAKE) -C system build BUILD_ROOT='$(BUILD_ROOT)'

install: tools
	$(MAKE) -C tools/host install BUILD_ROOT='$(BUILD_ROOT)' PDP10_PREFIX='$(PDP10_PREFIX)'
	$(MAKE) -C userland/libc install BUILD_ROOT='$(BUILD_ROOT)' PDP10_PREFIX='$(PDP10_PREFIX)'

kinit: tools
	$(MAKE) -C system kinit BUILD_ROOT='$(BUILD_ROOT)'

boot: tools
	@printf '%s\n' 'DAIMOS PDP-6 login terminals:' \
	    '  CTY   current terminal' \
	    '  DCS0  127.0.0.1:$(SIMH_DCS0_PORT)' \
	    '  GE0   127.0.0.1:$(SIMH_GE0_PORT)' \
	    '  PCLK  $(SIMH_PCLK_MODE)'
	$(MAKE) -C system/boot/pdp6 boot BUILD_ROOT='$(BUILD_ROOT)' \
	    PDP10_PREFIX='$(PDP10_PREFIX)' SIMH_DCS0_PORT='$(SIMH_DCS0_PORT)' \
	    SIMH_GE0_PORT='$(SIMH_GE0_PORT)' SIMH_PCLK_MODE='$(SIMH_PCLK_MODE)' \
	    HOST_TOOLS='$(PDP10_PREFIX)/bin' MKAUXSTORE='$(BUILD_ROOT)/tools/host/mkauxstore' \
	    MKDTFS='$(BUILD_ROOT)/tools/host/mkdtfs' CSIX='$(BUILD_ROOT)/tools/host/csix' \
	    BOOT=dsk ROOT=disk ROOTSET='$(ROOTSET)'

aapboot: tools
	$(MAKE) -C system/boot/pdp6 image BOOT=dtc ROOT=tape ROOTSET='$(AAP_ROOTSET)' \
	    BUILD_ROOT='$(BUILD_ROOT)' PDP10_PREFIX='$(PDP10_PREFIX)' \
	    HOST_TOOLS='$(PDP10_PREFIX)/bin' MKAUXSTORE='$(BUILD_ROOT)/tools/host/mkauxstore' \
	    MKDTFS='$(BUILD_ROOT)/tools/host/mkdtfs' CSIX='$(BUILD_ROOT)/tools/host/csix'
	TMPDIR='$(TMPDIR)' scripts/aapboot.sh \
	    '$(BUILD_ROOT)/system/boot/pdp6' \
	    '$(AAP_EMULATOR)' '$(AAP_CONFIG)' \
	    '$(PDP10_PREFIX)/bin/dta2dtr' '$(AAP_ROOTSET)'

disk-boot:
	$(MAKE) boot ROOTSET='$(ROOTSET)'

permanent-size: tools
	$(MAKE) -C system/boot/pdp6 permanent-size BUILD_ROOT='$(BUILD_ROOT)' PDP10_PREFIX='$(PDP10_PREFIX)'

clean:
	$(MAKE) -C tools/host clean BUILD_ROOT='$(BUILD_ROOT)'
	$(MAKE) -C userland/libc clean BUILD_ROOT='$(BUILD_ROOT)' PDP10_PREFIX='$(PDP10_PREFIX)'
	$(MAKE) -C system clean BUILD_ROOT='$(BUILD_ROOT)'
	rm -rf $(BUILD_ROOT)
