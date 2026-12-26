# Chip's Challenge: project documentation

Version 4.2.3. C (gnu11), plus Python 3 and Bash for testing and packaging. Platforms: macOS (10.13+ Intel, 11+ Apple Silicon),
Linux x86-64 / Steam Deck, Windows 10 (1903+) x86-64. Dependencies: SDL2, OpenGL 3.3 (optional).

**Contents:** [1 Summary](#1-summary) · [2 Principles](#2-principles) · [3 Features](#3-features) ·
[4 Building and starting](#4-building-and-starting) · [5 Architecture](#5-architecture) ·
[6 Memory and formats](#6-memory-and-formats) · [7 Extending](#7-extending) · [8 Testing](#8-testing) ·
[9 Packages](#9-packages) · [10 Pitfalls](#10-pitfalls) · [11 Open](#11-open)

## 1 Summary

- The whole game exists as readable C: no translated machine code, no CPU, no emulation.
- Levels, graphics, music, English texts and tables come from the user's ROM at run time.
- `make verify` plays the original and the reimplementation with the same input and compares every picture.
  Result: 149 levels, 100314 pictures, 0 levels with a deviation.
- The 3D view only reads the game state. Rules and presentation are separate.

## 2 Principles

| Principle | Meaning |
|---|---|
| No emulation | The shipped program has no CPU core. The translation of the original exists only while testing, in `build/`. |
| ROM stays outside | No ROM, no pictures made from it and no saved games in source code or packages. |
| "Pixels in 3D" | Close to the original: figures and tiles are made from the original pixels, in the original colours. |
| Larger playfield | About 15 × 13 tiles instead of 9 × 9. |
| Saved games instead of codes | Level selection and save slots; codes only as an extra. |

## 3 Features

### Controls (defaults)

| Action | Keyboard | Gamepad |
|---|---|---|
| Walk | Arrows, WASD | D-pad, left stick |
| A | Space, X | A |
| B | Y, Z, C | B |
| Pause | Enter, P | Start |
| Restart level (hold) | R, 1 | X |
| Rewind (hold) | Backspace, Q | L1, L2 |
| Level map | M | R1 |
| Music on/off | 2 | right stick pressed |
| 3D / original graphics | Tab | Y |
| Menu | Esc (Mac also Cmd+comma) | Back |
| Full screen | F11 (Mac Cmd+F) | via the menu |

Pause + restart leads to the title, pause + music turns the picture (original graphics only).

### Beyond the original

- **Rewind:** up to 6000 game steps (about 5 minutes) or to the start of the level, even after an accident.
- **Level map:** the whole level at a glance; the game stands still meanwhile.
- **Saved games:** automatic (new level, about every 20 seconds, on quitting) and three slots.
- **Level selection:** 144 levels with name and best remaining time, open up to the highest one reached.
- **Languages:** German, English, French, Spanish, Italian for menus and short messages. Default "Automatic": main language of
  the system, otherwise English. Story, hints and level names stay in English, from the ROM.
- **Effects:** level build-up, splashes, sparks, glow, vibration.
- **Steam:** artwork made from the user's ROM and `--steam` in the AppImage, which adds the game to the library.

### Deliberate deviations from the original

- More tiles are visible, so enemies are seen earlier.
- The original can freeze when a dead creature is no longer on the map. Here it is removed (`remove_object`).
- The console stutters briefly when a lot is moving; the reimplementation keeps its pace. Intro and ending are slowed to the
  console's average pace.
- The console's start-up code and cartridge check are replaced by a checksum; the automatic power-off is gone.
- The start menu, level selection and saved games replace entering codes; the story appears on "New game".
- A menu item leads back from the Mandelbrot explorer (code `MAND`).

## 4 Building and starting

```sh
# macOS:  brew install sdl2
# Linux:  C compiler and SDL2 development package
make
./chips /path/to/chips.lnx
```

**Matching ROM:** Chip's Challenge (USA, Europe), 131136 bytes with `LYNX` header (64 bytes) or 131072 bytes without.
CRC32 of the data without header: `6A5F53ED`. Other versions are rejected.

**Search order:** argument, `game.lnx` next to the program, next to the AppImage, next to `Chips.app`, `game.lnx` in the user folder (only without
an argument). Otherwise the window asks for the file and remembers it. This does not exist with `--no-gl`.

| Option | Effect |
|---|---|
| `--classic` | start in original graphics |
| `--fullscreen` | start in full screen |
| `--no-gl` | without OpenGL, and so without 3D, menu, map and saved games |
| `--bilder FOLDER` | create the Steam artwork and quit |
| `--steam` | only as the first argument of the AppImage: add the game to Steam |
| `--frames N` | quit after N frames, unthrottled (self-test) |

**User folder** (`SDL_GetPrefPath("chips-decomp","chips")`): macOS `~/Library/Application Support/chips-decomp/chips/`,
Linux `~/.local/share/chips-decomp/chips/` (or under `$XDG_DATA_HOME`),
Windows `%APPDATA%\chips-decomp\chips\`.
If `RECOMPLAUNCHER_DATA` is set, that folder is used instead (`data_dir()` in `saves.c`).

**RecompLauncher:** `recomplauncher.json` describes the ROM input, the start and the saved files; the packaging scripts copy it into every
package. With `RECOMPLAUNCHER_MODE=bigpicture` the game starts in full screen for this start only, without changing the setting.
`AppRun` is the last entry of `start.program`: the launcher starts the unpacked AppImage, and its website looks for the listed
names inside the image. Without the entry its check reports the Linux package as faulty (seen with another project, which passed with it).

## 5 Architecture

```
ROM ──► src/game/   rules, menus, text, sound driver; state in ram[65536]
             │ plat.h (the only interface to the outside)
             ▼
        src/host/   sprites, sound generation, window, input, saving, rewind, languages
             │ toy.h, options.h
             ▼
        src/toy/    3D view (only reads ram), settings and menu
```

### Game: `src/game/`

| File | Task |
|---|---|
| `logic.c` | movement, creatures, tiles, clock, random numbers, passwords |
| `render.c` | level in original graphics, tile animation, frame flip |
| `text.c` | font, digits, side bar, score summary |
| `menu.c` | main loop (`game_main`, `play_level`), story, codes, messages |
| `intro.c` | intro and ending |
| `sound.c` | music and sound driver |
| `unpack.c` | cartridge directory and unpacker |
| `mandel.c` | Mandelbrot explorer |
| `state.h` | names for all game variables, tiles and creatures |
| `plat.h` | services the game needs from the machine |

Comments such as `/* 3E32 */` give the address of the original routine.

### Machine: `src/host/`

| File | Task |
|---|---|
| `main.c` | start, window, input, timing, rewind, autosave, test input |
| `system.c` | memory, palette, frame clock; shared with the test programs |
| `blit.c` | draws the game's sprite lists (160 × 102, 4 bits) |
| `synth.c` | four sound channels, 48 kHz |
| `saves.c` | progress, saved games, level names |
| `rewind.c` | undo log per game step |
| `lang.c`, `texts.h` | menu words and short messages |
| `png.c` | writes PNG, CRC32 |

### Presentation: `src/toy/`

| File | Task |
|---|---|
| `toy.c` | OpenGL, camera, light, shadows, effects, overlays, Steam artwork |
| `pixels.c` | decodes the original pictures and turns them into pixel meshes and boxes |
| `shaders.h` | GLSL sources |
| `options.c` | settings, key bindings, all menu pages |
| `font.h` | the font Fredoka as data (OFL, licence in `assets/OFL.txt`) |
| `gl.h` | loads the OpenGL functions |

All shapes are created while playing from the original pictures in the ROM: every pixel gets a height and becomes part of a mesh, once
per picture. Tiles are boxes whose colour the shader takes from the tile picture. The source code contains no original graphics.
Title, story, code entry and ending are reliefs of the finished original picture; only the Mandelbrot explorer stays flat.

### Flow

1. `main()` loads settings and ROM and calls `game_main()`.
2. `play_level()` loads a level. Every step runs `choose_moves()`, `move_objects()` and `run_clock()`, then `draw_scene()` and
   `show_frame()`.
3. Finished pictures reach the 3D view through `toy_capture()`. It moves everything smoothly between the last two states.
4. `wait_vblank()` is the central point for sound, input, autosave, rewind, menu and map (59.9 frames per second).

### Rewind

After every game step `rewind_note()` compares the memory below `0x8000` in blocks of 64 bytes and keeps the old content of changed
blocks. `rewind_step()` plays it back. Excluded are `0x18AB–0x18B6` (picture pages), `0x7950–0x79FA` (sound) and `0x5D` (palette flag).
After rewinding only sound and animation values may differ: `0x4B–0x4D`, `0x69–0x6A`, entries of the table from `0x2DBB` and single
colour bytes in `0x4963–0x4991`.

## 6 Memory and formats

### Important addresses in `ram`

| Address | Content |
|---|---|
| `0x0A` | level, counted from 0 |
| `0x20–0x23` | ice skates, suction boots, fire boots, flippers |
| `0x26–0x27` | chips still missing |
| `0x28` | 1 = exit reached, 2 = score shown |
| `0x2A–0x2D` | keys |
| `0x32` | level loaded, waiting for the first input |
| `0x44–0x45` | random state |
| `0x0400`, `0x0800` | links per tile (buttons, teleporters), low/high |
| `0x0C00` | map, 32 × 32. Bit 7 set: object number in bits 0–6 |
| `0x1000` | objects: bits 0–1 direction, 2–5 kind, 6 dying, 7 wants to move |
| `0x1080`, `0x1100` | position of the objects in eighths of a tile (x, y) |
| `0x1180–0x1181` | remaining time |
| `0x1200` | tile below each object |
| `0x1280` | passwords, 4 pages with one letter each |
| `0x3D73`, `0x3DA7` | rules per tile: who may enter, properties |
| `0x7637` | level palette: 16 × green, then 16 × blue/red |
| `0xB600` | current music |
| `0xC000`, `0xE000` | the two picture pages |

Object 0 is always the player, there are at most 128 objects. Complete list: `src/game/state.h`.

### Cartridge directory

Entries of 8 bytes start at position 512 (without header):

| Byte | Meaning |
|---|---|
| 0 | page of 512 bytes |
| 1–2 | offset (low, high) |
| 3 | flags |
| 4–5 | load address, only for unpacked files |
| 6–7 | length |

| File | Content |
|---|---|
| `0x00` | start picture |
| `0x01` | start code and variables, to `0x18B7` |
| `0x02` | game data and tables, packed, to `0x1C6E` |
| `0x03–0x10` | music, packed, to `0xB600` |
| `0x11–0x14` | scenes for intro and ending, packed, to `0x9000` |
| `0x15` | Mandelbrot explorer, packed, to `0xC000` |
| `0x16` + n | level n + 1, packed, to `0x0C00` |

Packing uses byte pair replacement, see `load_packed()`.

### Unpacked level file (from `0x0C00`)

| Offset | Content |
|---|---|
| `0x000` | map, 1024 bytes |
| `0x400` | object state, 128 bytes |
| `0x480` | x positions, 128 bytes |
| `0x500` | y positions, 128 bytes |
| `0x580` | time, 2 bytes (0 = no limit) |
| `0x582` | name, then hint; lines end with 0 |

Letters: `0x0C–0x25` = A–Z, `0x02–0x0B` = 0–9.
There are 144 regular levels. File 145 starts with `0xFF` and triggers the ending. Four extra levels follow (146–149). They are not in
the level selection; the code check in `enter_password()` accepts their codes.

### Files of the program

| File | Format |
|---|---|
| `settings.txt` | `name value` per line; fields in `options.c`, plus `key0…11` and `pad0…11`. `speech` is the chosen language (0 = automatic), `language` the one in use |
| `fortschritt.txt` | `reached N` (from 0) and `solved LEVEL REMAINING_TIME` (from 1) |
| `automatik.sav`, `stand1–3.sav` | `CHIPSAV1`, 12 bytes of header, for saves in mid-level a memory image of 65536 bytes |

Header of a saved game: byte 0 level (from 0), byte 1 in mid-level (0/1), bytes 4–11 Unix time (little endian).

## 7 Extending

**New language**
1. `lang.h`: entry before `N_LANG`. `lang.c`: column in `words`, `caption()`, `system_language()`.
2. `texts.h`: messages and praise. Limit: 20 letters, 8 lines; `|` forces a line break.
3. `options.c`: add the name to the language selection (`choice[6]` and the limit in `change()` are then full, raise both).
4. Add missing characters to `font.h` (menu) and `text.c` (game font, codes from `0x80`).
5. `texts_check()` must report "0 too large". Adjust its loop limits.

**New menu text:** the German text is the key in `words`. Without an entry there is no translation.

**New action or key**
1. `options.h`: entry before `N_ACT`. `options.c`: default key and button, line on the key page.
2. `main.c`: query in `read_input()` with `pressed(k,ACT_…)`.
3. If existing bindings change, raise `opt.version` and convert old files in `options_load()`.

**New effect:** detect in `notice()` (`toy.c`) what changed between two pictures, then call `spray()`, `shatter()` or `flash()`.
For vibration set an `EV_…` bit and evaluate it in `shake()`.

**Game rules:** any change in `src/game/` can deviate from the original. Always run `make verify` afterwards.

## 8 Testing

```sh
make verify ROM=/path/to/chips.lnx            # all 149 level files
python3 verify/compare.py ROM 600 1 7 13      # 600 frames, random series 1, only levels 7 and 13
```

`verify/` translates the original from the ROM to C and plays both versions with the same random input. Checksums of every picture and
of the game state are compared. The second command needs the programs in `build/` made by `make verify`.

The console's start-up code is not reproduced and no key is included. The test bench loads the start code (file `0x01`) directly
through the cartridge directory and begins there.

### Scripted tests

Built with `-DTESTING`, the program reads the file named in `CHIPS_TEST`. Every line starts with the frame number, in ascending order:

| Line | Effect |
|---|---|
| `120 20 0` | buttons (hex) and pause from frame 120 on |
| `120 k Return` | key press for menus |
| `120 h 10 1` | hold action 10, release with `0` (numbers: `ACT_…`) |
| `120 s picture.ppm` | screenshot (only with OpenGL) |
| `120 m 0A 6` | set a memory location (both hex) |
| `120 v` | change the view |
| `120 o 9 1` | set field 9 of the settings (value hex) |

Buttons: A `1`, B `2`, Option 2 `4`, Option 1 `8`, left `10`, right `20`, up `40`, down `80`.
Map, restart and rewind react only to `h`, not to `k`.

```sh
cc -g -O1 -fsanitize=address,undefined -fno-sanitize=shift,alignment -DTESTING $(sdl2-config --cflags) \
   -o chips-test src/host/*.c src/toy/*.c src/game/*.c $(sdl2-config --libs) -lm
CHIPS_TEST=test.txt SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0 xvfb-run ./chips-test --frames 900 game.lnx
```

### Test results

| Test | Result |
|---|---|
| Comparison with the original (this repository) | 149 level files, 0 with a deviation |
| Windows program | under Wine: level 1 played with scripted input, saved automatically; on a Windows machine: built and started without a ROM |
| Rewind (version 4.0) | 8 levels: map, figures, time and random state identical |
| Memory check with ASan/UBSan (version 4.0) | menu, map, rewind and change of view without findings |
| Linux package (version 4.0) | played with real key input, also with `--no-gl` |
| Steam entry (version 4.0) | only in a simulated Steam folder; old entries unchanged, no duplicates |

## 9 Packages

`packaging/release.sh` builds both packages on Linux. The target folder must not exist yet.

```sh
SDL_INCLUDE=/path/sdl/include SDL_FRAMEWORK=/path/SDL2.framework RCODESIGN=/path/rcodesign packaging/release.sh new-folder
```

- Needed: `python3 -m ziglang` (Mac compiler), SDL2 headers, `SDL2.framework` from the official `.dmg` (used: 2.30.11),
  `rcodesign` (used: 0.29.0).
- Result: `Chips-macOS.zip` (universal app, signed ad hoc) and `Chips-Linux-x86_64.AppImage`.
- **AppImage:** `packaging/release-linux.sh new-folder` builds it alone, with Apple's `container`, podman or docker; the image is built from
  `packaging/Containerfile.linux` (Ubuntu 22.04, so glibc 2.34 is enough). It contains SDL2 2.30.11, found through an rpath, and
  `recomplauncher.json` at its root. X11, Wayland, sound and OpenGL come from the player's system. It also runs unpacked
  (`--appimage-extract`, then `squashfs-root/AppRun`), which is how RecompLauncher starts it.
- **On a Mac** `packaging/release-on-mac.sh new-folder` builds both packages. It takes `SDL2.framework` from an existing app given in
  `TEMPLATE` (for example one built by `release.sh`), signs with `SIGN` (otherwise ad hoc) and builds the AppImage with
  `release-linux.sh`.
- **Windows:** `packaging/release-windows.sh new-folder` cross-compiles with mingw-w64 in Apple's `container`; the image is built from
  `packaging/Containerfile.windows`. The workflow `.github/workflows/windows.yml` does the same on a Windows machine, by hand or for tags
  `v*`. The manifest sets UTF-8 paths and sharp scaling. The program is not signed, so Windows warns on first start.
- With an "Apple Development" certificate the signature contains the account's e-mail address. Do not distribute such packages.
- The version is set in one place: `packaging/Info.plist` (`CFBundleShortVersionString`, `CFBundleVersion`).
- The app is not notarised. On first start: Privacy & Security > "Open Anyway".

**Steam (Linux):** put the ROM next to the AppImage as `game.lnx`, quit Steam, run the AppImage with `--steam`, start Steam. It adds to
`shortcuts.vdf`, first saves `shortcuts.vdf.vor-chips` and copies five pictures to `config/grid/`. Do not move the AppImage
afterwards, or the entry points nowhere.

## 10 Pitfalls

- `level`, `turn`, `keys` and many other names from `state.h` are macros or global pointers and cannot be used as local names where
  `state.h` is included.
- `src/toy/` must never change `ram`. That is why `show_restored()` in `main.c` saves the memory.
- Add new files in `src/host/` to `REST` (program only) or `HOST` (also testing) in the `Makefile`. `release.sh` takes all of them.
- New functions in `plat.h` need a replacement in `verify/native.c`.
- Build the Linux program on an old system: a newer one can raise the required glibc unnoticed. `release-linux.sh` prints the version.
- Restarting needs 20 held frames. At a very low frame rate this takes correspondingly long.
- `font.h` is generated; the generating script is not part of the repository.

## 11 Open

**Played by hand:** real Steam Deck, gamepad. **Not covered by tests:** vibration, sound by ear, Steam entry with a real Steam.

**Known limits**
- The translations have not been proofread by native speakers.
- The side bar in original graphics stays English, because it is a picture from the ROM.
- `--steam` exists only on Linux.
