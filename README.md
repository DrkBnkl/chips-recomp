# Chip's Challenge: native port for macOS, Steam Deck and Windows

An unofficial port of the Atari Lynx game *Chip's Challenge* that runs as a normal program, with a 3D view, saved
games, rewind and more. The whole game was rewritten as readable C: no translated machine code and no emulation.

> **You need your own copy of the game to play.** The downloads contain no levels, graphics, music or texts of the original
> game. Without a ROM file of the **Atari Lynx version (USA, Europe)** there is nothing to play.
> See [What you need](#what-you-need).

- [What is new compared with the Lynx](#what-is-new-compared-with-the-lynx)
- [What you need](#what-you-need)
- [Installing and starting](#installing-and-starting)
- [Known limits](#known-limits)
- [Controls](#controls)
- [Languages](#languages)
- [Saved games](#saved-games)
- [Building it yourself](#building-it-yourself)

## What is new compared with the Lynx

### Picture

- **"3D pixels":** the original figures and tiles as small 3D models, made from the original pixels in the original
  colours, with light, shadows, smooth movement and effects such as splashes and sparks.
- **Larger playfield:** about 15 × 13 tiles instead of 9 × 9.
- **Original graphics** at any time with Tab (gamepad: Y).
- Camera angle, view distance and quality can be changed; full screen.

### Playing

- **Saving instead of codes:** the game saves by itself and continues exactly where you stopped, even in the middle of a
  level. There are also three slots of your own. The old codes still work.
- **Rewind:** undo up to five minutes, or back to the start of the level, even after an accident.
- **Level map:** the whole level at a glance while the game stands still.
- **Level selection:** all 144 levels with name and best remaining time, open up to the highest one reached.

### Convenience

- Menus and short messages in German, English, French, Spanish and Italian
- Keys and gamepad buttons can be changed; vibration
- On Linux and the Steam Deck: one command adds the game to Steam, with artwork made from your ROM

### What stays the same

The rules and levels are those of the Lynx version. An automatic test played the original and this version side by side with
the same input, in the original graphics: 149 levels, about 100,000 pictures, no difference. The few deliberate
deviations are listed in the [documentation](DOCUMENTATION.md#deliberate-deviations-from-the-original).

## What you need

### 1. The game

| | |
|---|---|
| Version | *Chip's Challenge* for **Atari Lynx (USA, Europe)** |
| Form | An unpacked ROM file of your own cartridge, usually **`.lnx`** |
| Size | 131,136 bytes with `LYNX` header, or 131,072 bytes without |
| Checksum | CRC32 `6A5F53ED`, calculated without the 64-byte header |
| Does not work | Zipped files, changed ROMs, and the versions for Windows, DOS, Amiga, Atari ST, C64 or other systems |

The program checks the file and tells you if it does not fit. This project does not provide ROM files and does not say
where to get them. Please do not ask for them.

### 2. A computer that fits

| System | Requirements |
|---|---|
| **macOS** | macOS 10.13 or later (Intel), 11 or later (Apple silicon) |
| **Steam Deck** | Nothing else |
| **Linux** | 64-bit Intel/AMD processor, glibc 2.34 or later (from about 2022). SDL2 is included |
| **Windows** | 64-bit Windows 10 version 1903 or later |

The 3D view, the menu, the level map and saved games need OpenGL 3.3. Without it the game runs in the original graphics
only, and the ROM must lie next to the program as `game.lnx`.

### What you do not need

- No Atari Lynx, no BIOS or boot ROM and no emulator
- No tools and no building: that is only for people who want to change the program

## Installing and starting

Download the package for your system from the [releases page](https://github.com/DrkBnkl/chips-recomp/releases). Unpack
the zip files; the AppImage is the program itself.

| System | File | Start |
|---|---|---|
| macOS | `Chips-macOS.zip` | `Chips.app` |
| Steam Deck, Linux | `Chips-Linux-x86_64.AppImage` | the file itself, once it is marked as executable |
| Windows | `Chips-Windows.zip` | `Chips.exe` |

1. Start the program. It is not signed by a registered developer, so the system may block it the first time:
   - macOS: System Settings > Privacy & Security > "Open Anyway"
   - Windows: "More info" > "Run anyway"
   - Linux: right-click > Properties > Permissions > "Is executable", or `chmod +x Chips-Linux-x86_64.AppImage`
2. Drag your ROM file into the window. The program checks it and remembers it. Or put the file next to the program
   as `game.lnx`.

**Steam Deck, with artwork in the library:**

1. In desktop mode, put the AppImage where it is to stay, and your ROM next to it as `game.lnx`.
2. Quit Steam completely.
3. Open a terminal in that folder and run `./Chips-Linux-x86_64.AppImage --steam`
4. Start Steam again. The game is listed under "Non-Steam". Do not move or rename the AppImage afterwards.

**With [RecompLauncher](https://recomplauncher.com):** the packages contain a `recomplauncher.json`. The launcher asks for your ROM
file, checks it and starts the game with it. Progress and saved games then lie in the launcher's folder for the game
(`recompdata`), not in the usual one; the two are separate.

## Known limits

- Played on a real Steam Deck and with a gamepad. Not tested yet: vibration, and `--steam` with a real Steam.
- Windows: played under Wine only; on a real Windows machine only started without a ROM.
- The story, the hints and the level names always appear in English, because they come from the ROM.
- The translations have not been checked by native speakers.

## Controls

| Lynx | Keyboard | Gamepad |
|---|---|---|
| D-pad | Arrows / WASD | D-pad, left stick |
| A | Space, X | A |
| B | Y, Z, C | B |
| Option 1 (restart level, hold briefly) | R, 1 | X |
| Option 2 (music on/off) | 2 | press right stick |
| Pause | Enter, P | Start |
| Rewind (hold) | Backspace, Q | L1, L2 |
| Level map | M | R1 |

Pause + Option 1: back to the title. Pause + Option 2: turn the picture.
Tab: 3D/original graphics. F11 (Mac: Cmd+F): full screen.
Esc (Mac also Cmd+comma, gamepad: Back): menu with settings.

Rewinding reaches back up to five minutes or to the start of the level, even after an accident. The game then waits for a
direction key.

## Languages

Menus and short messages come in German, English, French, Spanish and Italian (Settings > Language). The default is "Automatic":
the main language of the system, or English if the game does not know it. The story, the hints and the level names always appear in
English, because they come from the ROM. Messages are in `src/host/texts.h`, menus in `src/host/lang.c`.

## Saved games

Codes are no longer needed. A start menu appears after the title:

- **Continue** resumes exactly where you stopped, even in the middle of a level. Progress is saved automatically: at every new level,
  every 20 seconds and on quitting.
- **Choose level** shows all 144 levels with name and best remaining time. All levels up to the highest one reached are open.
  The old codes can still be entered there.
- **Save / load game**: three slots of your own besides the automatic one.

Everything is kept in the program's user folder (macOS: `~/Library/Application Support/chips-decomp/chips`, Linux:
`~/.local/share/chips-decomp/chips`, Windows: `%APPDATA%\chips-decomp\chips`): `fortschritt.txt` (progress), `automatik.sav`, `stand1.sav` to `stand3.sav`,
`settings.txt`. Saved games are images of the game's memory and therefore contain data from the ROM: do not pass them on.

Hidden extra: the password MAND starts a Mandelbrot explorer. The menu item "Title screen" leads back to the game.

## Building it yourself

Only needed if you want to change the program. The source code contains no game data either.

- macOS: `brew install sdl2`, then `make`
- Linux: C compiler and SDL2 development package, then `make`
- Start: `./chips /path/to/chips.lnx`
- `packaging/release-linux.sh` builds the AppImage in a container (on Linux or a Mac)
- `packaging/release.sh` (on Linux) and `packaging/release-on-mac.sh` (on a Mac) build the macOS app and the AppImage
- Windows: `packaging/release-windows.sh` cross-compiles on a Mac; the GitHub workflow "Windows" builds the same program on a Windows machine

## Documentation

[DOCUMENTATION.md](DOCUMENTATION.md) describes architecture, memory layout, file formats, testing, packaging and pitfalls.
Third-party components: [THIRD_PARTY.md](THIRD_PARTY.md). Some comments and file names are in German.

## Licence and trademarks

[MIT](LICENSE) for the code of this project. It does not cover the original game, which is not included. Third-party
components keep their own licences, see [THIRD_PARTY.md](THIRD_PARTY.md).

This is an unofficial project, not affiliated with or endorsed by the rights holders. Names and trademarks belong to
their owners.
