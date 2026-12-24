# tracker

A music player for the Next's three AY chips. It plays the tunes of a song, a `.spm` text file, on one, two or three chips, from the frame interrupt, with the program's own sound effects over them. It does not play `.pt3` files.

```c
#include "tracker/tracker.h"
```

Compile with `-I` pointing at this repo's `src/` folder.

`sp.py trk compile` turns a song into the data that the player reads ([tools.md](tools.md#sppy-trk)). [The song](#the-song) describes the text format and [The data](#the-data) the compiled one.

The folder needs no newer core than 3.01. The [sound](sound.md) folder, a sample player, is separate: it uses the DACs, and this one uses the AY chips.

The [web tracker](https://www.stalepixels.com/dev/gi2gh/tracker/) plays, edits and writes songs in a browser. [examples/songs](../examples/songs/README.md) has complete songs as source.

## Where the parts go

| Part | Place |
|---|---|
| `sp_trk_frame`, `sp_trk_state` | main memory. The interrupt handler calls `sp_trk_frame`. |
| `sp_trk_tick`, the compiled tunes, and the program's effects | the music bank: one 16K CODE bank |
| `sp_trk_init` | any bank, or main memory. It runs once. |

The compiled tunes have the C name `sp_trk_data`. The effects function can also be in main memory.

## Adding it to a program

1. Make the bank, here bank 40, and add the functions:

   ```sh
   sp.py bank add music 40
   sp.py lib add sp_trk_frame main
   sp.py lib add sp_trk_tick music
   sp.py lib add sp_trk_init main
   sp.py lib add sp_irq_im2_on main
   ```

2. Compile the song in the `Makefile`. This rule comes after `include banks.mk`:

   ```make
   $(BUILD_DIR)/gen/tunes.bin: music/mygame.spm $(SP_LIB)/tools/sp_trk.py
   	$(Q)mkdir -p $(@D)
   	$(Q)python3 $(SP_LIB)/tools/sp.py trk compile $< --out $@
   ```

3. Make the file once, and add it to the bank:

   ```sh
   make build/gen/tunes.bin
   sp.py asset add build/gen/tunes.bin music --symbol sp_trk_data --no-size
   ```

4. Start the player before the interrupt handler, and call it from the handler:

   ```c
   #include "irq/irq.h"
   #include "mem/mem.h"
   #include "tracker/tracker.h"

   #define BANK_MUSIC 40
   #define IM2_TABLE SP_PTR(0xBFE0)     /* the 32 bytes above the stack of a NEX */

   void isr(void)
   {
       sp_trk_frame();
   }

   sp_trk_init(SP_BANK16(BANK_MUSIC), effects);     /* or 0 for no effects */
   sp_irq_im2_on(IM2_TABLE, isr);
   sp_trk_tune = 1;                                 /* the first tune */
   ```

## Choosing a tune

`sp_trk_tune` is the tune that the program wants, from 1 in the order of the song, or 0 for none. When it differs from the tune that plays, the player fades the old tune out, in about 0.6 seconds, and then starts the new one. The same number again changes nothing, so a tune goes on through a change of scene that wants the same tune. A tune sounds the same whatever played before it.

`sp_trk_playing` is the tune that plays now, `sp_trk_chips` the number of chips it uses, and `sp_trk_ticks` the ticks since it started, 50 a second. While a tune fades they still describe that tune.

To stop a tune at once, with no fade, clear the three variables with interrupts off. The next tick silences the chips, and a tune that the program asks for after that starts in the first tick:

```c
uint8_t state = sp_irq_save();
sp_trk_tune = 0;
sp_trk_playing = 0;
sp_trk_chips = 0;
sp_irq_restore(state);
```

## Sound effects

A tune on three chips uses all of them. A tune on two chips uses chips 1 and 2, and a tune on one chip only chip 2. The chips before those are free for the program.

The program gives `sp_trk_init` its effects function. Every tick:

1. The player fills `sp_trk_chip[0]` to `sp_trk_chip[2]`, the registers of the three chips.
2. `sp_trk_tick` calls the effects function, which changes the registers that it wants.
3. `sp_trk_tick` writes all three chips.

The player fills the registers again in every tick, so an effect has to put its registers there in each tick that it sounds. When it stops doing so, the channel is back with the tune, at the place that the tune has reached. On a chip that the tune does not use, the player sets registers 0 to 6 and the volumes to 0 and register 7 to 0x38 (tone on, noise off for every channel), so a channel that nobody sets is silent.

```c
/* A tone on channel n (0 to 2) of a chip. */
static void put(uint8_t chip, uint8_t n, uint16_t period, uint8_t volume)
{
    static const uint8_t tone[3] = { 0x01, 0x02, 0x04 };
    uint8_t *r = sp_trk_chip[chip].reg;

    r[7] = (uint8_t)((r[7] & ~tone[n]) | (tone[n] << 3));   /* tone on, noise off */
    r[8 + n] = volume;
    n <<= 1;
    r[n] = (uint8_t)period;
    r[n + 1] = (uint8_t)(period >> 8);
}
```

- **A free chip.** With a tune on two chips, the effects can use every channel of chip 0. With a tune on one chip, chips 0 and 1 are free.
- **A borrowed channel.** With a tune on three chips, an effect takes a channel from the tune. Songs keep their least important voice on `B0` for this. `sp_trk_chips` tells the effects function which of the two it has to do. It is the number for the tune that sounds, also while it fades, so chip 0 is not free until the tick in which the fade ends.
- **Noise.** A chip has one noise period, register 6, for its three channels.
- **The envelope.** `sp.py trk compile` refuses the envelope on chip 0, because an effect in the middle of one could not give it back. An effect on a free chip can use the envelope: it sets `env_low`, `env_high` and `env_shape`, sets `env_start` to 1 in its first tick, and has bit 4 set in the channel's volume.

The effects function runs in the interrupt, on the player's stack, with the music bank at 0xC000 to 0xFFFF. It must put back any MMU slot that it changes.

## Rules for the caller

- Nothing else may write the AY chips while the interrupt calls `sp_trk_frame`.
- The CPU runs at 28 MHz. The player can take close to a tenth of a frame in its longest tick.
- `sp_trk_frame` maps the music bank with `sp_far16`, which puts MMU6 and MMU7 back. An interrupt handler that saves the NextReg selected at port 0x243B, as `sp_irq_isr` does, can call it at any time.
- The tick has a stack of 128 bytes in main memory, because an interrupt in a file call runs on the small stack of NextZXOS. The effects function shares it.
- While `sp_trk_hold` is not 0, `sp_trk_frame` does nothing: it returns before it maps the music bank, and it writes no chip. Use it around code that must not have its MMU slots or its time taken, such as a data file read ([df.md](df.md)) or a read that streams from the card. The chips keep the notes that they play during the hold. To hold in silence, stop the tune first and let the fade end. As a count, `++sp_trk_hold` before and `--sp_trk_hold` after, holds can be inside each other.

## Checks and the caller

Nothing is checked. `sp_trk_tune` must be 0 or the number of a tune in the data.

## File lists

Each function has a list of its own beside its source, for example `src/tracker/sp_trk_tick.lst` ([tools.md](tools.md#file-lists)). `sp.py lib add` writes its `@` line. `sp_trk_state` and `sp_trk_frame` go to main memory whichever list names them.

## sp_trk_state

```c
extern volatile uint8_t sp_trk_tune;
extern volatile uint8_t sp_trk_hold;
extern volatile uint8_t sp_trk_playing;
extern volatile uint8_t sp_trk_chips;
extern volatile uint16_t sp_trk_ticks;
extern sp_trk_fx_t sp_trk_fx;
extern uint8_t sp_trk_page;
extern uint8_t sp_trk_60hz;
```

What the program, the interrupt and the music bank share, in `sp_trk_state.c`.

The program sets these two. It also writes `sp_trk_playing` and `sp_trk_chips`, but only to stop a tune with no fade ([Choosing a tune](#choosing-a-tune)).

- `sp_trk_tune`: the tune to play, from 1. 0 for none.
- `sp_trk_hold`: `sp_trk_frame` does nothing while this is not 0.

The player sets, and the program reads:

- `sp_trk_playing`: the tune that plays, 0 for none. During a fade it is still the old tune.
- `sp_trk_chips`: the number of chips that this tune uses, 1 to 3, also during its fade, or 0 when no tune plays. They are the last ones: 2 is chips 1 and 2.
- `sp_trk_ticks`: ticks since the tune started.

`sp_trk_init` sets `sp_trk_fx`, `sp_trk_page` and `sp_trk_60hz`.

It holds no code. The functions that use it can be in a bank.

**Links in** main memory.

**Changes** nothing.

**Calls** none.

**Since** `0.3.0`

## sp_trk_init

```c
typedef void (*sp_trk_fx_t)(void);

void sp_trk_init(uint8_t page, sp_trk_fx_t fx);
```

Turns the three AY chips on, in stereo with channel A on the left, B in the middle and C on the right. The user's choice of AY or YM sound stays. It stores where the music bank is and which function has the effects, and reads whether the video runs at 60 Hz. Call it once, before the interrupt calls `sp_trk_frame`. The chips themselves are first written by the first tick.

**Arguments**

- `page`: the bank page of the music bank, `SP_BANK16(n)` for 16K bank `n` ([mem.md](mem.md)).
- `fx`: the effects function, in the music bank or in main memory. 0 for none.

**Returns** nothing.

**Changes** NextReg 0x08 bit 1 on and bit 5 off, NextReg 0x09 bits 7 to 5 off, the NextReg selected at port 0x243B, `sp_trk_page`, `sp_trk_fx` and `sp_trk_60hz`. No MMU slot.

**Calls** `sp_trk_state`, `sp_video_is_60hz`.

**Since** `0.3.0`

## sp_trk_frame

```c
void sp_trk_frame(void);
```

One frame of sound: runs `sp_trk_tick` in the music bank, on a stack of its own. Call it in every frame interrupt. At 60 Hz every sixth call does nothing, so there are 50 ticks a second and a tune has the same speed at 50 and 60 Hz. Does nothing while `sp_trk_hold` is not 0.

**Returns** nothing.

**Links in** main memory.

**Changes** the NextReg selected at port 0x243B, and what `sp_trk_tick` changes. MMU6 and MMU7 are put back.

**Calls** `sp_trk_state`, `sp_far16`. It runs `sp_trk_tick` through `sp_far16`, in the music bank. Add `sp_trk_tick` to that bank.

**Since** `0.3.0`

## sp_trk_tick

```c
void *sp_trk_tick(void);

typedef struct {
    uint8_t reg[11];
    uint8_t env_low, env_high;
    uint8_t env_shape;
    uint8_t env_start;
    /* and fields of the player's own */
} sp_trk_chip_t;

extern sp_trk_chip_t sp_trk_chip[SP_TRK_CHIPS];
extern const uint8_t sp_trk_data[];
```

One tick of the sound: moves the tune on, calls the effects function, and writes the three chips. `sp_trk_frame` calls it. Link it in the music bank, with the compiled tunes as `sp_trk_data`.

`sp_trk_chip` is in the same file, so it is in the music bank. `reg` has registers 0 to 10 of each chip. `env_low`, `env_high` and `env_shape` are registers 11 to 13, which are written only in a tick with `env_start` at 1, because a write to register 13 starts the envelope again. With `env_start` at 2 the tick writes only registers 11 and 12: the period changes and the envelope goes on. The tick sets `env_start` to 0 after it writes the chips. In the first tick of a tune it is 1 for the chips that the tune uses. The fields after `env_start` belong to the player. An effect must not change them.

The routines that run for each channel, and the one that writes a chip, are assembly. `sp_trk_tick.c` also holds them in C, commented out, for reference.

**Returns** 0.

**Changes** the registers of the three AY chips and the chip selected at port 0xFFFD, `sp_trk_playing`, `sp_trk_chips`, `sp_trk_ticks` and `sp_trk_chip`. No MMU slot.

**Calls** `sp_trk_state`, and the effects function given to `sp_trk_init`.

**Since** `0.3.0`

## The song

A song is one text file with the extension `.spm`. It holds all the tunes of a program. A `;` starts a comment. A line that starts at the left margin opens something, and the indented lines under it belong to it. A pattern comes before the sections that use it, and a chord before the patterns. This is a complete song:

```
spm 1
title Demo
by Your Name
credit Quotes nothing

instrument pluck
  steps 15 13 11 9*2 7*4 / 5*200
  release 2

tune demo chips 1
pattern rise bar w
  C4:e E4 G4 C5 G4 E4 C4:q |
section main 1w tempo 3 loop
  A2 @pluck v14 rise
  C2 echo e @pluck v9 rise+12
```

### The head of the file

- `spm` is the first line, with the version of the format. The compiler refuses a later version than it knows.
- `title` and `by` are the name of the song and who made it. Each `credit` line is one line for the credits of a program. They do not change the data.
- The head lines can be left out.
- After the head come the chords, the instruments and the patterns that every tune can use. Then comes each tune, with its own patterns and sections. The order of the tunes gives them their numbers, from 1.

### Tunes and sections

```
tune title chips 3
section verse 2w tempo 2.25 loop
  B0 echo e. @echo v11 lead
  B1 @violin v14 lead*2 answer+12
```

- `chips 3` plays on nine channels. `chips 2` plays on the last six and leaves chip 0 to the effects. `chips 1` plays on the last three.
- The channels are `A0 B0 C0 A1 B1 C1 A2 B2 C2`: the letter is the channel, and the number is the chip.
- A section has a name and a length. The sections play in order, and the tune goes back to the one with the word `loop`. Each tune has exactly one.
- After `chips 3` can come `pack`, `tuning NAME` or both. `pack` writes runs of events that are there more than once only once, so the data takes less room. The tune sounds the same. It helps most with songs that a converter made. For `tuning` see [Tunings](#tunings).
- Under the `tune` line can be the lines `key D minor` and `job A1 voice`, for an editor. The key is a note and `major` or `minor`. A job is a channel of the tune and `tune`, `voice`, `bass`, `chords`, `drums` or `echo`. The compiler checks them, and they do not change the data.
- `tempo` is the ticks for a row. There are 50 ticks a second. 2 is 125 quarter notes a minute, 2.5 is 100.
- A channel's line has its instrument, its volume `v0` to `v15` (3 dB a step), and its patterns. `+12` or `-3` after a pattern transposes it by semitones, and `*2` plays it twice. The patterns must fill the section. A channel with no line rests.
- `{pad C Am*2 G7}` plays a pattern once for each chord, moved from C to the chord's root, at most 5 semitones down or 6 up: `padM` for a major chord, `padm` for a minor one, `pad7` for a seventh, or `pad` when there is only one.
- `echo e.` before the patterns starts them that much later and cuts off what goes past the end.

### Patterns

```
pattern march bar w
  A4:q D5:e. D5:s D5:h | ~E5:q r:q C5.M:h |
```

- A note is a letter, `#` or `b`, and an octave, from `C1` to `B8`. `A0`, `Bb0` and `B0` work too. A tune that uses one of them goes up to `Ab8`. After `:` comes its length, which stays until another one is written.
- Lengths are `w h q e s` for the whole to the sixteenth, 48 to 3 rows, `T` and `t` for the triplet quarter and eighth, 8 and 4 rows, and any number of rows. A dot makes a length half as long again, `2w` is two, and `h+e` adds.
- `r` is a rest, and `-` holds the last note. `~` before a note slides to it from the last one, without a new start.
- `C5.M` plays the chord `M` on C5, as a fast arpeggio. The note is the lowest one of the chord.
- `@name`, `v12` and `t2.5` change the instrument, the volume and the tempo from the next note. The tempo is for all channels.
- `-.M` goes on with the last note and starts the chord `M`. `-.` goes on without a chord.
- `( ... )*4` repeats.
- A pattern before the first tune belongs to every tune.
- With `bar w`, the compiler checks that each `|` is at the end of a bar.

These words stand before the note, hold or rest where they start:

| Word | What it does |
|---|---|
| `e10,37` | Starts the chip's envelope with shape 10 and period 37, for instruments with `envelope notes`. |
| `e-` | The envelope is off in this channel. |
| `e+3/2`, `e-3` | The period of the chip's envelope moves by 3 every 2nd tick, or every tick. `e+0` stops it. |
| `n6` | Adds 6 to every noise period on the chip from now on. `n0` ends it. |
| `s+5/2`, `s-5` | The period of the note moves by 5 every 2nd tick, or every tick, until the next note starts. More period is a lower pitch. `s+5/0` moves it once. `s0` stops the slide. |
| `g5/2`, `g5` | The next note comes from the pitch of the last one, 5 period units every 2nd tick, or every tick. `g5 D5` starts the instrument again, `g5 ~D5` does not, and `g5 -` takes the note back to its own pitch after a slide. With `!`, as in `g5!`, it leaves out a slide that the last note had. |
| `o12`, `o.3`, `o12.3` | The instrument starts at its tick 12, and the chord at its note 3, both from 0. On a hold they jump there. |
| `x3/2` | The note sounds for 3 ticks and is silent for 2, again and again. `x3/0` cuts it after 3. A slide or a glide ends `x`, and `x` ends a slide. |

During a glide with `g` the chord plays from the old note, so the compiler checks that note too.

### Instruments and chords

```
chord M 0 4 7
instrument violin
  steps 10 12 13*2 14*8 / 13*200
  release 3
  vibrato 10 7
```

- `steps` is the volume, tick by tick. `*8` holds a step for 8 ticks. After the last step the sound goes back to the one after `/`, or stays on the last one.
- A step can have `+12` or `-2` for a pitch in semitones from the note, `n6` for noise with period 6, `x` for no tone, and `e` for the chip's envelope in place of the volume. They come in that order: `15+12n6`, `14n7x`.
- More parts of a step, in the order `15>+12s-3n6xeP+2*8`: `<` and `>` after the volume make the sound one level louder or quieter in every tick, and it stays. `p+5` adds 5 to the period for this step. `s+5` adds 5 in every tick, and it stays. `n+2` is noise with a period that goes up by 2 in every tick. `P+5` and `S+5` are `p` and `s` for the period of the chip's envelope. A step cannot have both noise and `P` or `S`. What stays goes back to 0 when a note starts.
- `release` is the ticks for each volume step after a rest. 0 stops at once.
- `vibrato` has a delay in ticks, and a depth: the pitch moves by twice the period divided by 2 to that power, so a bigger number is a smaller vibrato.
- `chord` is the ticks for each note of a chord, 1 when it is not there.
- `detune` is added to the period.
- `envelope` has the shape and period of the chip's envelope. Each chip has one envelope and one noise period for its three channels.
- `buzz 12` makes the envelope follow the note, for steps with `e`. The number is the shape: 8, 10, 12 or 14. `buzz 10 1:2` sounds an octave under the note and `buzz 10 2:1` an octave above it.
- `envelope notes` takes the envelope from the words `e10,37` and `e-` in the pattern. While it is off, a step with `e` plays its own volume.
- `scale` makes the volume of the channel a fraction: `v5` is a third of the step's volume. Without it each number less is 3 dB less.
- A chord with a `/`, as in `chord run 0 4 7 / 12 7`, goes back to the note after it.

### Tunings

```
tuning old
  3832 3600 3424 3200 3032 2856 2696 2544 2400 2272 2136 2016
  ...
tune title chips 2 tuning old
```

A tuning has 96 periods, 1 to 4095, for `C1` to `B8`. `tuning old from A0` starts at another note. A tune without a tuning plays in equal temperament with A4 at 440 Hz. Each tuning that a song uses takes 192 bytes.

## The data

A program compiles its songs with the `sp.py` of the framework version that it uses.

All numbers of two bytes have the low byte first, and every offset is from the start of the file.

| At | What |
|---|---|
| 0 | offset of the list of offsets of the instruments |
| 2 | offset of the list of offsets of the chords |
| 4 | offset of each tune, in the order of the song |

- An instrument has 8 bytes: release, vibrato delay, vibrato depth, chord ticks, detune, envelope shape, envelope period. Then come its steps, 4 bytes each: ticks, level, pitch, noise period. The level has the volume in bits 0 to 3, bit 4 for no tone, bit 5 for noise and bit 6 for the envelope. A step with 0 ticks ends the list, and its second byte is how many bytes to go back. When that is 0, the number is in the two bytes after it.
- Bits 4 to 7 of the envelope shape are flags: 0x10 for `scale`, 0x20 for `buzz`, 0x40 for `envelope notes`, and 0x80 when the steps have offsets. With `buzz`, the two bytes of the period are a multiplier from 128 to 255 and a shift: the envelope's period is the tone's, times the multiplier, shifted right by 8 and by the shift.
- Bit 7 of the level is a long step, with two more bytes: the offset of the period in bits 0 to 11, and 0x1000 when it stays, 0x2000 when the noise or envelope offset stays, 0x4000 for `<` and 0x8000 for `>`. The noise byte is the offset of the envelope's period in a step with no noise.
- A chord has its number of notes, then the semitones of each. With bit 7 of the number set, one more byte has the note to go back to, from 0.
- A tune has the number of chips, then the offset of the events of each channel, A0 first. With bit 7 of the number set, one more offset has the 96 periods of its tuning. The notes in its events count from the first note of the tuning.

| Event | Bytes after it | What |
|---|---|---|
| 0 to 95 | | a note, 0 is C1 |
| 96 | | a rest |
| 97 | | the note goes on |
| 98 | | the next note slides on from the last one |
| 99 | 1 | instrument |
| 100 | 1 | volume, as steps down from full |
| 101 | 1 | chord, 0 for none, 1 for the first |
| 102 | 3 | play the pattern at this offset, transposed by the third byte |
| 103 | | the end of a pattern |
| 104 | 2 | go on at this offset |
| 105 | 2 | tempo, ticks for a row times 256 |
| 106 | 3 | the envelope: shape, period |
| 107 | | the envelope is off in this channel |
| 108 | 3 | slide of the envelope's period: step, ticks |
| 109 | 1 | number added to the noise periods of the chip |
| 110 | 3 | slide of the note: step, ticks. 0, 0 stops it |
| 111 | 3 | glide: speed, ticks. Bit 15 of the speed is the `!` |
| 112 | 2 | tick of the instrument and note of the chord to start at, 255 for none |
| 113 | 2 | ticks that the note sounds, ticks that it is silent |
| 114 | 1 | chord, as 101, from its first note |
| 115 | 2 | go on at this offset, up to 116 |
| 116 | | go on after the 115 |
| 117 | 1 | tempo in whole ticks |
| 128 to 255 | | the length of the notes, rests and holds after it, 1 to 128 rows |
