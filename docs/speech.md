# speech

A voice. It makes speech from a text while the program runs. The text says which sounds to make, with the symbols of the Currah µSpeech, so a program that spoke with a µSpeech has its texts already. The library has no recording and no word in it.

```c
#include "speech/speech.h"
```

Compile with `-I` pointing at this repo's `src/` folder.

The voice is a man with a British accent. `sp_say_start` takes a text, and `sp_say_make` makes the next samples of it. Your program sends the samples to a DAC.

## The text

A letter is a sound. More than one letter for one sound is in brackets.

```
he(ll)(oo) (dth)air
```

| Symbols | Sound |
|---|---|
| `a` `e` `i` `o` `u` | short, as in at, end, it, on, up |
| `b` `c` `d` `f` `g` `h` `j` `k` `l` `m` `n` `p` `r` `s` `t` `v` `w` `y` `z` | as in English. `c` is `k`. There is no `q` and no `x`: write `kw` and `ks` |
| `(aa)` `(ay)` | hay |
| `(ee)` | see |
| `(ii)` | hive |
| `(oo)` `(eau)` | stove |
| `(ou)` `(ouu)` | root, food |
| `(uh)` | took |
| `(ar)` | arm |
| `(aer)` | repair |
| `(ear)` | clear |
| `(eh)` | wary |
| `(er)` `(err)` | leader, purr |
| `(or)` | sore |
| `(ow)` `(oy)` | now, boy |
| `(ch)` `(sh)` `(zh)` | church, ship, azure |
| `(th)` `(dth)` | thin, then |
| `(ng)` | tongue |
| `(ck)` `(wh)` `(ggg)` | the same as `k`, `w` and `g` |
| `(bb)` `(dd)` `(gg)` `(hh)` `(ll)` `(nn)` `(rr)` `(tt)` `(yy)` | the same as the one letter |

| Pause | Length |
|---|---|
| `'` | 15 ms |
| space | 45 ms |
| `,` | 200 ms |
| `.` | 400 ms |

A capital raises the pitch of its sound. In brackets, only the last letter counts: `(oU)` is raised and `(Ou)` is not. The pitch moves from one sound to the next, and falls over the text.

On a µSpeech, one wrong symbol makes the whole text silent. Here, the wrong symbol is left out.

## Symbols for a new phrase

`sp.py say` changes English into symbols, on your computer ([tools.md](tools.md#sppy-say)):

```
$ sp.py say "Hello, nice shot"
he(ll)(oo),n(ii)s (sh)ot
```

It says which words it guessed. Listen to those first. When a word sounds wrong, write its symbols in a file of your own and give it with `--words`, or put them in the text in braces.

For a whole program, put the phrases in a text file, one on each line, and let the build make a header from it:

```sh
sp.py say --file phrases.txt --words words.txt --out build/gen/phrases.h
```

```c
#include "phrases.h"

sp_say_start(SAY_NICE_SHOT, sizeof(SAY_NICE_SHOT) - 1);
```

The tool warns when a phrase is too long for `sp_say_start`. [tools.md](tools.md#the-header) has the lines for the `Makefile` that make the header and let the compiler find it.

## How it works

The throat gives a pulse some 100 times a second. After each pulse, the mouth rings at three or four frequencies, the formants, and each ring dies away. A table has such a ring for 64 frequencies. For each pulse, `sp_say_make` adds four of them, each with its strength. The frequencies and the strengths glide from one sound to the next. S, F, T and others also have a noise, which is a table too.

The voice itself is in `tools/sp_say.py`: the formants, the lengths and the levels of all sounds. `sp_say.py tables` writes the tables from it ([tools.md](tools.md#sp_saypy)).

## Memory

| What | Bytes | Where |
|---|---|---|
| the code and `sp_say_tables.h` | about 9 K | a 16K bank, or main memory. With the segments it is too large for an 8K page |
| `sp_say_segment`, the text as segments | 13 for each of `SP_SAY_SEGMENTS` (80) | where the code is |
| `sp_say_waves.bin` | 16384 | two 8K pages |
| `sp_say_noises.bin` | 14336 | the next two |

Make a 16K bank for the code, here bank 23, and add the functions to it:

```sh
sp.py bank add voice 23
sp.py lib add sp_say_start voice
sp.py lib add sp_say_make voice
```

Your own code that calls them, and that sets `sp_say_page`, goes in the same bank. Main memory calls it with `sp_far16` ([mem.md](mem.md)).

Tell the linker the bank's address in the project's `zpragma.inc`. Without it, z80asm warns `integer range` for the arrays:

```c
#pragma output CRT_ORG_BANK_23 = 0xC000
```

A sound has one to three segments, and a pause has one. Define `SP_SAY_SEGMENTS` for longer texts, 250 at most.

Two 16K banks that are next to each other hold the tables. Here they are 36 and 37, which are pages 72 to 75:

```sh
sp.py bank add waves 36
sp.py bank add noises 37
sp.py asset add lib/gitinit2gameshit/src/speech/sp_say_waves.bin waves --no-size
sp.py asset add lib/gitinit2gameshit/src/speech/sp_say_noises.bin noises --no-size
```

```c
sp_say_page = SP_BANK16(36);
```

## Time

A second of speech takes 6.3 million T-states, without the wait that each memory read has at 28 MHz. That is about a quarter of the CPU at 28 MHz, and about half of it at 14 MHz.

Work that takes more than a frame, such as a load, leaves the voice with no samples, and it stutters. Keep two or three frames of samples ready in a ring, and call `sp_say_make` inside the long work too.

## Play the samples

The samples are signed, and none is above `SP_SAY_PEAK`. A DAC takes unsigned ones, with silence at 128. The voice is made for `SP_SAY_RATE`, 15625 samples in a second, which is one for each video line at 50 Hz. Another rate changes its pitch and its speed.

One way is the copper: it writes a sample to NextReg 0x2D at each line, and the frame interrupt puts the next frame's samples in its list. The zxnDMA stays free. A program that has other sounds adds them to the voice there: with silence at 128 and the voice at `SP_SAY_PEAK`, 47 levels are left above it. Another way is to make the whole text in pages of its own, and play it with the `sound` folder ([sound.md](sound.md)).

This makes the first tenth of a second of a text. The buffer is in main memory or in the bank of the code:

```c
#include "mem/mem.h"
#include "speech/speech.h"

int8_t samples[1563];

sp_say_page = SP_BANK16(36);
sp_say_start("he(ll)(oo)", 10);
sp_say_make(samples, 1563);
```

## Rules for the caller

- `sp_say_make` maps the tables in the MMU slots `SP_SAY_MMU_SLOT` and the one after it, 2 and 3 unless you define it. So `to` cannot be in those slots, and the code that calls it cannot be there. It puts the pages back before it returns.
- An interrupt handler can run at any time. It must not call these functions, and must not expect its own page in those two slots.
- The text is read by `sp_say_start` only. Its place is free after the call.
- `sp_say_start`, `sp_say_make` and `sp_say_state` go in the same bank, or `sp_say_state` in main memory.
- `sp_say_make` changes its own code while it runs, so the code must be in RAM.

`sp_say_page`, `to` and the samples in it are not checked.

## File lists

Each function has a list of its own beside its source, for example `src/speech/sp_say_make.lst` ([tools.md](tools.md#file-lists)).

## sp_say_state

```c
extern uint8_t sp_say_page;
extern sp_say_segment_t sp_say_segment[];
extern uint8_t  sp_say_segments;
extern uint8_t  sp_say_now;
extern uint16_t sp_say_total;
```

The state of the voice, in `sp_say_state.c`. Set `sp_say_page` to the first of the four pages of the tables, before the first `sp_say_make`. The rest belongs to the functions of this folder. `sp_say_segments` is 0 when there is nothing left to say.

**Changes** nothing.

**Calls** none.

**Since** `0.4.0`

## sp_say_start

```c
uint8_t sp_say_start(const char *text, uint8_t n) __z88dk_callee;
```

Takes a text of `n` letters and makes its segments. A text that the voice was saying ends. With `n` at 0 the voice is silent.

**Arguments**

- `text`: the symbols. It needs no 0 at its end.
- `n`: how many letters, 0 to 255.

**Returns** 0, or how many letters it left out because they are no sound. `SP_SAY_CUT` (255) when the text has more than `SP_SAY_SEGMENTS` segments: the voice then says as much as fits.

**Changes** `sp_say_segment`, `sp_say_segments`, `sp_say_now` and `sp_say_total`. No MMU slot.

**Calls** `sp_say_state`.

**Since** `0.4.0`

## sp_say_make

```c
uint16_t sp_say_make(int8_t *to, uint16_t n) __z88dk_callee;
```

Makes the next `n` samples. The result is the same for any sizes of `n`.

**Arguments**

- `to`: where the samples go, outside the two slots.
- `n`: how many, 0 to 65535.

**Returns** how many it made. It is less than `n` at the end of the text, and 0 after that.

**Changes** the state. The MMU slots `SP_SAY_MMU_SLOT` and the one after it, which it puts back.

The two loops that make the samples are assembly. `sp_say_make.c` also holds them in C, commented out, for reference.

**Calls** `sp_mmu_slot_get`, `sp_mmu_slot_map`, `sp_say_state`.

**Since** `0.4.0`
