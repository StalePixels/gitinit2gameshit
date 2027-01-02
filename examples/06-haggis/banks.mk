# banks.mk: written by sp.py. Do not edit it by hand; run sp.py to change it.

# The bank rules use the file list code of the Makefile that sp.py new writes.
ifndef sp_lst_srcs
$(error banks.mk needs the Makefile of framework 0.2.0 or later. Run tools/sp_upgrade.py of the framework in this folder)
endif

SP_TYPE := nex
SP_LIB := ../..
SP_BANK_NAMES := iso game music
SP_BANK_iso := 19
SP_BANK_game := 22
SP_BANK_music := 23
SP_PAGE_NAMES := isoart isomap things buildings piper beasts panel hills_a hills_b hills_c hills_d
SP_PAGE_isoart := 25
SP_PAGE_isomap := 26
SP_PAGE_things := 27
SP_PAGE_buildings := 28
SP_PAGE_piper := 29
SP_PAGE_beasts := 30
SP_PAGE_panel := 31
SP_PAGE_hills_a := 40
SP_PAGE_hills_b := 41
SP_PAGE_hills_c := 42
SP_PAGE_hills_d := 43

# Each page is linked at 0xC000, where sp_far8 runs it.
SP_PRAGMAS := -pragma-define:CRT_ORG_BANK_12_H=0xC000 -pragma-define:CRT_ORG_BANK_13_L=0xC000 -pragma-define:CRT_ORG_BANK_13_H=0xC000 -pragma-define:CRT_ORG_BANK_14_L=0xC000 -pragma-define:CRT_ORG_BANK_14_H=0xC000 -pragma-define:CRT_ORG_BANK_15_L=0xC000 -pragma-define:CRT_ORG_BANK_15_H=0xC000 -pragma-define:CRT_ORG_BANK_20_L=0xC000 -pragma-define:CRT_ORG_BANK_20_H=0xC000 -pragma-define:CRT_ORG_BANK_21_L=0xC000 -pragma-define:CRT_ORG_BANK_21_H=0xC000

# Output settings for the bank rules; the Makefile sets them (make V=1 prints full commands).
Q ?= @
SAY ?= @echo

# Data files placed by sp.py asset add: a change to one compiles its list again.
SP_ASSETS_main := 
SP_ASSETS_iso := 
SP_ASSETS_game := build/art/panel.nxp
SP_ASSETS_music := build/music/pipes.bin
SP_ASSETS_isoart := build/art/ground.spr build/art/movers.nxp
SP_ASSETS_isomap := build/map/glen.blk
SP_ASSETS_things := build/art/things.spr
SP_ASSETS_buildings := build/art/buildings.spr
SP_ASSETS_piper := build/art/piper.spr
SP_ASSETS_beasts := build/art/haggis.spr build/art/nessie.spr build/art/notes.spr build/art/midges.spr
SP_ASSETS_panel := build/art/panel.nxt
SP_ASSETS_hills_a := build/art/hills_aa
SP_ASSETS_hills_b := build/art/hills_ab
SP_ASSETS_hills_c := build/art/hills_ac
SP_ASSETS_hills_d := build/art/hills_ad

# A bank is compiled only when its list has a file that main memory does not.
# SP_SRCS_NAME is set in the Makefile, after it includes banks.mk.
SP_BANK_OBJS =

# Bank iso: 16K bank 19, at 0xC000 when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_iso)),$(TMP_DIR)/bank_iso.o)
$(TMP_DIR)/bank_iso.o: $(call sp_lst_files,src/iso/iso.lst) $(SP_ASSETS_iso) $(DEPS) | dirs
	$(SAY) "  CC    bank iso (src/iso/iso.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_19 --constsegBANK_19 \
		--datasegBANK_19 --bsssegBANK_19 \
		$(SP_SRCS_iso) -o$@

# Bank game: 16K bank 22, at 0xC000 when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_game)),$(TMP_DIR)/bank_game.o)
$(TMP_DIR)/bank_game.o: $(call sp_lst_files,src/game/game.lst) $(SP_ASSETS_game) $(DEPS) | dirs
	$(SAY) "  CC    bank game (src/game/game.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_22 --constsegBANK_22 \
		--datasegBANK_22 --bsssegBANK_22 \
		$(SP_SRCS_game) -o$@

# Bank music: 16K bank 23, at 0xC000 when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_music)),$(TMP_DIR)/bank_music.o)
$(TMP_DIR)/bank_music.o: $(call sp_lst_files,src/music/music.lst) $(SP_ASSETS_music) $(DEPS) | dirs
	$(SAY) "  CC    bank music (src/music/music.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_23 --constsegBANK_23 \
		--datasegBANK_23 --bsssegBANK_23 \
		$(SP_SRCS_music) -o$@

# Page isoart: 8K page 25 (second half of 16K bank 12), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_isoart)),$(TMP_DIR)/page_isoart.o)
$(TMP_DIR)/page_isoart.o: $(call sp_lst_files,src/isoart/isoart.lst) $(SP_ASSETS_isoart) $(DEPS) | dirs
	$(SAY) "  CC    page isoart (src/isoart/isoart.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_12_H --constsegBANK_12_H \
		--datasegBANK_12_H --bsssegBANK_12_H \
		$(SP_SRCS_isoart) -o$@

# Page isomap: 8K page 26 (first half of 16K bank 13), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_isomap)),$(TMP_DIR)/page_isomap.o)
$(TMP_DIR)/page_isomap.o: $(call sp_lst_files,src/isomap/isomap.lst) $(SP_ASSETS_isomap) $(DEPS) | dirs
	$(SAY) "  CC    page isomap (src/isomap/isomap.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_13_L --constsegBANK_13_L \
		--datasegBANK_13_L --bsssegBANK_13_L \
		$(SP_SRCS_isomap) -o$@

# Page things: 8K page 27 (second half of 16K bank 13), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_things)),$(TMP_DIR)/page_things.o)
$(TMP_DIR)/page_things.o: $(call sp_lst_files,src/things/things.lst) $(SP_ASSETS_things) $(DEPS) | dirs
	$(SAY) "  CC    page things (src/things/things.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_13_H --constsegBANK_13_H \
		--datasegBANK_13_H --bsssegBANK_13_H \
		$(SP_SRCS_things) -o$@

# Page buildings: 8K page 28 (first half of 16K bank 14), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_buildings)),$(TMP_DIR)/page_buildings.o)
$(TMP_DIR)/page_buildings.o: $(call sp_lst_files,src/buildings/buildings.lst) $(SP_ASSETS_buildings) $(DEPS) | dirs
	$(SAY) "  CC    page buildings (src/buildings/buildings.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_14_L --constsegBANK_14_L \
		--datasegBANK_14_L --bsssegBANK_14_L \
		$(SP_SRCS_buildings) -o$@

# Page piper: 8K page 29 (second half of 16K bank 14), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_piper)),$(TMP_DIR)/page_piper.o)
$(TMP_DIR)/page_piper.o: $(call sp_lst_files,src/piper/piper.lst) $(SP_ASSETS_piper) $(DEPS) | dirs
	$(SAY) "  CC    page piper (src/piper/piper.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_14_H --constsegBANK_14_H \
		--datasegBANK_14_H --bsssegBANK_14_H \
		$(SP_SRCS_piper) -o$@

# Page beasts: 8K page 30 (first half of 16K bank 15), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_beasts)),$(TMP_DIR)/page_beasts.o)
$(TMP_DIR)/page_beasts.o: $(call sp_lst_files,src/beasts/beasts.lst) $(SP_ASSETS_beasts) $(DEPS) | dirs
	$(SAY) "  CC    page beasts (src/beasts/beasts.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_15_L --constsegBANK_15_L \
		--datasegBANK_15_L --bsssegBANK_15_L \
		$(SP_SRCS_beasts) -o$@

# Page panel: 8K page 31 (second half of 16K bank 15), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_panel)),$(TMP_DIR)/page_panel.o)
$(TMP_DIR)/page_panel.o: $(call sp_lst_files,src/panel/panel.lst) $(SP_ASSETS_panel) $(DEPS) | dirs
	$(SAY) "  CC    page panel (src/panel/panel.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_15_H --constsegBANK_15_H \
		--datasegBANK_15_H --bsssegBANK_15_H \
		$(SP_SRCS_panel) -o$@

# Page hills_a: 8K page 40 (first half of 16K bank 20), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_hills_a)),$(TMP_DIR)/page_hills_a.o)
$(TMP_DIR)/page_hills_a.o: $(call sp_lst_files,src/hills_a/hills_a.lst) $(SP_ASSETS_hills_a) $(DEPS) | dirs
	$(SAY) "  CC    page hills_a (src/hills_a/hills_a.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_20_L --constsegBANK_20_L \
		--datasegBANK_20_L --bsssegBANK_20_L \
		$(SP_SRCS_hills_a) -o$@

# Page hills_b: 8K page 41 (second half of 16K bank 20), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_hills_b)),$(TMP_DIR)/page_hills_b.o)
$(TMP_DIR)/page_hills_b.o: $(call sp_lst_files,src/hills_b/hills_b.lst) $(SP_ASSETS_hills_b) $(DEPS) | dirs
	$(SAY) "  CC    page hills_b (src/hills_b/hills_b.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_20_H --constsegBANK_20_H \
		--datasegBANK_20_H --bsssegBANK_20_H \
		$(SP_SRCS_hills_b) -o$@

# Page hills_c: 8K page 42 (first half of 16K bank 21), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_hills_c)),$(TMP_DIR)/page_hills_c.o)
$(TMP_DIR)/page_hills_c.o: $(call sp_lst_files,src/hills_c/hills_c.lst) $(SP_ASSETS_hills_c) $(DEPS) | dirs
	$(SAY) "  CC    page hills_c (src/hills_c/hills_c.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_21_L --constsegBANK_21_L \
		--datasegBANK_21_L --bsssegBANK_21_L \
		$(SP_SRCS_hills_c) -o$@

# Page hills_d: 8K page 43 (second half of 16K bank 21), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_hills_d)),$(TMP_DIR)/page_hills_d.o)
$(TMP_DIR)/page_hills_d.o: $(call sp_lst_files,src/hills_d/hills_d.lst) $(SP_ASSETS_hills_d) $(DEPS) | dirs
	$(SAY) "  CC    page hills_d (src/hills_d/hills_d.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_21_H --constsegBANK_21_H \
		--datasegBANK_21_H --bsssegBANK_21_H \
		$(SP_SRCS_hills_d) -o$@

# The bank's own rules, for files that make writes.
include src/iso/iso.mk
