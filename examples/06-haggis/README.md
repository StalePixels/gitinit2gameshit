# haggis

A small isometric game for the framework. You are a piper in a glen, and it is full of wild haggis. Hold fire to play the pipes, and the haggis near you follow the noise. Lead them all into the pen before the time is over. Then it rains.

The tutorial [docs/tutorials/06-haggis.md](../../docs/tutorials/06-haggis.md) makes the game from an empty folder and explains the code.

![The piper, his haggis and Nessie in the glen](screenshot-display.png)

![The title, in the rain](screenshot-title-display.png)

![Nessie has the piper's tammy](screenshot-tammy-display.png)

## The rules

- The legs of a wild haggis are shorter on one side, as everybody knows. So it can turn one way only.
- Haggis follow the pipes. You walk slowly while you play.
- Nessie comes up in the loch now and then. She takes a haggis that is at the water's edge, and another one comes out of the heather later. She also takes your tammy. She does not like the pipes, and goes down when you play near her.
- Nobody can play in a cloud of midges.
- A full pen is the end of a round. In the next one, the haggis are faster and the time is shorter.
- The score is in haggis. The best score stays until the program ends.
- The telephone box has no purpose.

## Controls

| Input | Action |
|---|---|
| `Q` `A` `O` `P`, the cursor keys, or a joystick | Walk up, down, left and right on the screen |
| `SPACE`, `0` or fire, held | Play the pipes |

A joystick works when NextZXOS has it as Kempston 1 or MD 1, or as a cursor joystick.

## What it shows

- [iso3d](../../docs/iso3d.md): a fixed scene with blocks at different heights, and movers that go in front of them and behind them.
- A map that you edit in [Tiled](https://www.mapeditor.org) or as text: `art/map/glen.tmx`. Every block, every starting place and the speeds of the characters are in it or in its project. To change the glen, edit the map and run `make`.
- Rules that run 15 times a second, while every frame has a new picture ([clock](../../docs/clock.md)).
- Small effects: music notes that leave the pipes on the beat of the tune.
- One set of pixels with more than one set of colours, for the notes and for the piper without his tammy.
- A panel and big letters on the tilemap, and rain on the ULA screen, which costs two register writes in a frame.
- A tune and sound effects at the same time ([tracker](../../docs/tracker.md)).

## The tune

The pipes play the first part of *Scotland the Brave*, over three drones. It is a traditional march, and nobody knows who made it. Keith Norman MacDonald printed it in the *Gesto Collection of Highland Music* in 1895, so it is out of copyright. The arrangement in `music/pipes.spm` is part of this example.

## Files

| Files | |
|---|---|
| `art/draw.py` | Draws every picture. Run it after you change it: `python3 art/draw.py` |
| `art/map/` | The Tiled project, the map and its tiles |
| `music/pipes.spm` | The tune |
| `src/main.c` | The start, the interrupt and the main loop |
| `src/iso/` | The view: the pictures, the scene and the turn of the main loop |
| `src/game/` | The rules, one file for each character, and the panel |
| `src/music/effects.c` | The sound effects |

## Build

You need Docker with the image `z88dk/z88dk:latest`, GNU make and Python 3.9 or later.

```
cd examples/06-haggis
make
```

This writes `build/debug/haggis.nex`. The framework is two folders up (`SP_LIB` in `banks.mk`), so the folder works as it is in a clone of the framework. [../../docs/getting-started.md](../../docs/getting-started.md) describes the build and the layout.

For a [desktop build](../../docs/desktop.md), run `make` first, then `python3 ../../tools/sp.py desktop build --include build/map`.

## Put it on an SD card

Copy `build/debug/haggis.nex` to the SD card of the Next, and open it in the NextZXOS browser.

Do not copy files into an SD card image while an emulator has it open.
