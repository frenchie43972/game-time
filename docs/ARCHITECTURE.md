# Game Time — Architecture

A standalone Windows desktop app for playing retro console games. Personal use only.
It has its own native interface (not browser-based), uses keyboard and mouse by default, and supports gamepads as an option.

## Guiding decisions

| Decision | Choice | Why |
|---|---|---|
| Platform | Windows 10/11, 64-bit | Only target for now. The stack stays cross-platform in case that changes. |
| Language | C++20 | Emulator cores are C/C++, so the app can load them directly. |
| UI | Qt 6 (QML / Qt Quick) | Native, GPU-accelerated, and its layouts adapt well to any window size. |
| Audio, input, gamepads | SDL3 | Standard library for low-latency audio and gamepad support (XInput, DualShock, Switch Pro, etc.). |
| Emulation | Open-source cores loaded as DLLs through the libretro C API | Reuses mature, accurate emulators. Game Time is its own frontend; RetroArch is not used. |
| Library storage | SQLite | One local file holding games, playtime, favorites, and settings. |
| Build | CMake + Ninja, MSVC 2022 | Standard setup for C++ and Qt on Windows. |

### Why the libretro API (but not RetroArch)

libretro is a small C interface (`libretro.h`, about 30 functions) that many emulators implement. The app loads a core DLL and calls `retro_load_game`, `retro_run`, and so on. The core hands back video frames, audio samples, and requests for input. RetroArch is just one program that uses this interface. Game Time is another, with its own UI, library, cheats, and settings.

This also leaves room for writing our own emulator later: a homemade NES core would implement the same interface and plug in next to the others.

## Cores

| System | Core | Notes |
|---|---|---|
| NES / Famicom | Mesen | Very accurate. Supports Game Genie codes. |
| SNES / Super Famicom | Snes9x (bsnes later as an accuracy option) | Supports Game Genie and Pro Action Replay codes. |
| Sega Genesis / Mega Drive (+ Master System, Game Gear, Sega CD) | Genesis Plus GX | One core covers four Sega systems. PicoDrive can be added for 32X. |
| TurboGrafx-16 / PC Engine (+ CD) | Beetle PCE Fast | CD games need the `syscard3.pce` BIOS. |
| PlayStation | SwanStation | Needs a PS1 BIOS (e.g. `scph5501.bin`). Uses its software renderer for now. |
| Neo Geo | FinalBurn Neo | Needs the `neogeo.zip` BIOS (kept in `bios/fbneo/`). Uses MAME-style ROM set zips. |
| Nintendo 64 | Mupen64Plus-Next | Renders with OpenGL: `GlRenderer` gives the core an offscreen context and framebuffer on the emulation thread, and each frame is read back into the normal picture path. |

Core DLLs live in `cores/` and are not committed to git; `scripts/get-cores.ps1` downloads them.

Each system names its core (`src/library/Systems.cpp`), so a game always opens in its system's core even when file types overlap (`.cue` is PS1, Sega CD or TurboGrafx-CD). How games are recognized depends on the media:

- **Cartridges:** CRC32 of the file (and of the data after a copier header) against No-Intro DATs.
- **Discs:** `DiscProbe` reads the image (cue/bin, iso, pbp, m3u) to find the system and the serial (`SYSTEM.CNF` on PS1, the header on Sega CD), matched against Redump DATs.
- **Arcade:** the zip's romset name against the Neo Geo DAT.
- **Archives:** `.zip` and `.7z` files are listed without unpacking (`Archive.cpp`; 7z through Windows' `tar.exe`). Zips give each file's CRC; discs are probed from their first 4 MB. A game is unpacked to `cache/unpacked` when it's played.
- **Fallback:** when no hash or serial matches, the title (minus tags, plus disc number) is matched loosely against the DAT, preferring the file's region.

## Components

```
┌──────────────────────── Qt Quick UI (QML) ─────────────────────────┐
│  Library view · Game details · Settings · In-game menu · Cheats   │
└───────────────▲──────────────────────────────▲────────────────────┘
                │ Qt models / signals          │
┌───────────────┴───────────┐   ┌─────────────┴────────────────────┐
│ Library service           │   │ Emulation session                │
│  - ROM scanner + hashing  │   │  - Core loader (libretro host)   │
│  - No-Intro/Redump DATs   │   │  - Runs on its own thread        │
│  - SQLite database        │   │  - Save states, rewind, FF       │
│  - Box art cache          │   │  - Cheats + memory search        │
└───────────────────────────┘   └──┬──────────┬──────────┬─────────┘
                                   │          │          │
                              Video out   Audio out   Input in
                              (Qt Quick   (SDL3 audio (SDL3 gamepads +
                               texture /   stream)     Qt keyboard)
                               OpenGL FBO)
```

### Emulation session
- **Core host:** loads the core DLL with `LoadLibrary`, connects the libretro callbacks, and answers the core's environment queries (system directory, save directory, pixel format, core options, and so on).
- **Threading:** the core runs on a dedicated emulation thread, paced to the system's native refresh rate (about 60.1 Hz for NES and SNES). The UI thread never blocks on emulation.
- **Save states:** `retro_serialize` into numbered slots, each saved with a PNG thumbnail. Battery saves (SRAM) are written automatically.
- **Rewind:** a ring buffer of compressed serialized states.
- **Fast-forward:** run several frames per presented frame and drop the extra audio.
- **Run-ahead (later):** run extra frames from a saved state to cut input lag.

### Video
- **Software-rendered cores** (most systems) produce a frame buffer each frame. It is uploaded to a texture shown by a custom `QQuickItem`.
- **Hardware-rendered cores** (N64, and the optional PS1 OpenGL renderer) need an OpenGL context. The Qt Quick scene graph is forced onto its OpenGL backend so cores can draw into a shared framebuffer object.
- **Scaling modes:** integer scaling (pixel-perfect), aspect-correct, or stretch.
- **Filters (phase 2):** CRT scanlines, curvature, and smoothing, written as Qt shader effects.

### Audio
SDL3 audio stream with dynamic rate control: the resample ratio is adjusted slightly so audio buffers neither run dry (crackling) nor build up (lag).

### Input
- **Keyboard:** captured from Qt key events, mapped to a virtual controller.
- **Gamepads (optional):** SDL3, hot-pluggable, with automatic mappings for common pads.
- **Remapping:** default bindings per system, with optional per-game overrides.
- **Hotkeys:** save/load state, rewind, fast-forward, screenshot, open menu, full screen.
- **Mouse:** used for the interface. Also used as an input device in the few games that support it, such as the SNES Mouse or the PS1 GunCon.

### Cheats
- Most cores accept Game Genie, Game Shark, Action Replay, and raw codes directly through `retro_cheat_set`, so the app passes codes through and the core decodes them.
- **Cheat database:** imports the community `.cht` cheat files, matched to each game by its No-Intro name.
- **In-game cheat menu:** turn individual cheats on and off during play, and add your own codes.
- **Memory search (phase 2):** reads system RAM through `retro_get_memory_data` and narrows candidates by value changes ("equal", "decreased", ...), the classic way to find codes for things like infinite lives. Found addresses can be saved as cheats.

### Library
- **ROM folders:** the user adds folders, and the scanner watches them for changes.
- **Identification:** files are hashed (CRC32 and SHA-1) and matched against No-Intro (cartridge) and Redump (disc) DAT files to get the correct title, region, and system.
- **Supported formats:** `.zip` and `.7z` archives, `.cue`/`.bin`, `.chd`, and `.m3u` for multi-disc games.
- **Box art:** fetched from the libretro-thumbnails repositories by No-Intro name, then cached locally. No API key needed.
- **Tracking:** favorites, recently played, playtime, search, and filters.
- **ROM hacks (later):** IPS/BPS/UPS patches applied automatically when a patch file sits next to the ROM.

### UI
- **Responsive layout:** the game grid reflows by window width. Below about 900 px the side panel collapses into a drawer. The UI scales with Windows DPI settings.
- **Desktop mode:** mouse-first, with a sidebar listing systems, a game grid, and a details panel.
- **Couch mode (later):** full screen with big tiles, fully navigable with a gamepad or arrow keys.
- **In-game overlay:** opened with Esc or the gamepad guide button. Holds resume, save/load states (with thumbnails), cheats, controls, filters, and quit.

## User data layout

All user data lives outside the repo, under `%APPDATA%\GameTime\`. The location can be changed in settings.

```
GameTime/
  gametime.db        # SQLite library + settings
  bios/              # BIOS files dumped from your own hardware
  saves/<system>/    # battery saves (SRAM)
  states/<system>/   # save states + thumbnails
  screenshots/
  cheats/            # imported .cht database + user cheats
  thumbnails/        # cached box art
```

ROMs stay wherever you keep them. The app only stores their paths.

## Repo layout

```
src/
  app/        # main(), AppInfo, and the QML UI (app/qml/)
  core/       # libretro host, emulation thread, save states, rewind
  video/      # (planned) game view QQuickItem, scaling, shaders
  audio/      # (planned) SDL3 audio output, rate control
  input/      # (planned) keyboard/gamepad mapping, hotkeys
  library/    # (planned) scanner, hashing, DAT matching, SQLite
  cheats/     # cheat lists, .cht import, per-game storage, memory search
tests/        # Qt Test unit tests + a dummy libretro core
scripts/      # dev.ps1: build / test / run helper
third_party/  # libretro.h (MIT), small vendored libraries
cores/        # core DLLs (gitignored)
docs/
```

SDL3 is fetched by CMake (`FetchContent`) and linked statically.
