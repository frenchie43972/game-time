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

Put core DLLs (e.g. `mesen_libretro.dll`) in a `cores` folder next to `GameTime.exe` (or the repo's `cores/` folder during development).

Click **Add ROM folder…** (or go to **Settings → Game folders**) and pick the folder with your games. Game Time scans it, names each game using the No-Intro databases, and downloads box art. Double-click a game, or select it and press **Play** or Enter. Favorites, recently played games and playtime are tracked for you.

You can also open a single game with **Open game file…**, drag a file onto the window, or pass it on the command line:

```powershell
.\scripts\dev.ps1 run "D:\Games\NES\My Game.nes"
```

### Default controls

| Controller | Keyboard |
|---|---|
| D-pad | Arrow keys |
| B / A | Z / X |
| Y / X | A / S |
| L / R | Q / W |
| Start / Select | Enter / Shift |

| Hotkey | Action |
|---|---|
| F2 / F4 | Save / load state |
| F6 / F7 | Previous / next state slot (0–9) |
| Tab (hold) | Fast-forward (4×) |
| P | Pause |
| Ctrl+R | Reset |
| F3 | Cycle scaling: integer → fit → stretch |
| F11 or Alt+Enter | Full screen |
| Esc | Back to the library (battery save is written) |

Battery saves, save states, box art, the game databases and the library (`gametime.db`) live in `%APPDATA%\GameTime` (Settings → Storage → Open folder).

## Docs
- [Architecture](docs/ARCHITECTURE.md)
- [Roadmap](docs/ROADMAP.md)
- [Development setup](docs/SETUP.md)
