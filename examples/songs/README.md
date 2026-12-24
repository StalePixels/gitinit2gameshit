# Example songs

Songs for the three AY chips, as `.spm` source. The framework's `tracker` folder plays them ([docs/tracker.md](../../docs/tracker.md)). Open them in the [web tracker](https://www.stalepixels.com/dev/gi2gh/tracker/) to hear them and to change them.

| Song | Chips | What it shows |
|---|---|---|
| [ode_to_joy.spm](ode_to_joy.spm) | 3 | A short song with a melody, a second voice, chords, bass and drums. A good one to change first. |
| [gymnopedie.spm](gymnopedie.spm) | 3 | A slow, quiet piece, with chords of three real notes |
| [the_entertainer.spm](the_entertainer.spm) | 2 | A piano with three channels for each hand. The first chip is free for a game's sound effects. |
| [toccata.spm](toccata.spm) | 3 | An organ and drums on all nine channels |
| [turkish_march.spm](turkish_march.spm) | 3 | Sections that share their patterns, and chord patterns written once and moved to each chord |

The comments at the top of each song say what each channel plays. Compile one from this folder with:

```sh
../../tools/sp.py trk compile ode_to_joy.spm --out tunes.bin
```

## Licence and credits

The songs have the framework's licence, MIT: see [LICENSE](../../LICENSE).

The arrangements are by Stale Pixels. They quote works by Ludwig van Beethoven, Erik Satie, Scott Joplin, Johann Sebastian Bach and Wolfgang Amadeus Mozart, which are out of copyright. The `credit` line in each song names its work. A program that plays one shows that line in its credits.
