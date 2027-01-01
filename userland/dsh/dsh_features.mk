# Profile policy shared by userspace and boot packaging.
DSH_PROFILE ?= standard
# Minimal release initial VM budget, in octal words.
override DSH_INITIAL_LIMIT := 030000
ifeq ($(DSH_PROFILE),minimal)
# Size-critical shell builds require GCC; never silently fall back to KCC.
ifneq ($(COMPILER),gcc)
$(error DSH_PROFILE=minimal requires COMPILER=gcc)
endif
DSH_ENABLE_EDITOR ?= 0
DSH_ENABLE_HISTORY ?= 0
DSH_ENABLE_COMPLETION ?= 0
ifneq ($(DSH_ENABLE_EDITOR)$(DSH_ENABLE_HISTORY)$(DSH_ENABLE_COMPLETION),000)
$(error DSH_PROFILE=minimal requires all interactive features off)
endif
else ifeq ($(DSH_PROFILE),standard)
DSH_ENABLE_EDITOR ?= $(if $(filter -DDSH_ENABLE_EDITOR=0,$(GCCFLAGS) $(KCCFLAGS)),0,1)
DSH_ENABLE_HISTORY ?= $(if $(filter -DDSH_ENABLE_HISTORY=0,$(GCCFLAGS) $(KCCFLAGS)),0,1)
DSH_ENABLE_COMPLETION ?= $(if $(filter -DDSH_ENABLE_COMPLETION=0,$(GCCFLAGS) $(KCCFLAGS)),0,1)
else
$(error DSH_PROFILE must be standard or minimal)
endif
ifneq ($(words $(filter 0 1,$(DSH_ENABLE_EDITOR) $(DSH_ENABLE_HISTORY) $(DSH_ENABLE_COMPLETION))),3)
$(error DSH feature switches must be 0 or 1)
endif
DSH_FEATURE_FLAGS = -DDSH_FLAT_LEX_ONLY -DDSH_MINIMAL_PROFILE=$(if $(filter minimal,$(DSH_PROFILE)),1,0) -DDSH_ENABLE_EDITOR=$(DSH_ENABLE_EDITOR) -DDSH_ENABLE_HISTORY=$(DSH_ENABLE_HISTORY) -DDSH_ENABLE_COMPLETION=$(DSH_ENABLE_COMPLETION)
DSH_FEATURE_KEY = $(DSH_PROFILE)-$(DSH_ENABLE_EDITOR)$(DSH_ENABLE_HISTORY)$(DSH_ENABLE_COMPLETION)
