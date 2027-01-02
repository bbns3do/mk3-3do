# Mortal Kombat 3 for the 3DO

A port of MK3 to the 3DO, made from the Win95 source, with music and art from the PlayStation disc.
It runs from CD-R, tested on a Panasonic FZ-1 and in emulators.

## Version 1.1b
- Winning streaks: matches won in a row, against the computer or a player. A streak that reaches the top ten asks for initials.
- The settings and the ten longest streaks are saved in the console's own memory (`MK3` and `MK3WINS`).

## Version 1.2b
- Sindel finisher colors
- Pit pillars over-clipped
- Shao Kahn's taunts on round start
- Centered endings

## Version 1.2.1b
- Centered some attract mode story text

## Version 1.3b
- P2 join mid-fight with message and sound
- One-button finishers for P2
- Crash sound in knock-throughs and Belltower
- Character select timer reset on input

## Changes and limitations

- Graphics and audio had to be cut in areas to fit in memory and for performance.
- Typical performance is 50-60fps. Disabling screen shake and blood helps.
- All finishers and stage fatalities have to load on demand due to memory limits.
- 3 difficulty levels.
- Boss difficulty now follows ladder difficulty.
- Shang Tsung can only morph into opponent.
- Cut demo fights in attract mode.
- Smoke is there by default.
- Cut ps1/win95 start screen.

## One button finishers (enabled in pause menu)

| Action | 3DO Button | Finisher |
|---|---|---|
| High punch | A | Fatality 1 |
| Low punch | B | Fatality 2 |
| High kick | C | Stage fatality |
| Low kick | R | Mercy, then animality |
| Run | X | Friendship |

## How it is put together

A set of programs that take turns:

| Program | What it does | Source |
|---|---|---|
| LaunchMe | the launcher: starts the others and keeps the settings and the ladder | launch/launch201.c |
| MK3TIT | title, attract pages, start screen, options | launch/title247.c |
| MK3SEL | select screen | src/mksel.c and rt/, built with --selprog |
| MK3LAD | the ladder | launch/ladder241.c |
| MK3VS | versus screen and kodes | launch/versus252.c |
| MK3FIG0 ... | the fights: in each arena's folder, one for every few pairs of fighters | src/, rt/, data/ |
| MK3PAUSE | the pause menu, loaded only while it is up | launch/pause248.c |
| MK3END | story, cast, credits | launch/end246.c |
| MK3HID | the hidden game | launch/hidden252.c |

| Folder | What is in it |
|---|---|
| src | the game's own C code, changed where the 3DO needs it |
| rt | the 3DO side: drawing, sound, memory, files |
| data | the game's assembly tables, converted |
| launch | the launcher and the programs around the fights |
| tools | the build scripts, and the converters that make the *_assets folders |
| *_assets | converted pictures and sound, ready for the build |
| *_reference | what the converters read |

## Building the disc

### On Linux

You need Python 3 and the 3do-devkit. The ARM compiler is 32-bit, so a 64-bit system also needs the 32-bit C library (Debian/Ubuntu: `sudo apt install python3 libc6-i386`).

The build script looks for the tools by their Windows names, so link the Linux ones under those names. Put `3do-devkit-master` next to this folder and run this once, from this folder:

```
mkdir -p ../lab/sdk/bin/tools/win ../lab/sdt
D=$(realpath ../3do-devkit-master)
ln -s $D/include $D/lib ../lab/sdk/
for t in armcc armasm armlink; do ln -s $D/bin/compiler/linux/$t ../lab/sdt/$t.exe; done
for t in modbin 3dt; do ln -s $D/bin/tools/linux/$t ../lab/sdk/bin/tools/win/$t.exe; done
```

Then build:

```
python3 tools/build_disc.py --sdk ../lab/sdk --compiler ../lab/sdt --tool ../3do-devkit-master/bin/tools/linux/3dt --output ../build
```

The disc is `../build/mk3.iso`. A full build needs about 4 GB of free space. Add `--only GRAVE` for a quick test with one arena.

### On Windows

You need Python 3 and the 3do-devkit. Put `3do-devkit-master` next to this folder. From this folder, on one line:

```
python tools\build_disc.py --sdk ..\3do-devkit-master --compiler ..\3do-devkit-master\bin\compiler\win --tool ..\3do-devkit-master\bin\tools\win\3dt.exe --output ..\build
```

That builds the select screen, every arena and the ISO: `build\mk3.iso`. A log for each part is next to it (`GRAVE.build` and so on).

- `--keep` uses the parts that are already built, `--only GRAVE PIT` puts just those arenas on the disc.
- The arenas' own options are at the top of `tools/build_disc.py`; all options are in `python tools/build_windows.py --help`.
- The *_assets folders are in the repository, so the converters (tools/make_*.py) only have to run when art or sound changes.
  They need NumPy and Pillow (a few also SciPy or OpenCV) and the original source and discs, whose paths have to be set in them.

## Testing

- Emulator settings: 12.5 MHz, CEL engine 1x, 2 MB + 1 MB. The second controller has to be switched on for two players.
- A real console is slower than the emulator with pictures that reach past the edge of the screen: it reads the pixels that aren't shown too.
- A fight program has to stay under 622,464 bytes in memory, the select program under 557,056.
