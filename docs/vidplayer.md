# vidplayer

PLAYVID, the video player dot command for the ZX Spectrum Next. It plays uncompressed video with sound straight from the SD card, on Layer 2, with the sound on the DACs.

The original player is by aralbrec, from the System/Next distribution (tbblue), `src/c/DotCommands/playvid/`. Its licence is MIT, through the Next License. `src/vidplayer/CREDITS.md` gives the origin and the licence terms, and `src/vidplayer/LICENSE-NEXT.md` is the Next License. Every copy of this code, in source or built form, keeps both files with it.

`src/vidplayer/README.TXT` is the author's own description: the formats, the command line, and how the player works.

The folder is the whole player, as the original has it, plus `vp_nex.inc`, `vp_nex.c` and `vp_nex.h`, with which a NEX plays video ([Play video in a NEX](#play-video-in-a-nex)). It uses no other framework folder.

## Formats

| Format | Picture | Palette | Frames a second | Sound | Sectors a frame | Player |
|---|---|---|---|---|---|---|
| 0 | 320x240 | per frame | 16.7 | 933 stereo samples, 15.6 kHz | 155 | `video_320x240_palette.asm` |
| 1 | 320x240 | fixed | 16.7 | 933 stereo samples, 15.6 kHz | 154 | `video_320x240.asm` |
| 2 | 256x240 | per frame | 16.7 | 1866 stereo samples, 31.1 kHz | 129 | `video_256x240_palette.asm` |
| 3 | 256x240 | fixed | 16.7 | 1866 stereo samples, 31.1 kHz | 128 | `video_256x240.asm` |
| 4 | 256x192 | per frame | 25 | 933 mono samples, 23.3 kHz | 99 | `video_256x192_m_palette.asm` |
| 5 | 256x192 | fixed | 25 | 933 mono samples, 23.3 kHz | 98 | `video_256x192_m.asm` |

The top of each player file gives the byte layout of a frame. The player picks the format from the file size: the first format, in the order above, with a frame size that divides the size. `-0` to `-5` on the command line force a format.

## How the player is built

The dot command is in three parts.

- **DivMMC memory, at 0x2000:** `interrupts-common.asm`, `main.c` and `sd.c`, with z88dk's startup code and library.
- **0x8000 and up:** `in_key_translation_table.asm`, `mem.c`, `option.c`, `state.c` and `user_interaction.c`, compiled into sections `CODE1` and `VARS1`. `interrupts-common.asm` also puts the interrupt vector table and the interrupt routines (`vp_isr.inc`) at 0x8000, then the variables the players share with the C code (`vp_common.inc`, section `COMMON`), then `VARS2`, then a 256-byte stack below 0x9300. `mmap.inc` adds these sections to z88dk's memory map.
- **Six players:** each is a separate binary assembled at 0x9300, exactly 0x6D00 bytes long. They are appended to the dot command, format 0 first. When the dot command has picked the format, `main.c` reads that one player from its own file to 0x9300.

A player uses the dot command's variables by address. The link writes them to `playvidp.dfc` (`-gf` with the symbols that `playvid.rxp` selects), and each player includes that file. So the link output is called `playvidp`, and the players are assembled after the link.

`zpragma.inc` holds the player's z88dk pragmas: the stack at 0x9300, the RAM pages the dot command gets for 0x8000 and up, the standard Z80 memory map, and `mmap.inc` appended to it.

While a video plays, MMU2 (0x4000 to 0x5FFF) holds the sound buffer and MMU3 (0x6000 to 0x7FFF) is the window into Layer 2. `README.TXT` describes the memory that the player gets from NextZXOS and the hardware state that it saves and puts back.

## Timing

The players are written for speed. Each format has its own code path, and the sound is played by CTC interrupts. The CTC divider of each format divides exactly into the time of one video frame at VGA 50 Hz, so that the sound stays in step with the picture. Each frame must be read from the card and written to Layer 2 within that time.

Do not change the order, the instructions or the alignment of the player code or of the interrupt routines in `vp_isr.inc`. A change of even a few T-states a byte can push a frame over its time. The one exception is the call to the per-frame hook (below). It runs once a frame, in time the player otherwise spends waiting, and with an empty hook it costs one `call` and one `ret` a frame.

## The per-frame hook

Each player calls `v_frame_hook` once a frame, when the frame is read and before the player waits for the frame's display time. It is the place for work that must run every frame while a video plays, such as a menu drawn over the video. The hook's work and the frame's read must fit in the frame's time together.

Where it comes from:

- In a dot command, the default in `main.c` does nothing. A program that needs the hook links its own `v_frame_hook` and its own copy of `main.c` without the default.
- In a NEX, the program links `v_frame_hook` in its play page, with `vp_nex.inc` ([Play video in a NEX](#play-video-in-a-nex)). There is no default.

What the hook must keep (`video.h`):

- BC, DE, HL, IX, IY and the alternate registers. AF can change. When the hook is called, C holds the card's data port (0xEB), and DE and IY the sectors left in the file fragment. The sound interrupt owns the alternate registers.
- MMU2, the sound buffer, which the sound interrupt reads.
- NextReg 0x40, 0x41, 0x43 and 0x44. The palette players write each frame's 512 palette bytes through NextReg 0x44 and never set NextReg 0x40, so each frame starts at the palette index where the last one stopped.

What the hook may do:

- Map MMU3. The player maps MMU3 again for each 8K of Layer 2 that it writes.
- End the play after the current frame: write 0xFFFFFFFF to `v_frame_count`. The player flips the frame, counts the frame count up to 0, waits for the frame's time and returns 0.

## Key control

Each player checks the keyboard at the start of every frame: it reads port 0xFE with all rows, and when a key is down it returns the key bits. The info block at 0x9300 (`struct vpi` in `video.h`) has the address of the check's `ret nz` in `key_stop`. Write `VP_KEYS_IGNORE` (a `nop`) there and keys no longer stop the player; the per-frame hook can read them instead. `VP_KEYS_STOP` puts the check back. The byte keeps its value while the player stays loaded. In a NEX, `vp_nex_play` writes it on each play.

## Differences from the framework rules

The player keeps its original names and layout, so it differs from the rules in `AGENTS.md`:

- Its names do not start with `sp_`, and its files are not one function a file. `sp.py lib add` does not know them; a project lists the files in its `.lst` files by hand.
- The player entry points have no C declarations with `__preserves_regs`. C calls them through `video_player_jump_table` at 0x9310, a table of 12 addresses in each player: VGA and HDMI, at 50 Hz and 60 Hz, each silent, mono and stereo. `main.c` picks one from NextReg 0x11, the display rate and the `-a` option; `vp_nex_init` picks the stereo one for NextReg 0x11 and the display rate. Each entry keeps IX and IY and returns a code in L: 0 when the frames have played, the key bits read from port 0xFE when a key stopped it, and 0xFF when the card stream did not start at a new file fragment. AF, BC, DE, HL and their alternates can change. The alternate registers belong to the sound interrupt while a video plays.
- The interrupt routines, the players and `vp_nex_run` have no C equivalent. Their work depends on exact T-state counts, on the CTC and on the memory map changing under them, which C cannot express.
- The framework's `make check` leaves out the players (`src/vidplayer/video_*.asm`), because they assemble only against a linked program. `vp_nex.c` is checked for a NEX only; a dot command build of it stops with `#error`. The `.inc` files are assembled only inside a program's own files.

## Make your own PLAYVID

This builds the PLAYVID dot command in a new project with the framework.

1. Make a dot command project. A dot command name has at most 8 characters, so the project is `playvid`, and the build writes `build/debug/playvid`, or `build/release/playvid` with `make release`.

   ```
   python3 path/to/gitinit2gameshit/tools/sp.py new playvid --dotn --empty
   cd playvid
   rm src/main.c
   cp lib/gitinit2gameshit/src/vidplayer/zpragma.inc zpragma.inc
   ```

2. Write `src/main.lst`, the code in DivMMC memory:

   ```
   ../lib/gitinit2gameshit/src/vidplayer/interrupts-common.asm
   ../lib/gitinit2gameshit/src/vidplayer/main.c
   ../lib/gitinit2gameshit/src/vidplayer/sd.c
   ```

   and `src/ram.lst`, the code at 0x8000 and up:

   ```
   ../lib/gitinit2gameshit/src/vidplayer/in_key_translation_table.asm
   ../lib/gitinit2gameshit/src/vidplayer/mem.c
   ../lib/gitinit2gameshit/src/vidplayer/option.c
   ../lib/gitinit2gameshit/src/vidplayer/state.c
   ../lib/gitinit2gameshit/src/vidplayer/user_interaction.c
   ```

3. In the `Makefile`, after the `CFLAGS` line, name the module folder and the players:

   ```make
   VP := $(SP_LIB_ABS)/src/vidplayer

   # The players, in the order the dot command reads them: format 0 first.
   PLAYERS := video_320x240_palette video_320x240 video_256x240_palette video_256x240 \
   	video_256x192_m_palette video_256x192_m
   PLAYER_BINS := $(foreach p,$(PLAYERS),$(TMP_DIR)/$(p).bin)
   PLAYER_SRCS := $(foreach p,$(PLAYERS),$(VP)/$(p).asm) \
   	$(VP)/video_stream_jump_table.asm $(VP)/video_stream_postamble.asm
   ```

   Replace the rule for `$(OUT_DIR)/$(NAME)` with these rules:

   ```make
   $(TMP_DIR)/ram.o: $(call sp_lst_files,src/ram.lst) $(DEPS) | dirs
   	$(SAY) "  CC    0x8000 memory (src/ram.lst)"
   	$(Q)$(CC) $(CFLAGS) -c --codesegCODE1 --constsegVARS1 --datasegVARS1 @src/ram.lst -o$@

   $(TMP_DIR)/playvidp: $(TMP_DIR)/main.o $(TMP_DIR)/ram.o $(SP_BANK_OBJS) $(VP)/mmap.inc $(VP)/playvid.rxp
   	$(SAY) "  LINK  $@"
   	$(Q)cp $(VP)/mmap.inc $(TMP_DIR)/mmap.inc
   	$(Q)rm -f $(TMP_DIR)/playvidp $(TMP_DIR)/PLAYVIDP $(TMP_DIR)/playvidp.dfc
   	$(Q)$(call Z88DK_RUN,$(abspath $(TMP_DIR))) zcc $(CFLAGS) -m -gf=$(VP)/playvid.rxp \
   		main.o ram.o $(notdir $(SP_BANK_OBJS)) -oplayvidp -create-app -subtype=dotn \
   		-Cm"--define=M4__CRT_APPEND_MMAP=1" -Cz"--clean --main-fence 0x9300"
   	$(Q)test -f $(TMP_DIR)/playvidp || mv $(TMP_DIR)/PLAYVIDP $(TMP_DIR)/playvidp

   $(TMP_DIR)/playvidp.dfc: $(TMP_DIR)/playvidp ;

   $(TMP_DIR)/%.bin: $(VP)/%.asm $(PLAYER_SRCS) $(TMP_DIR)/playvidp.dfc
   	$(SAY) "  ASM   $*"
   	$(Q)$(call Z88DK_RUN,$(VP)) z88dk-z80asm -b -m=z80n -I$(abspath $(TMP_DIR)) \
   		-O$(abspath $(TMP_DIR)) $*.asm

   $(OUT_DIR)/$(NAME): $(TMP_DIR)/playvidp $(PLAYER_BINS)
   	$(SAY) "  CAT   $@"
   	$(Q)cat $^ > $@
   ```

   The link runs in the build type's `tmp/` folder (`TMP_DIR`), because z88dk's startup code reads `./mmap.inc` from the folder it links in. `--main-fence 0x9300` stops the link when the dot command reaches the players' address.

4. Build:

   ```
   make release
   ```

   `make release` compiles with `--max-allocs-per-node200000`, the option of the original build. `make` builds without it; the players come out the same, but the C code is compiled differently.

5. Copy `build/release/playvid` to the `/dot` folder of the SD card as `PLAYVID`, and play a video with `.playvid film.vid`. `.playvid` on its own prints the options.

## Play video in a NEX

A NEX has its main memory at 0x8000 to 0xBFFF, and the player runs at 0x9300 to 0xFFFF. So while a video plays, the NEX's own memory is mapped out, and everything that must stay mapped is in one 8K page at 0x2000, the play page: the interrupt vector table and routines, the variables the player shares (`vp_common.inc`), the file fragment table, `vp_nex_run`, and the program's per-frame hook. The NEX carries one player, for one format, in its own banks.

Memory while a video plays:

| Address | Slot | Holds |
|---|---|---|
| 0x0000 to 0x1FFF | MMU0 | as the caller left it (the ROM) |
| 0x2000 to 0x3FFF | MMU1 | the play page |
| 0x4000 to 0x5FFF | MMU2 | the sound buffer page; the sound interrupt reads it |
| 0x6000 to 0x7FFF | MMU3 | the Layer 2 window; the player maps it for each 8K it writes |
| 0x8000 to 0x92FF | MMU4 | the first player page, below the player: the stack |
| 0x9300 to 0xFFFF | MMU4 to MMU7 | the player, in four consecutive pages |

The program's page plan (`struct vp_nex_pages` in `vp_nex.h`) names the pages: the play page, the sound buffer page, the first of the four player pages, and the first Layer 2 page. Layer 2 is two 80K buffers, pages `layer2` to `layer2 + 9` and `layer2 + 16` to `layer2 + 25`; `layer2` is even with bit 4 clear (the player swaps buffers by flipping bit 4). The six pages between the buffers hold the play page, the sound buffer and the player. These pages hold nothing else while the program plays video.

### How a NEX calls the player

- `vp_nex_init` once: the display settings for the player, both Layer 2 buffers black, and the play page's variables.
- `vp_nex_open` for each file: the file's card fragments into the play page's table. Or `vp_nex_open_map` for a video appended to the NEX's own file.
- `vp_nex_play` for each play: the start sector, the frame count and the key option into the play page, the card stream open, then `vp_nex_run` in the play page, which maps the player in, plays, and maps the NEX back.

Each esxDOS call runs with the caller's MMU1. The play page is mapped at 0x2000 only between those calls: in an esxDOS call DivMMC memory covers 0x0000 to 0x3FFF.

To play a file again from its start, call `vp_nex_play` again. Between two plays the sound is silent and the last picture stays on screen, while the player waits out its last frame, the stream closes and opens again, and the next play reads its first frame.

### Rules for the caller

- `vp_nex.c` links in main memory, below 0xC000: `vp_nex_init` and `vp_nex_play` map pages at 0xC000 (MMU6) and put MMU6 back.
- The play page: the project's own assembly file, with `SECTION PAGE_nn` for the play page `nn`, starts with `INCLUDE "vidplayer/vp_nex.inc"`, so the vector table is at 0x2000; `vp_nex_run` loads the I register with 0x20. `#pragma output CRT_ORG_PAGE_nn` in `zpragma.inc` links the section at 0x2000: for an even page `nn`, the value is `nn * 0x10000 + 0x2000` (0x2A2000 for page 42). The project's `v_frame_hook` follows in the same section. Code in the play page stays below 0x3D00: an instruction fetch from 0x3D00 to 0x3DFF can map DivMMC in (NextReg 0xBB bit 7).
- The play page's variables, the hook's own included, are in the play page. Main memory code maps the play page at 0x2000 (NextReg 0x51) to read or write them, and puts MMU1 back before an esxDOS call.
- `vp_nex_play` returns with interrupts off, in interrupt mode 1 whatever mode the caller had, and with the caller's I register, NextReg 0xC0, MMU2 to MMU7 and stack put back.
- Between plays, a program that writes a palette leaves NextReg 0x40 at 0 and NextReg 0x43 at `video_player_vars.w_layer2_palette` before the next play. `vp_nex_init` sets both.
- `vp_nex_init` sets NextReg 0x15 to 0x02 (sprites off, layers S L U). A program that shows the tilemap over the video sets the layers to S U L (0x08) after `vp_nex_init`.
- A key press shorter than a frame (61 ms in formats 0 to 3, 40 ms in formats 4 and 5) can fall between two reads of the keys, by the player or by the hook.

### The fragment table

The play page holds the table of the open video's pieces on the card, `vp_fm`: `VP_NEX_FRAGMENTS` entries of 8 bytes and one more, which is zero after the last piece. `VP_NEX_FRAGMENTS` is 128 unless the project sets it. A project that plays videos from a card where they can be in many pieces sets a larger number with `-DVP_NEX_FRAGMENTS=n`, given both to the compiler and to the assembler (`-Ca-DVP_NEX_FRAGMENTS=n`), so that `vp_nex.h` and `vp_nex.inc` agree. The table grows by 8 bytes an entry, and the play page must still hold it, the hook and their variables, with the code below 0x3D00. Put the hook's own large buffers after its code.

### Build a NEX that plays video

These steps add video to a NEX project from `sp.py new`. The example uses format 0, play page 42, sound buffer page 43, player pages 44 to 47 (banks 22 and 23) and Layer 2 pages 32 to 41 and 48 to 57.

1. `zpragma.inc`:

   ```c
   #pragma output CRT_ORG_PAGE_42 = 0x2A2000
   ```

2. The play page, `src/play.asm`, with the per-frame hook:

   ```
   SECTION PAGE_42

   INCLUDE "vidplayer/vp_nex.inc"

   PUBLIC _v_frame_hook

   _v_frame_hook:

      ret
   ```

3. The player, `src/player.asm`. The player is 0x6D00 bytes from 0x9300: 0x2D00 bytes in the first bank after 0x1300 bytes of stack space, 0x4000 in the second.

   ```
   SECTION BANK_22

      defs 0x1300
      BINARY "player_lo.bin"

   SECTION BANK_23

      BINARY "player_hi.bin"
   ```

4. `src/main.lst` gets `play.asm` and `../lib/gitinit2gameshit/src/vidplayer/vp_nex.c`. Do not put `player.asm` in it.

5. In the `Makefile`, add `-Ca-I$(SP_LIB_ABS)/src -Ca-I$(CURDIR)/$(TMP_DIR)` to `CFLAGS`, so the assembler finds `vidplayer/vp_nex.inc`, and the player's two parts in the build type's `tmp/` folder. Then replace the rule for `$(OUT_DIR)/$(NAME).nex` with these rules. The player is assembled against the addresses of the link, so the NEX is linked twice: the first link, without the player, writes `playvidp.dfc` with the symbols that `playvid_nex.rxp` selects; `sed` cuts each address to 16 bits and gives `_vp_card_flags` the name the players use, `__esx_stream_card_flags`; the second link adds the player and stops when the addresses moved.

   ```make
   VP := $(SP_LIB_ABS)/src/vidplayer
   PLAYER := video_320x240_palette
   PLAYER_SRCS := $(VP)/$(PLAYER).asm $(VP)/video_stream_jump_table.asm $(VP)/video_stream_postamble.asm

   $(TMP_DIR)/playvidp.dfc: $(TMP_DIR)/main.o $(SP_BANK_OBJS) $(VP)/playvid_nex.rxp
   	$(SAY) "  LINK  addresses for the player"
   	$(Q)rm -rf $(TMP_DIR)/link1 && mkdir -p $(TMP_DIR)/link1
   	$(Q)cp $(TMP_DIR)/main.o $(SP_BANK_OBJS) $(TMP_DIR)/link1/
   	$(Q)$(call Z88DK_RUN,$(abspath $(TMP_DIR)/link1)) zcc $(CFLAGS) -m -gf=$(VP)/playvid_nex.rxp \
   		main.o $(notdir $(SP_BANK_OBJS)) -o$(NAME)
   	$(Q)sed -E -e 's/= \$$[0-9A-F]*([0-9A-F]{4})/= $$\1/' -e 's/^DEFC _vp_card_flags /DEFC __esx_stream_card_flags/' \
   		$(TMP_DIR)/link1/$(NAME).dfc > $@

   $(TMP_DIR)/$(PLAYER).bin: $(PLAYER_SRCS) $(TMP_DIR)/playvidp.dfc
   	$(SAY) "  ASM   $(PLAYER)"
   	$(Q)$(call Z88DK_RUN,$(VP)) z88dk-z80asm -b -m=z80n -I$(abspath $(TMP_DIR)) \
   		-O$(abspath $(TMP_DIR)) $(PLAYER).asm

   $(TMP_DIR)/player_lo.bin $(TMP_DIR)/player_hi.bin: $(TMP_DIR)/$(PLAYER).bin
   	$(Q)test $$(wc -c < $<) -eq 27904
   	$(Q)head -c 11520 $< > $(TMP_DIR)/player_lo.bin
   	$(Q)tail -c +11521 $< > $(TMP_DIR)/player_hi.bin

   $(TMP_DIR)/player.o: src/player.asm $(TMP_DIR)/player_lo.bin $(TMP_DIR)/player_hi.bin | dirs
   	$(SAY) "  ASM   src/player.asm"
   	$(Q)$(CC) $(CFLAGS) -c src/player.asm -o$@

   $(OUT_DIR)/$(NAME).nex: $(TMP_DIR)/main.o $(TMP_DIR)/player.o $(SP_BANK_OBJS) $(TMP_DIR)/playvidp.dfc
   	$(SAY) "  LINK  $@"
   	$(Q)rm -f $(TMP_DIR)/$(NAME)_*.bin $(TMP_DIR)/$(NAME).dfc
   	$(Q)$(call Z88DK_RUN,$(abspath $(TMP_DIR))) zcc $(CFLAGS) -m -gf=$(VP)/playvid_nex.rxp \
   		main.o player.o $(notdir $(SP_BANK_OBJS)) \
   		-o$(NAME) -create-app -subtype=nex -Cz"--clean --fullsize --main-fence 0xC000"
   	$(Q)cmp -s $(TMP_DIR)/link1/$(NAME).dfc $(TMP_DIR)/$(NAME).dfc || \
   		{ echo "the second link moved the player's addresses"; exit 1; }
   	$(Q)mv $(TMP_DIR)/$(NAME).nex $@
   ```

   Add `$(VP)/vp_nex.inc $(VP)/vp_isr.inc $(VP)/vp_common.inc` to the prerequisites of `$(TMP_DIR)/main.o`.

6. In `main.c`:

   ```c
   #include "vidplayer/vp_nex.h"

   static const struct vp_nex_pages pages = { 42, 43, 44, 32 };

   int main(void)
   {
       vp_nex_init(&pages);
       if (vp_nex_open("FILM.VID") == 0)
           vp_nex_play(0, vp_nex_frames, VP_KEYS_STOP);
       for (;;) ;
   }
   ```

   Copy the NEX and `FILM.VID` into one folder of the SD card, and start the NEX there.

### vp_nex_init

```c
uint8_t vp_nex_init(const struct vp_nex_pages *pages);
```

Sets up the machine for the player: 28 MHz; the CTCs and the zxnDMA reset; both Layer 2 buffers black; the sound buffer silent; both Layer 2 palettes the fixed palette; Layer 2 in the player's mode, scroll and clip window (from the player's info block, copied to `vp_nex_info`); ULA off, Layer 2 on, hotkeys off, global transparency and fallback colour 0, layers S L U; NextReg 0x43 = 0x50 and 0x40 = 0. In the play page: the pages, the Layer 2 buffer and palette the player writes first, and the player entry for NextReg 0x11 and the display rate (50 or 60 Hz), with sound ([vp_nex_sound](#vp_nex_sound)). **Links in** main memory.

**Arguments**

- `pages`: the page plan. Not checked, except `layer2`.

**Returns** 0, or `VP_NEX_BAD_LAYER2` when `layer2` is odd or has bit 4 set.

**Changes** NextReg 0x07, 0x06, 0x12, 0x14, 0x15, 0x16, 0x17, 0x18, 0x1C, 0x40, 0x41, 0x43, 0x4A, 0x68, 0x69, 0x70, 0x71; the CTC channels 1 and 2 and the zxnDMA; the Layer 2 pages, the sound buffer page and the play page; `vp_nex_info`. MMU1 and MMU6 during the call, put back.

**Calls** none from the library.

### vp_nex_open

```c
uint8_t vp_nex_open(const char *name);
```

Opens the video file `name`, reads its card fragments into the play page's table (`vp_fm`, contiguous fragments joined), cuts the table back to the file size, keeps the card flags in the play page, and closes the file. Sets `vp_nex_frames`. **Links in** main memory.

**Arguments**

- `name`: the file name, as `esx_f_open` takes it.

**Returns** 0; `VP_NEX_FRAGMENTED` when the file has more than `VP_NEX_FRAGMENTS` pieces on the card ([The fragment table](#the-fragment-table); the table has one more entry, which `vp_nex_open` sets to zero: the player reads the entry after the last fragment when it ends); `VP_NEX_BAD_FORMAT` when the size is not a whole number of the player's frames; `VP_NEX_EMPTY` when the file has no frames; or the esxDOS error code of a call that failed. After an error, `vp_nex_frames` is 0.

**Changes** the play page's fragment table and card flags; `vp_nex_frames`. MMU1 during the call, put back.

**Calls** none from the library.

### vp_nex_open_map

```c
uint8_t vp_nex_open_map(uint32_t first, uint32_t sectors);
```

Opens a video that is part of the NEX's own file: file sectors `first` to `first + sectors - 1`, counted from the start of the NEX file. Videos appended to the NEX ([file.md](file.md#data-appended-to-a-nex)) are read this way, through the file that `.nexload` leaves open. It takes the card pieces of those sectors from the file map that `sp_nex_map_load` loaded ([file.md](file.md#sp_nex_map_load)), joins contiguous ones into the play page's table (`vp_fm`) and sets the entry after the last to zero, as `vp_nex_open` does. It makes no esxDOS call. Sets `vp_nex_frames`. **Links in** main memory, in its own file, `vp_nex_map.c`.

How a program uses it:

- Each video starts on a sector boundary of the NEX file: the player streams whole sectors. Appended data starts at `sp_nex_base`, so `sp_nex_base` must be a multiple of 512, and each video must start at a multiple of 512 inside the data. Then `first` is `sp_nex_base / 512` plus the video's sector in the data.
- Before the first call: `vp_nex_init` and `sp_nex_map_load`, with `sp_nex_fd.asm`, `sp_nex_map_state.c`, `sp_nex_map_load.c` and `sp_file_map_load.c` linked as [file.md](file.md) says. The map pages stay as `sp_nex_map_load` left them while videos are opened.
- The program finds where the appended data starts with `sp_nex_data_open`, or from the file size in `sp_nex_map_size` when it knows the size of its data. On a NEX of hundreds of megabytes, each of `sp_nex_data_open` and `sp_nex_map_load` takes seconds, because NextZXOS follows the file's cluster chain to its end.
- The fragment limit is the same as for `vp_nex_open`: at most `VP_NEX_FRAGMENTS` pieces a video. A file map entry covers at most 32 MB, but contiguous entries join into one piece.

**Arguments**

- `first`: the video's first sector in the NEX file.
- `sectors`: its size in sectors, a whole number of the player's frames.

**Returns** 0; `VP_NEX_EMPTY` when `sectors` is 0; `VP_NEX_BAD_FORMAT` when `sectors` is not a whole number of the player's frames; `VP_NEX_FRAGMENTED` when the video is in more than `VP_NEX_FRAGMENTS` pieces on the card; `SP_NEX_MAP_END` when no file map is loaded or the sectors go past the end of the file. After an error, `vp_nex_frames` is 0.

**Changes** the play page's fragment table and card flags; z88dk's `_esx_stream_card_flags`, which `vp_nex_play` passes to the stream start; `vp_nex_frames`. MMU1 and MMU6 during the call, put back.

**Calls** `sp_nex_map_state`.

### vp_nex_play

```c
uint8_t vp_nex_play(uint32_t first, uint32_t count, uint8_t keys);
```

Plays `count` frames of the open file from frame `first`, with the per-frame hook. **Links in** main memory.

**Arguments**

- `first`: 0 to `vp_nex_frames - 1`.
- `count`: 1 to `vp_nex_frames - first`.
- `keys`: `VP_KEYS_STOP` or `VP_KEYS_IGNORE` ([Key control](#key-control)).

**Returns** what the player returns: 0 when the frames have played or the hook ended the play, the key bits when a key stopped it; `VP_NEX_STREAM` (0xFF) when the card stream did not start, and when `first` or `count` is out of range, with nothing played. `vp_nex_left` is the number of frames not played when a key stopped the player, and 0 otherwise.

**Changes** Layer 2, the shown Layer 2 bank and palette (NextReg 0x12, 0x43), the Layer 2 palettes, the DACs, the CTC channel 2, the sound buffer page and the play page, and `vp_nex_left`: these stay as the play leaves them. The memory map of the play, MMU1 and MMU6 change during the call and are put back. On return interrupts are off and the interrupt mode is 1.

**Calls** `vp_nex_run`.

### vp_nex_sound

```c
void vp_nex_sound(uint8_t on);
```

Chooses whether the plays that follow have sound. The player's jump table has a silent, a mono and a stereo entry for each display; `vp_nex_init` chooses the display's stereo entry, and this function moves between that entry and the display's silent one. A silent play keeps the frame timing, reads the same sectors, and writes nothing to the DACs, which keep the last value written. **Links in** main memory.

**Arguments**

- `on`: 0 for silent plays, any other value for sound.

**Changes** the player entry in the play page. MMU1 during the call, put back.

**Calls** none.

### vp_nex_run

```c
uint8_t vp_nex_run(void) __preserves_regs(iyl,iyh);
```

In the play page (`vp_nex.inc`). Saves MMU2 to MMU7, the I register, NextReg 0xC0 and the stack pointer; maps the sound buffer and the player; sets the stack below the player; writes the key option into the player; switches to hardware im2 mode with the vector table at 0x2000; calls the player entry; then puts MMU2 to MMU7, the I register, NextReg 0xC0 and the stack pointer back, and sets interrupt mode 1. `vp_nex_play` calls it with the play page mapped and the stream open.

**Returns** the player's code in L.

**Keeps** IX and IY. AF, BC, DE, HL and their alternates can change. Interrupts are off on return, in interrupt mode 1.

## Build messages

The original code gives these messages, and the build prints them:

- `main.c`: a note that the format argument of `printf` is not a string literal, warning 323 (the type of `main`), warning 244 (the cast to the play function) and warning 110 (conditional flow changed by the optimizer).
- `main.c`: `z80MightRead unknown asm inst line: im 2`, many times, from z88dk's peephole optimizer on `intrinsic_im_2()`.
- The link: `Section CODE may overlap stack area in divmmc memory`. The dot command's stack is at 0x9300 (`zpragma.inc`), not in DivMMC memory.
