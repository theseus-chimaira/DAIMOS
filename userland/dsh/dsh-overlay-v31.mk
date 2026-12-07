# Conditional pinned interactive window, independently verified bundle.
# Included only for the experimental GCC minimal overlay build.
ifeq ($(DSH_DYNAMIC_INTERACTIVE),2)
DSH_V31_OUTPUT = $(DSH_OVL_DIR)/DSHOVL02
DSH_V31_PUBLISH = cat "$$work/overlays/DOVL02" "$$work/interactive/DOVL02" > $(DSH_OVL_DIR)/DSHOVL02
else
DSH_V31_OUTPUT = $(DSH_OVL_DIR)/DSHOVL02 $(DSH_OVL_DIR)/DSHINT31
DSH_V31_PUBLISH = cp "$$work/overlays/DOVL02" $(DSH_OVL_DIR)/DSHOVL02; cp "$$work/interactive/DOVL02" $(DSH_OVL_DIR)/DSHINT31
dsh-overlay-v8: $(DSH_OVL_DIR)/DSHINT31
endif

$(DSH_OVL_DIR)/interactive.s: dsh/dsh_interactive_overlay_v31.c dsh/dsh_interactive.c $(DSH_OVL_HEADERS) $(KCC_TOOL_DEP)
	mkdir -p $(dir $@)
	$(PDP10_GCC) $(DSH_OVL_FLAGS) -S $< -o $@
	printf '\n\t.entry dsh_interactive_entry_v31\n' >> $@

$(DSH_OVL_DIR)/interactive-dispatch.s: dsh/dsh_interactive_dispatch_v31.c $(DSH_OVL_HEADERS) $(DAS_REPO)/das_overlay_v1.h $(KCC_TOOL_DEP)
	mkdir -p $(dir $@)
	$(PDP10_GCC) $(DSH_OVL_FLAGS) -S $< -o $@

$(DSH_OVL_DIR)/interactive-placeholder.s: $(DAS_REPO)/das_overlay_pack_v1.py
	mkdir -p $(dir $@)
	python3 $< --placeholder $@ --count 1 --manifest-symbol dsh_interactive_manifest_v31

DSH_V31_PACK = python3 $(DAS_REPO)/das_overlay_pack_v1.py
DSH_V31_LINK = $(DLINK) --daimos-uuo-relax -b 020 --fold-plan $(DSH_OVL_DIR)/resident.fold
DSH_V31_DYNAMIC = --dynamic-window --manifest-symbol dsh_interactive_manifest_v31 --stream-order 0
DSH_V31_STATIC = --stream-order 0,1
DSH_V31_PRE = --resident-map "$$work/pre.map" --resident-image "$$work/pre.dxr"
DSH_V31_MID = --resident-map "$$work/mid.map" --resident-image "$$work/mid.dxr"

$(DSH_OVL_DIR)/dsh.dxr $(DSH_V31_OUTPUT) &: $(DSH_OVL_LINK) $(DSH_OVL_DIR)/resident.fold $(DSH_OVL_DIR)/placeholder.dobj $(DSH_OVL_DIR)/interactive-placeholder.dobj $(DSH_OVL_DIR)/init.dobj $(DSH_OVL_DIR)/parse.dobj $(DSH_OVL_DIR)/interactive.dobj $(DAS_REPO)/das_overlay_pack_v1.py dsh/dsh-overlay-v31.mk Makefile
	@set -eu; work=$$(mktemp -d '$(DSH_OVL_DIR)/pair-v31.XXXXXX'); \
	$(DSH_V31_LINK) -o "$$work/pre.dxr" -M "$$work/pre.map" $(DSH_OVL_LINK) $(DSH_OVL_DIR)/placeholder.dobj $(DSH_OVL_DIR)/interactive-placeholder.dobj $(TARGET_LINK_LIBS); \
	$(DSH_V31_PACK) $(DSH_V31_STATIC) --capacity $(DSH_OVL_WINDOW) $(DSH_V31_PRE) --dlink "$(shell command -v $(DLINK))" --out "$$work/overlays" $(DSH_OVL_DIR)/init.dobj $(DSH_OVL_DIR)/parse.dobj; \
	$(DAS) $(DASFLAGS) -C -O "$$work/manifest.dobj" "$$work/overlays/manifest-v1.s"; \
	$(DSH_V31_LINK) -o "$$work/mid.dxr" -M "$$work/mid.map" $(DSH_OVL_LINK) "$$work/manifest.dobj" $(DSH_OVL_DIR)/interactive-placeholder.dobj $(TARGET_LINK_LIBS); \
	$(DSH_V31_PACK) $(DSH_V31_STATIC) --verify-bundle "$$work/overlays/DOVL02" $(DSH_V31_PRE) --final-map "$$work/mid.map" --final-image "$$work/mid.dxr"; \
	$(DSH_V31_PACK) $(DSH_V31_DYNAMIC) --capacity $(DSH_INT_CAPACITY) $(DSH_V31_MID) --dlink "$(shell command -v $(DLINK))" --out "$$work/interactive" $(DSH_OVL_DIR)/interactive.dobj; \
	$(DAS) $(DASFLAGS) -C -O "$$work/interactive-manifest.dobj" "$$work/interactive/manifest-v1.s"; \
	$(DSH_V31_LINK) -o "$$work/dsh.dxr" -M "$$work/dsh.map" $(DSH_OVL_LINK) "$$work/manifest.dobj" "$$work/interactive-manifest.dobj" $(TARGET_LINK_LIBS); \
	$(DSH_V31_PACK) $(DSH_V31_DYNAMIC) --verify-bundle "$$work/interactive/DOVL02" $(DSH_V31_MID) --final-map "$$work/dsh.map" --final-image "$$work/dsh.dxr"; \
	cp "$$work/dsh.map" $(DSH_OVL_DIR)/dsh.map; \
	$(DSH_V31_PUBLISH); \
	cp "$$work/dsh.dxr" $(DSH_OVL_DIR)/dsh.dxr; \
	printf 'DSH dynamic overlay evidence: %s\n' "$$work"
