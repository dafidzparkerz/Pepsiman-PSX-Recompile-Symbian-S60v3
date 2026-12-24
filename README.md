# Pepsiman: static recompilation for Symbian S60v3 and Nokia E6

Pepsiman (PlayStation, Japan 1999) running **natively on Symbian S60 3rd Edition phones**. This is not an emulator, and there is no decompilation of this game either: a tool translates the game's MIPS program into C on your computer, the C is compiled for the phone's ARM11 processor, and the PlayStation's graphics, geometry, sound, film, disc and memory card parts are replaced by code written for the phone.

| Build | Phone | Screen |
|---|---|---|
| `Pepsiman_S60v3.sisx` | Nokia E72, E63 and other S60 3rd Edition phones | 320x240 |
| `Pepsiman_E6_640x480.sisx` | Nokia E6 (Symbian^3) | 320x240 picture, enlarged to the full 640x480 screen by the graphics chip; touch launcher |

**No game data is included**, no translated game code and no ready-made .sisx. You need your own disc: Japanese version, SLPS-01762, as 8 `.bin` tracks of 2352 byte sectors.

## Features
- Software renderer in whole-number and ARM assembler code: no graphics chip or float unit needed
- All films, music from the disc's audio tracks, sound effects
- Save states, 3 slots, and the game's own LOAD / SAVE
- 3D resolution 320x240, 256x192, 192x144 or 160x120: only the world gets smaller, figures and text stay sharp
- Frame Skip: when the phone is late, pictures are left out and the game keeps its speed
- Launcher: 3D resolution, frame skip, dithering, volume, FPS display, key settings

## State
Version 1.0. Runs stably on the phones it was tried on (Nokia E72 and E63). The E63 has a slower processor (369 MHz): use 192x144 there, with Frame Skip AUTO. The E6 build has not been tried on a phone yet.

On a PC, stage 1 was run to its end and stage 2 to its second scene. Later stages are translated but not tested.

## Install
1. Make the folder `Data\pepsiman` on the memory card (`E:\Data\pepsiman`) and copy the 8 `.bin` tracks into it. Names such as `Pepsiman (Japan) (Track 1).bin` are fine; the `.cue` is not needed. Track 1 is the game, the others are music
2. Install the .sisx that fits the phone
3. Open "Pepsiman" and choose PLAY GAME

A save state only fits the program version that made it. Saves from the game's own menu lie in `Data\pepsiman\card` and stay valid. If something goes wrong, `log.txt` and `crash.txt` in `Data\pepsiman` tell where.

## Keys (all can be changed in the launcher)
| Key | Action |
|---|---|
| D-pad | direction, menus |
| OK, D or 7 | choose (Circle) |
| S or 5 | jump (X) |
| A or 0 | slide (Square) |
| E or 9 | Triangle |
| Left soft key, P or Enter | pause (Start) |
| Right soft key or C | Select |
| R / T / W / Q | R1 / R2 / L1 / L2 |
| Space, # or F | save / load state |
| Call or H | FPS display |
| Volume keys | volume |
| Backspace | leave the game |

On the E6, F or # opens the save states, and Backspace twice within two seconds leaves the game.

## Build
1. `tools/prepare.sh <folder with the .bin tracks>` takes the game's files from your disc and translates the program into `build/gen`
2. `bash pc/mk.sh` builds the PC test program, `bash pc/run.sh art pc/art.txt` takes three pictures of the title sequence with it, and `python3 tools/art.py` makes the icon and launcher pictures from them (they are the game's art: do not publish them)
3. Put `SIGNKEY=<path of your .cer/.key without extension>` in `local.env`
4. `./build_symbian.sh` makes `dist/Pepsiman_S60v3.sisx`, `./build_symbian.sh e6` makes `dist/Pepsiman_E6_640x480.sisx`

Tools: Linux, GnuPoc with GCCE and the S60 3.2 SDK (`~/symbian/env.sh` sets the paths, or `SYMBIAN_ENV` in `local.env`), clang of the Android NDK in `~/Android/Sdk/ndk`, Python 3 with Pillow, and the Unicorn library for the emulator in `pc/run.c` (its path is in `pc/arm.sh`).

## How it fits together
| Path | Contents |
|---|---|
| `tools/rec.py` | the translator: MIPS program and its 23 overlays to C |
| `tools/funcs.txt`, `tools/hot.txt` | the program's functions; those a phone's profile found busy |
| `src/rec.h` | registers and memory of the translated code |
| `src/rt.c` | the console around it: clock, disc, pads, memory card, frame skip. `H(name)` or `HA(address)` stands in for a function, `HW(address)` wraps one |
| `src/gpu.c` | graphics: display lists, triangles, hidden surfaces, low-resolution 3D |
| `src/gte.c` | geometry unit, and native versions of the five busiest polygon routines |
| `src/spu.c` | sound: voices, echo, music |
| `src/film.c` | films |
| `src/state.c`, `src/popup.c` | save states and their window |
| `src/show.c` | picture to the screen |
| `symbian/src/main.cpp` | launcher, screen, sound output, keys, log |
| `symbian/src/e6gl.h` | Nokia E6: the graphics chip enlarges the picture |
| `pc/` | test program for Linux and an ARM11 emulator with a time estimate |

Tests: `pc/run.sh NAME SCRIPT` plays a key script and collects pictures; `CHECKW=9` compares the native polygon routines with the translated ones byte for byte. `pc/arn.sh NAME SCRIPT BLANK PICTURES` runs the phone's code in the emulator and tells the cost of each function. A file `prof.on` in `Data\pepsiman` switches on a profiler that writes `prof.bin`; `tools/prof2.py prof.bin <symbols>` shows where the time went.

## License
GPL-3.0, see `LICENSE`; other people's parts are listed in `THIRD_PARTY_NOTICES.md`. Pepsiman belongs to its owners; this is an unofficial project without any game files.
