# Mortal Kombat 3 for the 3DO

A port of MK3 to the 3DO, made from the Win95 source, with music and pictures from the PlayStation disc and the soundtrack files.
It runs from one CD-R on a real console (tested on a Panasonic FZ-1) and in emulators.

**Version 1.0b**, the initial beta.

## Version 1.1b
- Winning streaks: matches won in a row, against the computer or a player. A streak that reaches the top ten asks for initials.
- The settings and the ten longest streaks are saved in the console's own memory (`MK3` and `MK3WINS`).

## Version 1.2b
- Sindel finisher colors
- Pit pillars over-clipped
- Shao Kahn's taunts on round start
- Centered endings

## Version 1.2.1b
- Centered some attract mode story text.

## What is in it

- All 15 fighters, with Smoke in the middle of the select screen, and their finishers. Motaro, Shao Kahn and Noob Saibot belong to the computer.
- 14 arenas, with the knock-throughs and the stage fatalities.
- One player: the three towers, the bosses, kredits and continues, every fighter's ending, the credits.
- Two players: join in at any select screen, pick the arena, the versus screen with all 29 kombat kodes, and the hidden game.
- Title page and attract pages, options, a button setup for each player, a pause menu, and a save file for the settings.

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

You need Python 3, the 3DO SDK and ARM compiler (the `sdk` and `sdt` folders of the lab) and `3dt` from the 3do-devkit.
From this folder, on one line:

```
python tools/build_disc.py --sdk ..\lab\sdk --compiler ..\lab\sdt --tool ..\3do-devkit\bin\tools\win\3dt.exe --output ..\build
```

That builds the select screen, every arena and the ISO: `build\mk3.iso`. A log for each part is next to it (`GRAVE.build` and so on).

- `--keep` uses the parts that are already built, `--only GRAVE PIT` puts just those arenas on the disc.
- The arenas' own options are at the top of `tools/build_disc.py`; all options are in `python tools/build_windows.py --help`.
- The *_assets folders are in the repository, so the converters (tools/make_*.py) only have to run when art or sound changes.
  They need NumPy and Pillow (a few also SciPy or OpenCV) and the original source and discs, whose paths have to be set in them.

**Line endings:** the source has both Windows and Unix ones. Keep `* -text` in `.gitattributes`, or Git may change them.

## Testing

- Emulator settings: 12.5 MHz, CEL engine 1x, 2 MB + 1 MB. The second controller has to be switched on for two players.
- A real console is slower than the emulator with pictures that reach past the edge of the screen: it reads the pixels that aren't shown too.
- A fight program has to stay under 622,464 bytes in memory, the select program under 557,056.
