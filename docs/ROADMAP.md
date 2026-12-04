# Game Time — Roadmap

Each phase ends with something playable.

## Phase 0: Toolchain and skeleton
- [x] Install Visual Studio 2022 Build Tools (C++ workload, includes CMake and Ninja) and Qt 6.8.3 LTS (msvc2022_64). See [SETUP.md](SETUP.md)
- [x] CMake project with presets, `scripts/dev.ps1` helper
- [x] Vendor `libretro.h`; fetch SDL3 (static)
- [x] Responsive app shell: top bar, system sidebar (drawer when narrow), empty library view
- [x] Core loader: load a core DLL, validate all 25 entry points, read core info (`--probe-core`)
- [x] Unit tests with a dummy core

## Phase 1: First game running (NES)
- [x] libretro core host: environment callbacks, core options, load a game, run frames on an emulation thread
- [x] Video: frame buffer to Qt Quick texture, integer / fit / stretch scaling, full screen
- [x] Audio: SDL3 output with rate control
- [x] Input: keyboard mapping, hotkeys
- [x] Battery saves, plus save states with 10 slots and thumbnails
- [x] Fast-forward
- [x] Open games via file dialog, drag and drop, or command line
- [x] Verified with a real NES game (The Legend of Zelda): picture, controls, hotkeys, save states, battery save
- [x] Sound confirmed by ear

## Phase 2: Library and interface
- [x] Add ROM folders, scan, hash (CRC32, with and without copier headers), and match against No-Intro DATs (downloaded from libretro-database)
- [x] SQLite library with favorites, recently played, and playtime (paused time doesn't count)
- [x] Responsive library grid, system sidebar with counts, search, game details panel (inline when wide, slide-in when narrow)
- [x] Box art download (libretro-thumbnails) and local cache
- [x] Settings screen: game folders, scaling, full screen on start, volume, controls reference, data folder
- [x] Verified with a 1090-game NES folder: 866 identified, box art, favorites, playtime

## Phase 3: More systems
- [ ] SNES, Genesis/Sega family, TG16
- [ ] BIOS manager: shows which BIOS files each system needs and checks their hashes
- [ ] PS1 (disc formats: cue/bin, chd, m3u)
- [ ] Neo Geo (ROM set zips + `neogeo.zip`)

## Phase 4: Cheats
- [ ] In-game cheat menu: enter Game Genie, Game Shark, Action Replay, and raw codes
- [ ] Import the community `.cht` cheat database
- [ ] Memory search tool, with found addresses saved as cheats

## Phase 5: Polish
- [ ] Optional gamepad support with remapping UI (SDL3)
- [ ] Rewind
- [ ] CRT/scanline filters
- [ ] Per-game settings overrides
- [ ] Couch mode

## Phase 6: N64 and extras
- [ ] OpenGL hardware rendering path, then Mupen64Plus-Next
- [ ] Run-ahead
- [ ] RetroAchievements (rcheevos)
- [ ] ROM hack auto-patching (IPS/BPS/UPS)
- [ ] Our own NES core, just for fun
