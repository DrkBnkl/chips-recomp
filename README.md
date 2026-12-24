# Chip's Challenge (Atari Lynx): a complete decompilation

The whole game as readable C. No translated machine code, no CPU core, no emulation in the program.

**This repository contains no game data.** Levels, graphics, music, English texts and tables come at run time from your own
copy of the ROM, which is not included.

This is an unofficial project, not affiliated with or endorsed by the rights holders. Names and trademarks belong to their owners.

## Building and starting

- macOS: `brew install sdl2`, then `make`
- Linux: C compiler and SDL2 development package, then `make`
- Start: `./chips /path/to/chips.lnx` (or put the ROM next to it as `game.lnx`)
- Or start without an argument and drag the ROM into the window
- `packaging/release.sh` (on Linux) and `packaging/release-on-mac.sh` (on a Mac) build packages for macOS and Linux/Steam Deck
- Windows: `packaging/release-windows.sh` cross-compiles on a Mac; the GitHub workflow "Windows" builds the same program on a Windows machine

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

Everything is kept in the program's user folder: `fortschritt.txt` (progress), `automatik.sav`, `stand1.sav` to `stand3.sav`,
`settings.txt`. Saved games are images of the game's memory and therefore contain data from the ROM: do not pass them on.

Hidden extra: the password MAND starts a Mandelbrot explorer. The menu item "Title screen" leads back to the game.

## Documentation

[DOCUMENTATION.md](DOCUMENTATION.md) describes architecture, memory layout, file formats, testing, packaging and pitfalls.
Third-party components: [THIRD_PARTY.md](THIRD_PARTY.md). Some comments and file names are in German.

## Licence

[MIT](LICENSE) for the code of this project. It does not cover the original game, which is not included. Third-party
components keep their own licences, see [THIRD_PARTY.md](THIRD_PARTY.md).
