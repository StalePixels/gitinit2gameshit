# clock

The frame interrupt as a clock, and rules that run at their own rate while the picture moves in every frame. The same program runs at nearly the same speed at 50 and 60 Hz.

```c
#include "clock/clock.h"
```

Compile with `-I` pointing at this repo's `src/` folder.

Hardware: the ULA frame interrupt in hardware IM2 mode, through [irq](irq.md).

MMU slots: no function here changes an MMU slot.

## Time

Time is in units of 1/300 s. A frame is 6 units at 50 Hz and 5 at 60 Hz, so both are whole numbers and no fraction is lost. Some lengths:

| Length | Units |
|---|---|
| A frame at 50 Hz | 6 |
| A frame at 60 Hz | 5 |
| 25 times a second | 12 |
| A second | 300 |

These are the nominal rates. The real ones depend on the display timing: with 128K timing they are 49.4 and 58.2 Hz. So the clock runs up to a few percent slow, and is for the speed of a game, not for the time of day.

`sp_clock_start` reads the display rate once. The user can change it while the program runs, and the program then has the old rate until it calls `sp_clock_start` again.

## The main loop

A pass is one run of the program's rules. `sp_pass_step` says how many passes are due, and `sp_pass_part` how far the picture is from the last pass to the next:

```c
static sp_pass_t pass;
uint8_t n;

sp_clock_start(0);
sp_pass_start(&pass, 12);                   /* 25 passes a second */
for (;;) {
    for (n = sp_pass_step(&pass, sp_clock_wait()); n; --n)
        rules();
    picture(sp_pass_part(&pass));
}
```

`rules` keeps the last place of each thing as well as the new one. `picture` draws a thing between the two:

```c
x = old_x + ((int16_t)(new_x - old_x) * part >> 8);
```

`part` is 0 at the pass, so the picture is one pass behind the rules. When every frame has one pass, `part` is always 0: a program that wants no delay then draws `new_x`.

When the program is late, `sp_clock_wait` returns more than 1 and the loop runs the passes that it missed, so the game keeps its speed and drops pictures. If `rules` alone takes longer than a pass, each turn of the loop has more passes than the one before. Such a program needs a limit on `n`.

After work that takes long, such as a load, throw away the time that has gone: call `sp_clock_wait` once and do not use its result.

## With a handler of its own

A program that does more in the interrupt gives its handler to `sp_clock_start` and calls `sp_clock_frame` from it:

```c
void frame(void)
{
    sp_clock_frame();
    sp_trk_frame();
}

sp_clock_start(frame);
```

The handler and all that it calls must be in main memory, and it must not enable interrupts ([irq.md](irq.md)). For a line or CTC interrupt, call `sp_irq_vector_set` after `sp_clock_start`.

## Rules for the caller

- `sp_clock_state.c` and `sp_clock_frame.c` link in main memory, because the interrupt uses them while any bank is mapped. The other files can be in a bank.
- `sp_clock_start` uses a vector table of its own. Do not call `sp_irq_im2_on` as well: it would replace the handler.
- In a dot command, put the interrupts back before the program returns. Read I and NextRegs 0xC0, 0xC4, 0xC5 and 0xC6 before `sp_clock_start`; at the end, with interrupts off, write them back, set IM 1, and enable interrupts.
- NextZXOS file calls need nothing from this folder. The frames that pass while interrupts are off are not counted.

Macros and types:

- `SP_CLOCK_SECOND` (300), `SP_CLOCK_UNITS_50` (6), `SP_CLOCK_UNITS_60` (5): units in a second and in a frame.
- `sp_pass_t`:

```c
typedef struct {
    uint16_t length;    /* from one pass to the next, in units of 1/300 s */
    uint16_t at;        /* since the last pass */
} sp_pass_t;
```

## sp_clock_state

```c
extern volatile uint8_t sp_clock_frames;
extern volatile uint8_t sp_clock_ticks;
extern uint8_t sp_clock_units;
extern uint8_t sp_clock_part;
extern uint8_t sp_clock_seen;
extern uint8_t sp_clock_table[63];
```

What the interrupt and the program share, in `sp_clock_state.c`. It holds no code.

The program reads these:

- `sp_clock_frames`: frames of the display. It wraps from 255 to 0.
- `sp_clock_ticks`: fiftieths of a second, at 50 and 60 Hz. At 60 Hz it stands still in one frame of six. It wraps from 255 to 0. For a time, keep an old value and subtract: `(uint8_t)(sp_clock_ticks - then) >= 25` is half a second, for times up to 255.
- `sp_clock_units`: the units in a frame, 6 at 50 Hz and 5 at 60 Hz.

These are for the functions of this folder:

- `sp_clock_part`: the units of the tick that has begun.
- `sp_clock_seen`: `sp_clock_frames` at the last `sp_clock_wait`.
- `sp_clock_table`: room for the 32-byte vector table at an address with its low 5 bits 0.

**Links in** main memory.

**Changes** nothing.

**Calls** none.

**Since** `0.5.0`

## sp_clock_start

```c
void sp_clock_start(sp_irq_handler_t handler);
```

Sets the counts to 0, reads the display rate into `sp_clock_units`, and starts hardware IM2 mode with `sp_irq_im2_on`. Interrupts are on afterwards, and the ULA frame interrupt is the only one enabled. It can be called again.

**Arguments**

- `handler`: the program's C handler, which calls `sp_clock_frame` once in each frame. 0 for none: `sp_clock_frame` is then the handler.

**Returns** nothing.

**Changes** what `sp_irq_im2_on` changes: the I register, IM 2, interrupts on, NextReg 0xC0, 0xC4, 0xC5, 0xC6, the status in 0xC8 to 0xCA, and the NextReg selected at port 0x243B.

**Calls** `sp_irq_im2_on`, `sp_video_is_60hz`, `sp_clock_frame`, `sp_clock_state`.

**Since** `0.5.0`

## sp_clock_frame

```c
void sp_clock_frame(void);
```

Counts one frame in `sp_clock_frames`, and its time in `sp_clock_ticks`. Call it from the frame interrupt handler, once in each frame, and from nowhere else. With `sp_clock_start(0)` it is the handler.

**Links in** main memory.

**Arguments** none.

**Returns** nothing.

**Changes** `sp_clock_frames`, `sp_clock_ticks` and `sp_clock_part`.

**Calls** `sp_clock_state`.

**Since** `0.5.0`

## sp_clock_wait

```c
uint8_t sp_clock_wait(void);
```

Waits until a frame has begun since the last call. When one has begun already, it returns at once, so a late program does not wait for another. It polls `sp_clock_frames` and does not use `halt`, so a frame that comes at any moment is counted. The first call after `sp_clock_start` waits for the first frame.

It never returns when interrupts are off, or when the handler does not call `sp_clock_frame`.

**Arguments** none.

**Returns** the frames that have begun since the last call: 1 when the program is on time, 2 or more when it is late.

The count is modulo 256. A program that is 257 frames late gets 1, and one that is 256 frames late waits for the next frame and gets 1. 256 frames are 5.1 s at 50 Hz and 4.3 s at 60 Hz.

**Changes** `sp_clock_seen`.

**Calls** `sp_clock_state`.

**Since** `0.5.0`

## sp_pass_start

```c
void sp_pass_start(sp_pass_t *p, uint16_t length);
```

Sets the length of a pass and starts its time at 0. The first pass is due `length` units later. A program can have more than one `sp_pass_t`, each with its own length.

**Arguments**

- `p`: caller state.
- `length`: units of 1/300 s from one pass to the next, 6 to 65535. Not checked. With 0, `sp_pass_step` never returns. With 1 to 5, a result of `sp_pass_step` can go past 255 and wrap.

**Returns** nothing.

**Changes** nothing outside `p`.

**Calls** none.

**Since** `0.5.0`

## sp_pass_step

```c
uint8_t sp_pass_step(sp_pass_t *p, uint8_t frames);
```

Moves the time on by `frames` frames of `sp_clock_units` units, and counts the passes that are due. The time left over stays in `p->at`, so no time is lost.

A program can write `p->length` to change the rate. The next `sp_pass_step` uses it, with the time that has gone since the last pass.

**Arguments**

- `p`: set by `sp_pass_start`.
- `frames`: 0 to 255, the result of `sp_clock_wait`.

**Returns** how many passes are due now. 0 when the next one is still to come.

**Changes** nothing outside `p`.

**Calls** `sp_clock_state`.

**Since** `0.5.0`

## sp_pass_part

```c
uint8_t sp_pass_part(const sp_pass_t *p) __preserves_regs(iyl,iyh) __z88dk_fastcall;
```

Says how far the time is from the last pass to the next.

**Arguments**

- `p`: after `sp_pass_step`.

**Returns** `p->at * 256 / p->length`, rounded down: 0 at the pass, 128 half way, at most 255. It is 255 when `p->at` is not below `p->length`, which is so only after the program has made the length shorter.

**Changes** nothing.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_pass_part.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.5.0`
