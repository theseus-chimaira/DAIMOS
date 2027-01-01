# Independent native REGSiX archive, no LIBC or consumer build dependency.
PDP10_PREFIX ?= $(HOME)/cross
CPU ?= pdp6
COMPILER ?= gcc
BUILD ?= ../../build/regsix/$(CPU)/$(COMPILER)
DAS ?= $(PDP10_PREFIX)/bin/das
DARC ?= $(PDP10_PREFIX)/bin/darc
ifeq ($(COMPILER),gcc)
REGCC = $(PDP10_PREFIX)/bin/pdp10-dec-none-gcc
REGFLAGS = -std=c89 -Os -march=$(CPU) -mcpu=$(CPU)
else ifeq ($(COMPILER),kcc)
REGCC = $(PDP10_PREFIX)/bin/kcc
REGFLAGS = -Pgnu99 -O -x=$(CPU) -m=gas
else
$(error COMPILER must be gcc or kcc)
endif
OBJS = $(BUILD)/regsix-comp.dobj $(BUILD)/regsix-exec.dobj $(BUILD)/regsix-capture.dobj $(BUILD)/regsix-expand.dobj $(BUILD)/regsix-glob.dobj $(BUILD)/regsix-boundary.dobj

.PHONY: all
all: $(BUILD)/libregsix.a

$(filter-out %/regsix-boundary.dobj %/regsix-expand.dobj,$(OBJS)): $(BUILD)/%.dobj: %.c regsix.h regsix-internal.h Makefile
	@mkdir -p "$(BUILD)"
	$(REGCC) $(REGFLAGS) -I. -I../../system/kernel/core -S "$<" -o "$(@:.dobj=.s)"
	$(DAS) -F -C -O "$@" "$(@:.dobj=.s)"

$(BUILD)/regsix-boundary.dobj $(BUILD)/regsix-expand.dobj: $(BUILD)/%.dobj: %.s Makefile
	@mkdir -p "$(BUILD)"
	$(DAS) -F -C -O "$@" "$<"

$(BUILD)/libregsix.a: $(OBJS) Makefile
	$(DARC) -o "$@" $(OBJS)
