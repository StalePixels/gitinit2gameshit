# What make writes from art/ for the isometric view. banks.mk includes this file.
# The commands are in the framework's docs/gfx.md.

ISO_SP := python3 $(SP_LIB)/tools/sp.py

# The code includes glen.h, the numbers of the map.
WITH_MAP := $(TMP_DIR)/main.o $(TMP_DIR)/bank_iso.o $(TMP_DIR)/bank_game.o
$(WITH_MAP): build/map/glen.h
$(WITH_MAP): CFLAGS += -Ibuild/map

TILESETS := $(wildcard art/map/*.tsx)

build/map/%.blk build/map/%.h: art/map/%.tmx $(TILESETS) art/map/haggis.tiled-project
	$(Q)mkdir -p build/map
	$(SAY) "  MAP   $<"
	$(Q)$(ISO_SP) gfx iso3d $< --project art/map/haggis.tiled-project --depth 1,1,0 --out build/map/$* >/dev/null

# The size of one picture in each image.
CELL_ground := 32x24
CELL_things := 32x48
CELL_buildings := 32x48
CELL_hills := 128x64
CELL_piper := 32x32
CELL_haggis := 24x16
CELL_nessie := 32x40
CELL_notes := 16x16
CELL_midges := 16x16

build/art/%.spr: art/map/%.png
	$(Q)mkdir -p build/art
	$(SAY) "  ART   $<"
	$(Q)$(ISO_SP) gfx sprites $< --cell $(CELL_$*) --palette none --out $@ >/dev/null

build/art/%.spr: art/%.png
	$(Q)mkdir -p build/art
	$(SAY) "  ART   $<"
	$(Q)$(ISO_SP) gfx sprites $< --cell $(CELL_$*) --palette none --out $@ >/dev/null

# The hills are four pictures of 8K, each in a page of its own.
build/art/%_aa build/art/%_ab build/art/%_ac build/art/%_ad: build/art/%.spr
	$(Q)split -b 8192 $< build/art/$*_

# The colours of all the movers: each image of them has the same palette.
build/art/movers.nxp: art/piper.png
	$(Q)mkdir -p build/art
	$(Q)$(ISO_SP) gfx palette $< --out $@ >/dev/null

# The tiles of the panel, and their colours.
build/art/%.nxt build/art/%.nxp: art/%.png
	$(Q)mkdir -p build/art
	$(SAY) "  ART   $<"
	$(Q)$(ISO_SP) gfx tiles $< --pal-from-index --dedupe none --out build/art/$* >/dev/null

build/music/%.bin: music/%.spm
	$(Q)mkdir -p build/music
	$(SAY) "  SONG  $<"
	$(Q)$(ISO_SP) trk compile $< --out $@ >/dev/null
