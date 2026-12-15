# Conditional pinned interactive window, independently verified bundle.
# Included only for the experimental GCC minimal overlay build.
ifeq ($(DSH_DYNAMIC_INTERACTIVE),2)
DSH_INTERACTIVE_OVL_OUTPUT = $(DSH_OVL_DIR)/DSHOVL
DSH_INTERACTIVE_OVL_PUBLISH = cat "$$work/overlays/DOVL" "$$work/interactive/DOVL" > $(DSH_OVL_DIR)/DSHOVL
else
DSH_INTERACTIVE_OVL_OUTPUT = $(DSH_OVL_DIR)/DSHOVL $(DSH_OVL_DIR)/DSHINT
DSH_INTERACTIVE_OVL_PUBLISH = cp "$$work/overlays/DOVL" $(DSH_OVL_DIR)/DSHOVL; cp "$$work/interactive/DOVL" $(DSH_OVL_DIR)/DSHINT
dsh-overlay: $(DSH_OVL_DIR)/DSHINT
endif

$(DSH_OVL_DIR)/interactive.s: dsh/dsh_interactive_overlay.c dsh/dsh_interactive.c $(DSH_OVL_HEADERS) $(KCC_TOOL_DEP)
	mkdir -p $(dir $@)
	$(PDP10_GCC) $(DSH_OVL_FLAGS) -S $< -o $@
	printf '\n\t.entry dsh_interactive_entry\n' >> $@

$(DSH_OVL_DIR)/interactive-dispatch.s: dsh/dsh_interactive_dispatch.c $(DSH_OVL_HEADERS) $(DAS_REPO)/das_overlay.h $(KCC_TOOL_DEP)
	mkdir -p $(dir $@)
	$(PDP10_GCC) $(DSH_OVL_FLAGS) -S $< -o $@

$(DSH_OVL_DIR)/interactive-placeholder.s: $(PDP10_OVLPACK)
	mkdir -p $(dir $@)
	$< --placeholder $@ --count 1 --manifest-symbol dsh_interactive_manifest

DSH_INTERACTIVE_OVL_PACK = $(PDP10_OVLPACK) $(DSH_OVLPACK_FLAGS)
DSH_INTERACTIVE_OVL_LINK = $(DLINK) --daimos-uuo-relax -b 020 --fold-plan $(DSH_OVL_DIR)/resident.fold
DSH_INTERACTIVE_OVL_DYNAMIC = --dynamic-window --manifest-symbol dsh_interactive_manifest --stream-order 0
DSH_INTERACTIVE_OVL_STATIC = --stream-order 0,1
DSH_INTERACTIVE_OVL_PRE = --resident-map "$$work/pre.map" --resident-image "$$work/pre.dxr"
DSH_INTERACTIVE_OVL_MID = --resident-map "$$work/mid.map" --resident-image "$$work/mid.dxr"

$(DSH_OVL_DIR)/dsh.dxr $(DSH_INTERACTIVE_OVL_OUTPUT) &: $(DSH_OVL_LINK) $(DSH_OVL_DIR)/resident.fold $(DSH_OVL_DIR)/placeholder.dobj $(DSH_OVL_DIR)/interactive-placeholder.dobj $(DSH_OVL_DIR)/init.dobj $(DSH_OVL_DIR)/parse.dobj $(DSH_OVL_DIR)/interactive.dobj $(PDP10_OVLPACK) dsh/dsh-overlay.mk Makefile
	@set -eu; work=$$(mktemp -d '$(DSH_OVL_DIR)/pair.XXXXXX'); \
	$(DSH_INTERACTIVE_OVL_LINK) -o "$$work/pre.dxr" -M "$$work/pre.map" $(DSH_OVL_LINK) $(DSH_OVL_DIR)/placeholder.dobj $(DSH_OVL_DIR)/interactive-placeholder.dobj $(TARGET_LINK_LIBS); \
	$(DSH_INTERACTIVE_OVL_PACK) $(DSH_INTERACTIVE_OVL_STATIC) --capacity $(DSH_OVL_WINDOW) $(DSH_INTERACTIVE_OVL_PRE) --dlink "$(shell command -v $(DLINK))" --out "$$work/overlays" $(DSH_OVL_DIR)/init.dobj $(DSH_OVL_DIR)/parse.dobj; \
	$(DAS) $(DASFLAGS) -C -O "$$work/manifest.dobj" "$$work/overlays/manifest.s"; \
	$(DSH_INTERACTIVE_OVL_LINK) -o "$$work/mid.dxr" -M "$$work/mid.map" $(DSH_OVL_LINK) "$$work/manifest.dobj" $(DSH_OVL_DIR)/interactive-placeholder.dobj $(TARGET_LINK_LIBS); \
	$(DSH_INTERACTIVE_OVL_PACK) $(DSH_INTERACTIVE_OVL_STATIC) --verify-bundle "$$work/overlays/DOVL" $(DSH_INTERACTIVE_OVL_PRE) --final-map "$$work/mid.map" --final-image "$$work/mid.dxr"; \
	$(DSH_INTERACTIVE_OVL_PACK) $(DSH_INTERACTIVE_OVL_DYNAMIC) --capacity $(DSH_INT_CAPACITY) $(DSH_INTERACTIVE_OVL_MID) --dlink "$(shell command -v $(DLINK))" --out "$$work/interactive" $(DSH_OVL_DIR)/interactive.dobj; \
	$(DAS) $(DASFLAGS) -C -O "$$work/interactive-manifest.dobj" "$$work/interactive/manifest.s"; \
	$(DSH_INTERACTIVE_OVL_LINK) -o "$$work/dsh.dxr" -M "$$work/dsh.map" $(DSH_OVL_LINK) "$$work/manifest.dobj" "$$work/interactive-manifest.dobj" $(TARGET_LINK_LIBS); \
	$(DSH_INTERACTIVE_OVL_PACK) $(DSH_INTERACTIVE_OVL_DYNAMIC) --verify-bundle "$$work/interactive/DOVL" $(DSH_INTERACTIVE_OVL_MID) --final-map "$$work/dsh.map" --final-image "$$work/dsh.dxr"; \
	cp "$$work/dsh.map" $(DSH_OVL_DIR)/dsh.map; \
	$(DSH_INTERACTIVE_OVL_PUBLISH); \
	cp "$$work/dsh.dxr" $(DSH_OVL_DIR)/dsh.dxr; \
	printf 'DSH dynamic overlay evidence: %s\n' "$$work"
