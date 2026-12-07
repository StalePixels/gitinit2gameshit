# banks.mk: written by sp.py. Do not edit it by hand; run sp.py to change it.

SP_TYPE := nex
SP_LIB := ../..
SP_BANK_NAMES := game
SP_BANK_game := 40
SP_PAGE_NAMES := 

SP_PRAGMAS :=

# Output settings for the bank rules; the Makefile sets them (make V=1 prints full commands).
Q ?= @
SAY ?= @echo

# Data files placed by sp.py asset add: a change to one compiles its list again.
SP_ASSETS_main := 
SP_ASSETS_game := 

# A bank is compiled only when its .lst names at least one file.
SP_BANK_OBJS :=

# Bank game: 16K bank 40, at 0xC000 when mapped.
SP_BANK_OBJS += $(if $(strip $(shell cat src/game/game.lst)),$(TMP_DIR)/bank_game.o)
$(TMP_DIR)/bank_game.o: $(call sp_lst_files,src/game/game.lst) $(SP_ASSETS_game) $(DEPS) | dirs
	$(SAY) "  CC    bank game (src/game/game.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_40 --constsegBANK_40 \
		--datasegBANK_40 --bsssegBANK_40 \
		@src/game/game.lst -o$@
