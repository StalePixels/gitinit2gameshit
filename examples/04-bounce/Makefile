# Makefile for bounce. This file is yours to edit; sp.py never changes it.
# sp.py keeps banks.mk: the framework's path and the banks with their build rules.
# gitinit2gameshit 0.3.0: the framework version of this project (tools/sp_upgrade.py).

NAME := bounce
BUILD_DIR := build

# Each build type, debug or release, has its own folder in build/, with its
# objects and the link's files in tmp/. A change of type never needs make clean:
# each type builds only what changed in its own folder. make release sets it.
BUILD_TYPE ?= debug
ifeq ($(filter debug release,$(BUILD_TYPE)),)
$(error BUILD_TYPE is debug or release, not $(BUILD_TYPE))
endif
OUT_DIR := $(BUILD_DIR)/$(BUILD_TYPE)
TMP_DIR := $(OUT_DIR)/tmp

# File lists. A .lst names one file per line, with its path relative to the
# .lst. A line @other.lst takes in another list, with its path relative to the
# list that names it. The framework has a list for each library function: its
# file and the lists of everything it calls. A list called NAME_main.lst holds
# code that must link in main memory: main memory takes every one that any
# list reaches. A bank or page leaves out every file that main memory has, and
# calls the copy in main memory.
# Defined before banks.mk: make expands a rule's prerequisites when it reads the rule.
#   sp_lst_read:   the lines of a list, read once; make stops when it is missing.
#   sp_lst_expand: the files of a list and of the lists it takes in, as absolute paths.
#   sp_lst_lists:  a list and every list it takes in, as absolute paths.
#   sp_lst_srcs:   the files of a list, each once, relative to the project when inside it.
#   sp_lst_files:  what a list's object depends on: its lists and its files.
sp_lst_cat = $(if $(wildcard $(1)),$(shell cat $(1)),$(error the file list $(1) is missing))
sp_lst_read = $(if $(filter undefined,$(origin sp_lst_cache_$(abspath $(1)))),$(eval sp_lst_cache_$(abspath $(1)) := $(call sp_lst_cat,$(1))))$(sp_lst_cache_$(abspath $(1)))
sp_lst_expand = $(foreach l,$(call sp_lst_read,$(1)),$(if $(filter @%,$(l)),$(call sp_lst_expand,$(dir $(1))$(patsubst @%,%,$(l))),$(abspath $(dir $(1))$(l))))
sp_lst_lists = $(abspath $(1)) $(foreach l,$(call sp_lst_read,$(1)),$(if $(filter @%,$(l)),$(call sp_lst_lists,$(dir $(1))$(patsubst @%,%,$(l)))))
sp_uniq = $(if $(1),$(firstword $(1)) $(call sp_uniq,$(filter-out $(firstword $(1)),$(1))))
sp_rel = $(patsubst $(CURDIR)/%,%,$(1))
sp_lst_srcs = $(call sp_rel,$(call sp_uniq,$(call sp_lst_expand,$(1))))
sp_lst_files = $(call sp_rel,$(call sp_lst_lists,$(1))) $(call sp_lst_srcs,$(1))

# A change to a header (the project's or the framework's), the pragmas or the build
# files compiles everything again. SP_LIB is set in banks.mk, so DEPS uses =, not :=.
DEPS = $(wildcard src/*.h src/*/*.h $(SP_LIB)/src/*/*.h) zpragma.inc banks.mk Makefile

# banks.mk has rules of its own, so name the default target first.
.DEFAULT_GOAL := all
include banks.mk

# The files that each list compiles: SP_SRCS_main, and SP_SRCS_NAME for each
# bank and page. Main memory has src/main.lst and every *_main.lst that any
# list reaches. A file can be in one bank or page only: in two, the link finds
# it twice, and code in a bank cannot call into another bank.
SP_LIST_NAMES := main $(SP_BANK_NAMES) $(SP_PAGE_NAMES)
sp_lst_of = $(if $(filter main,$(1)),src/main.lst,src/$(1)/$(1).lst)
SP_MAIN_LISTS := $(filter %_main.lst,$(call sp_uniq,$(foreach n,$(SP_LIST_NAMES),$(call sp_lst_lists,$(call sp_lst_of,$(n))))))
SP_SRCS_main := $(call sp_rel,$(call sp_uniq,$(call sp_lst_expand,src/main.lst) $(foreach m,$(SP_MAIN_LISTS),$(call sp_lst_expand,$(m)))))
$(foreach n,$(SP_BANK_NAMES) $(SP_PAGE_NAMES),$(eval SP_SRCS_$(n) := $(filter-out $(SP_SRCS_main),$(call sp_lst_srcs,$(call sp_lst_of,$(n))))))
sp_dup = $(firstword $(filter $(SP_SRCS_$(1)),$(SP_SRCS_$(2))))
$(foreach a,$(SP_BANK_NAMES) $(SP_PAGE_NAMES),$(foreach b,$(SP_BANK_NAMES) $(SP_PAGE_NAMES),$(if $(filter-out $(a),$(b)),$(if $(call sp_dup,$(a),$(b)),$(error $(call sp_dup,$(a),$(b)) is in two lists, $(call sp_lst_of,$(a)) and $(call sp_lst_of,$(b)), directly or through their @ lines. Code in one bank or page cannot call into another. Put the function that brings it in main memory, or put both functions in the same bank or page)))))

# z88dk runs in its Docker image. The project, and the framework when it is
# outside the project, are mounted at the same paths as on the host.
Z88DK_IMAGE ?= z88dk/z88dk:latest
SP_LIB_ABS := $(abspath $(SP_LIB))
SP_LIB_MOUNT := $(if $(filter $(CURDIR)/%,$(SP_LIB_ABS)),,-v $(SP_LIB_ABS):$(SP_LIB_ABS))
Z88DK_RUN = docker run --rm --user $(shell id -u):$(shell id -g) -e HOME=/tmp \
	-v $(CURDIR):$(CURDIR) $(SP_LIB_MOUNT) -w $(1) $(Z88DK_IMAGE)

# make prints one short line per step; make V=1 prints the full commands.
ifeq ($(V),1)
Q :=
SAY := @true
else
Q := @
SAY := @echo
endif

CC = $(call Z88DK_RUN,$(CURDIR)) zcc
# The release build sets the deeper register allocator search. That search makes
# compiling much slower.
OPT_FLAGS := $(if $(filter release,$(BUILD_TYPE)),--max-allocs-per-node200000)
CFLAGS = +zxn -vn -startup=1 -clib=sdcc_iy -SO3 --opt-code-size $(OPT_FLAGS) \
	-I$(SP_LIB_ABS)/src -pragma-include:$(CURDIR)/zpragma.inc $(SP_PRAGMAS)

# Sprite patterns: sp.py gfx turns the PNG files in art/ into pattern files,
# which src/art.asm includes in the program.
SP_PY := python3 $(SP_LIB)/tools/sp.py
ART_DIR := $(BUILD_DIR)/art
ART_FILES := $(ART_DIR)/ball.spr $(ART_DIR)/paddle.spr $(ART_DIR)/ball4.spr $(ART_DIR)/ball4.nxp

$(ART_DIR)/ball.spr $(ART_DIR)/paddle.spr: $(ART_DIR)/%.spr: art/%.png
	$(Q)mkdir -p $(ART_DIR)
	$(SAY) "  GFX   $@"
	$(Q)$(SP_PY) gfx sprites $< --std --palette none --out $@ >/dev/null

$(ART_DIR)/ball4.spr $(ART_DIR)/ball4.nxp: art/ball4.png
	$(Q)mkdir -p $(ART_DIR)
	$(SAY) "  GFX   $(ART_DIR)/ball4.spr"
	$(Q)$(SP_PY) gfx sprites $< --bits 4 --out $(ART_DIR)/ball4.spr >/dev/null

.PHONY: all release dirs clean
all: $(OUT_DIR)/$(NAME).nex

release:
	$(Q)$(MAKE) all BUILD_TYPE=release

dirs:
	$(Q)mkdir -p $(TMP_DIR)

$(TMP_DIR)/main.o: $(call sp_lst_files,src/main.lst) $(call sp_rel,$(SP_MAIN_LISTS)) $(SP_SRCS_main) $(SP_ASSETS_main) $(DEPS) $(ART_FILES) | dirs
	$(SAY) "  CC    main memory (src/main.lst)"
	$(Q)$(CC) $(CFLAGS) -c $(SP_SRCS_main) -o$@

# The link runs inside TMP_DIR, where appmake writes the NEX and the bank files.
$(OUT_DIR)/$(NAME).nex: $(TMP_DIR)/main.o $(SP_BANK_OBJS)
	$(SAY) "  LINK  $@"
	$(Q)rm -f $(TMP_DIR)/$(NAME)_*.bin
	$(Q)$(call Z88DK_RUN,$(abspath $(TMP_DIR))) zcc $(CFLAGS) -m main.o $(notdir $(SP_BANK_OBJS)) \
		-o$(NAME) -create-app -subtype=nex -Cz"--clean --fullsize --main-fence 0xC000"
	$(Q)mv $(TMP_DIR)/$(NAME).nex $@

clean:
	rm -rf $(BUILD_DIR) zcc_opt.def

.DELETE_ON_ERROR:
