# Desktop builds

**Experimental.** Desktop builds are not ready for general use, and can change in any version.

`sp.py desktop build` compiles a project's C source for macOS or Linux. The library's own source runs on top of a model of the Next: its RAM and MMU slots, NextRegs, ports, screen layers, sprites, frame interrupt and AY chips. SDL3 gives the window, the sound and the input.

```sh
sp.py desktop build
build/desktop/bounce
```

Use it to work on a program with the computer's own debugger and checks. It does not take the place of a test on a Next or in an emulator: see [What it cannot tell you](#what-it-cannot-tell-you).

## What it needs

- A C compiler: clang or GCC.
- SDL3, found with `pkg-config`.
- Docker, the first time, to read z88dk's register and port names from its image.
- A project with a `banks.mk` ([tools.md](tools.md#what-banksmk-holds)). A dot command is built as if it were a NEX.
- Every file that the project's `Makefile` makes, such as converted graphics. Run `make` first.

## What it has

| Part | In the desktop build |
|---|---|
| Library folders | `ay`, `clock`, `df`, `draw`, `dma`, `input`, `irq`, `iso3d`, `layer2`, `mem`, `palette`, `rand`, `sprite`, `text`, `tilemap`, `tracker`, `zxn`; from `file`: `sp_dir_make_all`, `sp_file_line_read` and the `sp_nex_data` functions |
| Screen | The ULA screen with its border and ULANext, Layer 2 in its three modes, the tilemap, sprites with anchors and relatives, scrolling, clip windows, layer orders and blending |
| Sound | The three AY chips, with their stereo modes. The `tracker` folder plays its tunes with the C form of its player, and with the program's effects. The PT3 player [vt_sound](https://github.com/stefanbylund/vt_sound): a project that lists `vt_sound.asm` and `PT3PROM.asm` gets the same player in C, which writes the same AY registers in each frame. |
| Input | Keyboard, Kempston mouse, and two joypads as Kempston or MD pads |
| Files | `esx_f_open`, `_close`, `_read`, `_write`, `_seek`, `_fgetpos`, `_sync`, `_fstat`, `_stat`, `_unlink`, `_mkdir` |

The build stops with the names of the library functions that it does not have. These are the page allocation functions and `sp_page_total`, `sp_irq_vector_set`, the other `file` functions, and the `cache`, `copper`, `esp`, `sound`, `speech`, `uart` and `vidplayer` folders.

The model has no LoRes, no Timex screen modes, no beeper and no DACs. It draws each frame once, from the registers as they are at line 192, so it does not show a change that a program makes in the middle of a frame. Set `SP_DESKTOP_TRACE=1` when you run the program to see each register and port that it uses and the model does not have.

## Rules for the source

`SP_DESKTOP` is defined in a desktop build.

- **Fixed addresses.** Use `SP_PTR(0x6000)`, not `(uint8_t *)0x6000` ([mem.md](mem.md#fixed-addresses)). The build names each line that has the cast, also with an address that has a name, as in `(uint8_t *)LOAD_BUF`.
- **Pointers as numbers.** A pointer does not fit in a `uint16_t`. With clang the build stops at the cast; GCC warns. A `void *` that carries a small number, as the result of `sp_far16` can, is fine. To align a buffer, use `uintptr_t`, which has 16 bits on a Next: `(void *)(((uintptr_t)space + 31) & ~(uintptr_t)31)`.
- **`int`.** It has 32 bits here and 16 on a Next. A sum or product of `uint8_t` or `uint16_t` values can wrap on a Next and not here. Store it in a `uint16_t`, or cast it, before you compare it.
- **Interrupts.** The frame interrupt comes when the program waits: when it reads the active line, the keyboard or `SP_SYSVAR_FRAMES`, or halts. A program that does none of these for the length of a frame is interrupted where it is, as on a Next. So the rules for a handler are the same: it puts back each MMU slot that it changes, and a variable that it shares is `volatile`.
- **Data in a bank.** Data with a C name can be read at any time, mapped or not, so the desktop build does not show a missing `sp_far16`. `SP_PTR(0xC000)` reads the bank that is mapped.

### Assembly

The library's assembly routines have a C form in a comment, and the desktop build compiles that. A project's own routine can carry one in the same way: a comment after the routine, with "in C" in its first paragraph, then an empty line, then the code.

Three more forms need no change:

- A comment that is the whole function in C: `/* void *tick(void) { vt_play(); return 0; } */`.
- A routine that only saves registers with `push` and `pop`, makes one `call _name`, and returns. The desktop build calls `name()`.
- `__asm__("halt")`, which becomes `intrinsic_halt()`.

A file can also choose for itself. The build leaves a file with `SP_DESKTOP` in it as it is:

```c
#ifdef SP_DESKTOP
void copy_rows(void) { /* C */ }
#else
void copy_rows(void) __naked { /* assembly */ }
#endif
```

An `.asm` file with only data (`BINARY`, `defb`, `defw`, `defs`) works, in main memory and in a bank. The build leaves out an `.asm` file with code and says so. List C files that take its place in `src/desktop.lst`, one path on each line, relative to `src/`. No other build reads that list.

## Files

File names are relative to the folder that the program starts in, or to `SP_DESKTOP_FILES` when that is set. A drive letter and a leading `/` are taken off. `errno` has esxDOS's numbers, as on a Next.

The data that `sp.py nex append` puts after a NEX is a file of its own here, with the program's name and `.data`. `sp.py desktop build --data FILE` makes it. The `sp_nex_data` functions and `df` read it.

`sp_df_load_far` takes its address as `SP_PTR(0xC000)`, or as the C name of data in the bank. The load goes to the place that the argument names: into the bank's pages for `SP_PTR`, and into the named data for a name. Read it back in the same way.

## At the start

The registers have the values that `.nexload` gives a NEX: Layer 2 at bank 9, the fallback colour black, sprites on, 28 MHz, TurboSound on.

## Characters

`sp_font_rom_copy` gives SDL's debug font, because the Spectrum's character set is in its ROM. The letters have other shapes, in the same 8x8 cells.

## Keys

The computer's keys are the Next's keys. Shift is CAPS SHIFT, and Ctrl or Alt is SYMBOL SHIFT. Backspace and the arrow keys press CAPS SHIFT with 0, 5, 6, 7 or 8. F11 changes between a window and the full screen.

## Running without a window

With `SP_DESKTOP_FRAMES` set, the program opens no window and no sound device and does not wait between frames. It stops after that number of frames. Two runs with the same keys are the same, except in a program that works for more than 5 ms between two frames: the interrupt then comes at a different place each time.

| Variable | |
|---|---|
| `SP_DESKTOP_FRAMES` | The number of frames to run |
| `SP_DESKTOP_SHOT` | Write the last frame to this BMP file, with each row doubled to its shape on a display |
| `SP_DESKTOP_WAV` | Write the sound to this WAV file |
| `SP_DESKTOP_KEYS` | What to press, with commas between: `FRAME KEY FRAMES`, `FRAME button1 FRAMES`, `FRAME button2 FRAMES`, or `FRAME move DX DY` for the mouse |

```sh
SP_DESKTOP_FRAMES=250 SP_DESKTOP_KEYS="10 p 30, 100 space 2" SP_DESKTOP_SHOT=last.bmp build/desktop/bounce
```

## What it cannot tell you

- **Speed.** The computer is far faster than a Z80 at 28 MHz. A frame that is smooth here can be late on a Next.
- **Memory.** The linker here has no 16K banks and no limit on main memory.
- **Banking mistakes.** Code and named data are always there.
- **Hardware timing.** The zxnDMA copies in no time, and nothing happens between two lines of the program.

**Since** 0.3.0.
