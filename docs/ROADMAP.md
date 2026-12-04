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
- [x] Cores: Snes9x (SNES), Genesis Plus GX (Genesis, Sega CD, Master System, Game Gear), Beetle PCE Fast (TurboGrafx-16/CD), SwanStation (PS1), FinalBurn Neo (Neo Geo); `scripts/get-cores.ps1`
- [x] Core picked by system, not file type (`.cue`/`.chd`/`.m3u`/`.bin` are shared)
- [x] Disc detection: looks inside cue/bin, iso, pbp and m3u to tell PS1, Sega CD and TurboGrafx-CD apart, and reads the disc serial to identify the game (Redump DATs)
- [x] Cue track files and m3u discs aren't listed twice; Genesis `.bin` carts recognized
- [x] Neo Geo romset zips identified by set name; `neogeo.zip` BIOS ignored as a game
- [x] BIOS manager in Settings: required files per system, MD5 check, import that renames known dumps; games won't start without a required BIOS and say why
- [x] Multi-disc games: disk control interface, F8 swaps to the next disc (play from an `.m3u`)
- [x] L2 / R2 on E / R for PS1
- [x] Verified: Genesis (Sonic), TurboGrafx-16 (Bomberman '93), PS1 (Vagrant Story with SCPH-1001 BIOS, disc swap); 723 Genesis games (693 identified), 2232 TG16 (390), 5 PS1 (5)
- [x] Verified with free test ROMs and homebrew: SNES (240p Test Suite), Master System (Bloktris), Game Gear (Swabby); Sega CD and TurboGrafx-CD 240p discs (cue + iso + wav tracks) detected and filed correctly, and they ask for their BIOS
- [ ] Not yet verified running: Sega CD and TurboGrafx-CD (need BIOS dumps), Neo Geo (needs `neogeo.zip`)
- [ ] CHD images: always filed under PS1 (they're compressed, so they can't be inspected yet)
- [ ] Zipped cartridge ROMs (only Neo Geo zips are read for now)

## Phase 4: Cheats
- [ ] In-game cheat menu: enter Game Genie, Game Shark, Action Replay, and raw codes
- [ ] Import the community `.cht` cheat database
- [ ] Memory search tool, with found addresses saved as cheats

## Phase 5: Polish
- [ ] Optional gamepad support with remapping UI (SDL3): hot-plug, two players, left stick as D-pad, hotkeys with Back held, pads drive the menus; press-to-bind remapping for keyboard and pad in Settings → Controls, saved to settings.ini. Unit tested (bindings, conflicts, persistence, keyboard + pad mixing); not yet checked in the running app or with a real pad
- [ ] Rewind: ring buffer of XOR-delta save states captured on the emulation thread, hold Backspace / Back+LB, on/off and length in settings; cores with no states or states over 16 MB say rewind isn't available. Verified against the real Mesen core with Zelda (rewound frames match the originals exactly; 52 KB states, ~2.5 MB for 10 s); hold-to-rewind not yet tried by hand in the app
- [ ] CRT/scanline filters: Scanlines and CRT shaders (curvature, beam, aperture mask) on the raw frame, in Settings → Video. Not yet checked on screen
- [ ] Per-game settings overrides: scaling, filter, rewind, rewind length and core options per game (`overrides/<game>.ini`), from the details panel or the in-game menu (F10). Unit tested (resolution, persistence, core option overrides reach the core); not yet checked in the app
- [ ] Couch mode: full-screen library with big tiles and shelves, pad or arrow keys (F12 or Start on a pad). Not yet checked in the app

## Phase 6: N64 and extras
- [ ] OpenGL hardware rendering path, then Mupen64Plus-Next
- [ ] Run-ahead
- [ ] RetroAchievements (rcheevos)
- [ ] ROM hack auto-patching (IPS/BPS/UPS)
- [ ] Our own NES core, just for fun
