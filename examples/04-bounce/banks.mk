# banks.mk: written by sp.py. Do not edit it by hand; run sp.py to change it.

# The bank rules use the file list code of the Makefile that sp.py new writes.
ifndef sp_lst_srcs
$(error banks.mk needs the Makefile of framework 0.2.0 or later. Run tools/sp_upgrade.py of the framework in this folder)
endif

SP_TYPE := nex
SP_LIB := ../..
SP_BANK_NAMES := fx
SP_BANK_fx := 40
SP_PAGE_NAMES := 

SP_PRAGMAS :=

# Output settings for the bank rules; the Makefile sets them (make V=1 prints full commands).
Q ?= @
SAY ?= @echo

# Data files placed by sp.py asset add: a change to one compiles its list again.
SP_ASSETS_main := 
SP_ASSETS_fx := 

# A bank is compiled only when its list has a file that main memory does not.
# SP_SRCS_NAME is set in the Makefile, after it includes banks.mk.
SP_BANK_OBJS =

# Bank fx: 16K bank 40, at 0xC000 when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_fx)),$(TMP_DIR)/bank_fx.o)
$(TMP_DIR)/bank_fx.o: $(call sp_lst_files,src/fx/fx.lst) $(SP_ASSETS_fx) $(DEPS) | dirs
	$(SAY) "  CC    bank fx (src/fx/fx.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_40 --constsegBANK_40 \
		--datasegBANK_40 --bsssegBANK_40 \
		$(SP_SRCS_fx) -o$@
