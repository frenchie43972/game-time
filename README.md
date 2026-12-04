# Game Time

A standalone retro game emulator for Windows, built as its own native app (not browser-based, no RetroArch).

**Systems:** NES, SNES, Nintendo 64, PlayStation, TurboGrafx-16, Sega Genesis, Neo Geo, with more to come.

**Highlights:**
- Native desktop interface that adapts to any screen size
- Keyboard and mouse by default, with optional gamepad support
- Cheat codes for every system (Game Genie, Game Shark, Action Replay, and raw codes), plus a memory search tool
- Save states, fast-forward, rewind, and CRT filters
- Game library with automatic identification and box art

Personal-use project. ROMs and BIOS files are never stored in this repository.

## Playing

Get the emulator cores with `.\scripts\get-cores.ps1` (or put core DLLs in a `cores` folder next to `GameTime.exe`).

| System | Core | BIOS needed |
|---|---|---|
| NES | Mesen | — |
| SNES | Snes9x | — |
| Genesis, Master System, Game Gear | Genesis Plus GX | — |
| Sega CD | Genesis Plus GX | `bios_CD_U.bin` / `_E` / `_J` |
| TurboGrafx-16 | Beetle PCE Fast | — |
| TurboGrafx-CD | Beetle PCE Fast | `syscard3.pce` |
| PlayStation | SwanStation | `scph5501.bin` (or 5500 / 5502 / 1001) |
| Neo Geo | FinalBurn Neo | `neogeo.zip` |

Add BIOS files in **Settings → BIOS files**: Game Time checks them and renames known dumps to what the cores expect. For multi-disc PS1 games, make an `.m3u` file listing the discs (one file name per line) and press **F8** in the game to change discs.

Click **Add ROM folder…** (or go to **Settings → Game folders**) and pick the folder with your games. Game Time scans it, names each game using the No-Intro databases, and downloads box art. Double-click a game, or select it and press **Play** or Enter. Favorites, recently played games and playtime are tracked for you.

You can also open a single game with **Open game file…**, drag a file onto the window, or pass it on the command line:

```powershell
.\scripts\dev.ps1 run "D:\Games\NES\My Game.nes"
```

### Default controls

Everything below can be changed in **Settings → Controls** (click a binding, then press the new key or pad button; right-click clears it). Gamepads are optional and can be plugged in at any time: the first is player 1, the second player 2.

| Controller | Keyboard | Gamepad |
|---|---|---|
| D-pad | Arrow keys | D-pad or left stick |
| B / A | Z / X | A / B (bottom / right) |
| Y / X | A / S | X / Y (left / top) |
| L / R | Q / W | LB / RB |
| L2 / R2 | E / R | LT / RT |
| Start / Select | Enter / Shift | Start / Back |

On a gamepad, hotkeys need **Back** held.

| Hotkey | Keyboard | Gamepad (Back +) |
|---|---|---|
| Save / load state | F2 / F4 | Y / X |
| Previous / next state slot (0–9) | F6 / F7 | D-pad left / right |
| Fast-forward (hold, 4×) | Tab | RB |
| Rewind (hold) | Backspace | LB |
| Pause | P | A |
| Game settings menu (resume, states, this game's settings, core options) | F10 | B |
| Next disc (multi-disc games) | F8 | D-pad down |
| Cheats: add codes, import `.cht` files, memory search | F9 | — |
| Cycle scaling: integer → fit → stretch | F3 | — |
| Full screen | F11 or Alt+Enter | D-pad up |
| Reset | Ctrl+R | — |
| Back to the library (battery save is written) | Esc | Start |

In the library, **F12** (or Start on a gamepad) opens **couch mode**: full screen, big tiles, driven by the pad or the arrow keys (A / Enter plays, B / Esc leaves, LB / RB change shelf, Y / F toggles favorite).

**Picture filters** (scanlines, CRT) and **rewind** are in Settings → Video and Settings → Rewind. Any game can override scaling, filter and rewind, from its details panel or the in-game menu (F10), which also has the core's options for that game.

Battery saves, save states, box art, the game databases and the library (`gametime.db`) live in `%APPDATA%\GameTime` (Settings → Storage → Open folder).

## Docs
- [Architecture](docs/ARCHITECTURE.md)
- [Roadmap](docs/ROADMAP.md)
- [Development setup](docs/SETUP.md)
