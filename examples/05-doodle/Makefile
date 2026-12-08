# Makefile for doodle. This file is yours to edit; sp.py never changes it.
# sp.py keeps banks.mk: the framework's path and the banks with their build rules.

NAME := doodle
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

# A file list and every file it names. Paths in a .lst are relative to the .lst.
# Defined before banks.mk: make expands a rule's prerequisites when it reads the rule.
sp_lst_files = $(1) $(addprefix $(dir $(1)),$(shell cat $(1)))

# A change to a header (the project's or the framework's), the pragmas or the build
# files compiles everything again. SP_LIB is set in banks.mk, so DEPS uses =, not :=.
DEPS = $(wildcard src/*.h src/*/*.h $(SP_LIB)/src/*/*.h) zpragma.inc banks.mk Makefile

# banks.mk has rules of its own, so name the default target first.
.DEFAULT_GOAL := all
include banks.mk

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
CFLAGS = +zxn -vn -startup=30 -clib=sdcc_iy -SO3 --opt-code-size $(OPT_FLAGS) \
	-I$(SP_LIB_ABS)/src -pragma-include:$(CURDIR)/zpragma.inc $(SP_PRAGMAS) -Ddotn

.PHONY: all release dirs clean
all: $(OUT_DIR)/$(NAME)

release:
	$(Q)$(MAKE) all BUILD_TYPE=release

dirs:
	$(Q)mkdir -p $(TMP_DIR)

$(TMP_DIR)/main.o: $(call sp_lst_files,src/main.lst) $(SP_ASSETS_main) $(DEPS) | dirs
	$(SAY) "  CC    main memory (src/main.lst)"
	$(Q)$(CC) $(CFLAGS) -c @src/main.lst -o$@

# appmake names a dot command from the first 8 characters of -o, in capitals,
# so the link runs inside TMP_DIR. Main memory ends below the stack (zpragma.inc).
$(OUT_DIR)/$(NAME): $(TMP_DIR)/main.o $(SP_BANK_OBJS)
	$(SAY) "  LINK  $@"
	$(Q)$(call Z88DK_RUN,$(abspath $(TMP_DIR))) zcc $(CFLAGS) -m main.o $(notdir $(SP_BANK_OBJS)) \
		-o$(NAME) -create-app -subtype=dotn -Cz"--fullsize --main-fence 0xBBD8"
	$(Q)mv $(TMP_DIR)/$(NAME) $@

clean:
	rm -rf $(BUILD_DIR) zcc_opt.def

.DELETE_ON_ERROR:
