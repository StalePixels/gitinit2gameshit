# make check compiles every library file on its own with zsdcc, in z88dk's
# Docker image, twice: once for a NEX and once for a dot command (-Ddotn).
# It proves that the files compile. It does not link or run them.
# make check DIRS=src/layer2 compiles one folder.
# The files in DOTN_ONLY stop a NEX build with #error, so for a NEX the check
# passes when they fail to compile and fails when they compile. NEX_ONLY is the
# same for a dot command build.
# The files in CORE_30303 need core 3.03.03 (the zxnDDMA) and stop the build with
# #error unless the project requires that core or newer (docs/tools.md, "sp.py core
# set"). The check compiles them with SP_CORE_REQUIRED=0x030303. For a NEX it also
# compiles each one with no core and with 0x030302, and fails if either compiles.

Z88DK_IMAGE ?= z88dk/z88dk:latest
DIRS ?= src
BUILD := build

CFLAGS := +zxn -vn -clib=sdcc_iy -SO3 --opt-code-size -Isrc
# The vidplayer video players (src/vidplayer/video_*.asm) are not library files:
# each is a whole binary at 0x9300 that the program's own build assembles
# against the addresses of its dot command (docs/vidplayer.md), so they are
# not checked here.
NOT_LIBRARY := src/vidplayer/video_%.asm
SRCS = $(filter-out $(NOT_LIBRARY),$(shell find $(DIRS) \( -name '*.c' -o -name '*.asm' \) | sort))
DOTN_ONLY := src/mem/sp_page_alloc.c src/mem/sp_page_free.c src/mem/sp_page_run_reserve.c \
	src/file/sp_dot_data_state.c src/file/sp_dot_data_open.c src/file/sp_dot_data_seek.c \
	src/file/sp_dot_data_seek_fwd.c src/file/sp_dot_data_seek_bwd.c src/file/sp_dot_data_read.c \
	src/file/sp_dot_map_state.c src/file/sp_dot_map_load.c src/file/sp_dot_map_read.c \
	src/file/sp_dot_map_read_page.c
NEX_ONLY = src/vidplayer/vp_nex.c src/vidplayer/vp_nex_map.c src/file/sp_dot_run.c $(filter src/iso3d/% src/room/%,$(SRCS))
CORE_30303 = $(filter src/cache/% src/sound/%,$(SRCS))

.PHONY: check clean

check:
	@docker run --rm --user $$(id -u):$$(id -g) -e HOME=/tmp -v $(CURDIR):$(CURDIR) -w $(CURDIR) $(Z88DK_IMAGE) \
	  sh -c 'fail=0; for v in nex dotn; do d=; [ $$v = dotn ] && d=-Ddotn; \
	    for f in $(SRCS); do o=$(BUILD)/$$v/$${f%.*}.o; mkdir -p $$(dirname $$o); c=; \
	    case " $(CORE_30303) " in *" $$f "*) c=-DSP_CORE_REQUIRED=0x030303; \
	      if [ $$v = nex ]; then for b in "" -DSP_CORE_REQUIRED=0x030302; do \
	        if zcc $(CFLAGS) $$b -c -o $$o $$f 2>/dev/null; then echo "FAILED (nex): $$f compiles with $${b:-no core}, but it needs core 3.03.03"; fail=1; fi; \
	      done; fi ;; esac; \
	    case "$$v: $(DOTN_ONLY) " in "nex:"*" $$f "*) \
	      if zcc $(CFLAGS) -c -o $$o $$f 2>/dev/null; then echo "FAILED (nex): $$f compiles, but it is for dot commands only"; fail=1; fi ;; \
	    "dotn:"*) case " $(NEX_ONLY) " in *" $$f "*) \
	      if zcc $(CFLAGS) $$d -c -o $$o $$f 2>/dev/null; then echo "FAILED (dotn): $$f compiles, but it is for a NEX only"; fail=1; fi ;; \
	    *) zcc $(CFLAGS) $$d $$c -c -o $$o $$f || { echo "FAILED ($$v): $$f"; fail=1; } ;; esac ;; \
	    *) zcc $(CFLAGS) $$d $$c -c -o $$o $$f || { echo "FAILED ($$v): $$f"; fail=1; } ;; esac; done; done; exit $$fail'

clean:
	rm -rf $(BUILD)
