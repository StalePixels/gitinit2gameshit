# What make writes from art/ for the isometric view. banks.mk includes this file.
# The commands are in the framework's docs/gfx.md.

ISO_SP := python3 $(SP_LIB)/tools/sp.py

# The code in the bank includes world.h, the numbers of the map.
$(TMP_DIR)/bank_iso.o: build/map/world.h
$(TMP_DIR)/bank_iso.o: CFLAGS += -Ibuild/map

build/map/%.blk build/map/%.h{idx_target}: art/map/%.tmx art/map/blocks.tsx art/map/{name}.tiled-project
	$(Q)mkdir -p build/map
	$(SAY) "  MAP   $<"
	$(Q)$(ISO_SP) gfx iso3d $< --project art/map/{name}.tiled-project --depth 1,1,1{index} --out build/map/$* >/dev/null

build/art/blocks.spr: art/map/blocks.png
	$(Q)mkdir -p build/art
	$(SAY) "  ART   $<"
	$(Q)$(ISO_SP) gfx sprites $< --cell 32x32 --palette none --out $@ >/dev/null

build/art/%.spr build/art/%.nxp: art/%.png
	$(Q)mkdir -p build/art
	$(SAY) "  ART   $<"
	$(Q)$(ISO_SP) gfx sprites $< --cell 24x32 --out build/art/$*.spr >/dev/null
