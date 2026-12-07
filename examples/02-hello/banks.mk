# banks.mk: written by sp.py. Do not edit it by hand; run sp.py to change it.

SP_TYPE := nex
SP_LIB := ../..
SP_BANK_NAMES := 
SP_PAGE_NAMES := 

SP_PRAGMAS :=

# Output settings for the bank rules; the Makefile sets them (make V=1 prints full commands).
Q ?= @
SAY ?= @echo

# Data files placed by sp.py asset add: a change to one compiles its list again.
SP_ASSETS_main := 

# A bank is compiled only when its .lst names at least one file.
SP_BANK_OBJS :=
