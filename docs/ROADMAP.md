# Game Time â€” Roadmap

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
- [x] Games in `.zip` and `.7z` files (done in Phase 7): listed and identified without unpacking (zip CRCs from the central directory; discs probed from their first 4 MB, with the serial taken from the boot file's name when SYSTEM.CNF lies further in), unpacked to a cache when played

## Phase 4: Cheats
- [x] In-game cheat menu (F9, pauses the game): add, edit, turn on/off, delete. Codes go to the core through `retro_cheat_set` (one index per `+` part), so whatever the core decodes works: Game Genie, GameShark, Action Replay, raw
- [x] Cheats saved per game (`cheats/<core>/<game>.json`) and reapplied when the game starts
- [x] Import libretro `.cht` files (codes joined with `+`; duplicates skipped)
- [x] Memory search over system RAM: 8/16-bit, equal to value / changed / unchanged / increased / decreased; a found address becomes a `RAM:<addr>=<value>` cheat that Game Time writes every frame. Cores without system RAM say so
- [x] Verified with the real Genesis Plus GX core and Sonic the Hedgehog: a Game Genie code made it start with 9 lives (HUD showed it); a memory search over the live game kept the lives byte, and a RAM cheat held it at the new value
- [ ] Not yet verified by hand in the running app: clicking through the cheat menu and memory search UI (the page loads without QML errors; the same code paths were driven from a test harness)
- [ ] Sonic 1 (and other games that checksum their ROM) show a red screen if a Game Genie code is on at boot: turn it on after the title screen or add the game's checksum-skip code. Could be automated later
- [x] libretro's cheat collection downloads with the game databases; a game's cheats load (all off) the first time it starts, matched by database name, then by title and region. Verified: Super Mario 64 loaded ~1,750 cheats and "Giant Mario" took effect

## Phase 5: Polish
- [ ] Optional gamepad support with remapping UI (SDL3): hot-plug, two players, left stick as D-pad, hotkeys with Back held, pads drive the menus; press-to-bind remapping for keyboard and pad in Settings â†’ Controls, saved to settings.ini. Unit tested (bindings, conflicts, persistence, keyboard + pad mixing); not yet checked in the running app or with a real pad
- [ ] Rewind: ring buffer of XOR-delta save states captured on the emulation thread, hold Backspace / Back+LB, on/off and length in settings; cores with no states or states over 16 MB say rewind isn't available. Verified against the real Mesen core with Zelda (rewound frames match the originals exactly; 52 KB states, ~2.5 MB for 10 s); hold-to-rewind not yet tried by hand in the app
- [ ] CRT/scanline filters: Scanlines and CRT shaders (curvature, beam, aperture mask) on the raw frame, in Settings â†’ Video. Not yet checked on screen
- [ ] Per-game settings overrides: scaling, filter, rewind, rewind length and core options per game (`overrides/<game>.ini`), from the details panel or the in-game menu (F10). Unit tested (resolution, persistence, core option overrides reach the core); not yet checked in the app
- [ ] Couch mode: full-screen library with big tiles and shelves, pad or arrow keys (F12 or Start on a pad). Not yet checked in the app

## Phase 6: Install and launch
- [ ] Release build with Qt bundled (`windeployqt`), cores included
- [ ] App icon and Windows version info
- [ ] Installer (Inno Setup): Start Menu and desktop shortcuts, uninstaller; portable zip as an alternative
- [ ] `scripts/package.ps1` that builds both in one step
- [ ] Ship `data/cheats` next to `GameTime.exe` (Game Time's own cheat files)
- [ ] Verified on a clean setup (nothing borrowed from the dev machine)

## Phase 7: N64 and extras
- [x] OpenGL hardware rendering (`SET_HW_RENDER`): an offscreen OpenGL context and framebuffer on the emulation thread; frames are read back into the normal picture path, so filters, rewind and states work unchanged
- [x] Mupen64Plus-Next for N64, from `.z64` / `.n64` / `.v64` or zipped. A pad's analog sticks pass straight through; on the keyboard the arrow keys push the stick and I / J / K / L are the C buttons (remappable)
- [x] Verified with Super Mario 64 from a zip: boots, walks with the arrow keys, C buttons move the camera, save / load state, rewind (retried until the core can save a state), and a GameShark cheat
- [x] Library fixes found on the real collection: multi-disc titles keep "(Disc N)"; loose title matching for GoodTools-named and multi-disc games (3,179 of 4,100 games identified, up from 1,999)
- [x] `scripts/check-roms.ps1` + `romcheck`: runs every game in a folder headless and lists the ones that don't start. Genesis collection: 721 of 723 show a picture; the two that don't are the Sega Channel cartridge and an unlicensed bootleg
- [x] Whole N64 collection checked with `romcheck` (OpenGL and zips supported): all 47 games start and show a picture (PokÃ©mon Stadium 2 after a long black intro). N64 ROMs with odd extensions (`.rom`) inside archives are recognized by their header. All 47 are identified and all 47 have cheats
- [x] Cheat coverage across the library (`cheatcoverage` tool): Genesis 690 / 723, NES 818 / 1,090, TurboGrafx-16 1,130 / 2,232, PS1 5 / 5, N64 47 / 47. Cheat files with alternate titles (`A _ B`) and GoodTools-style file names now match; most of the rest have no cheats in libretro's collection
- [x] Box art for the whole library: each system's list of available covers is fetched once (GitHub API, cached 30 days), so revisions, other regions and unidentified games (by file name) get the closest cover; linked duplicates in the thumbnail repos are followed; every cover downloads in the background after loading instead of only when scrolled to. Coverage: N64 47 / 47, PS1 5 / 5, NES 995 / 1,090, Genesis 701 / 723, TurboGrafx-16 1,377 / 2,232 (the rest are mostly unidentified dumps, hacks and translations)
- [x] Covers: file-name lookup when the database name has no cover, "and" matches "&", and hand-picked covers for renamed games; 96 of 1,840 games still have none (pirate, homebrew, prototypes and test carts the cover collection lacks)
- [x] User manual: `docs/MANUAL.md`, built into the app as a Help page (F1 or ?) that also shows the player's current controls, saved as PDF from that page or with `--export-manual` (`docs/Game Time manual.pdf`)
- [x] Multi-disc games stored one file per disc (zipped or not) are grouped into one library entry and started together from a generated `.m3u`, so F8 swaps discs; the set's memory card starts from the newest single-disc save. Verified with Final Fantasy VII: SwanStation sees 3 discs and keeps running on Disc 2 after a swap (headless `romcheck`)
- [x] PS1 cheats fixed: libretro's PS1 files write `address+value`, which Game Time split into two broken codes; pairs are rejoined, and GameShark-style cheats (PS1, N64) now reach the core whole, so slide (`50...`) and condition (`D0...`) lines work. Verified headless by reading RAM: SaGa Frontier credits, SaGa Frontier 2 "all characters" HP (slide code), Super Mario 64 two-line lives code
- [x] Game Time's own cheat files (`data/cheats`, used when libretro's collection has none): SaGa Frontier (15 cheats) and SaGa Frontier 2 (30), from almarsguides.com's NTSC-U CodeBreaker / Action Replay lists
- [x] Fixes from the first hands-on test: N64 games no longer crash when you leave them (the core's `retro_deinit` ran after its OpenGL context was gone; now it runs first, as in RetroArch; all 47 N64 games verified to close and start again in one session with `romcheck` + `GT_RELOAD`); the details panel closes when a game starts; cheats switch off when you leave a game; GameShark codes typed into a system that can't use them get an explanation; Esc asks "Leave game?" (save state and leave / leave / cancel; can be turned off)
- [x] Library cleanup: 247 pirate, prototype, homebrew/demo and unlicensed games deleted (131 + 73 NES, 14 + 4 Genesis, 25 TurboGrafx-16), logged in `D:\Game Time - removed\deleted-files.csv`. Cheat coverage after: Genesis 681 / 705, NES 666 / 739, TurboGrafx-16 84 / 98, PS1 11 / 13, N64 47 / 47
- [x] PS1 collection: 12 games (Final Fantasy VII on 3 discs, Dragon Warrior VII on 2), all identified, all with covers, all start (headless); 11 of the 13 disc files have cheats (all but Dragon Warrior VII)
- [ ] Only Super Mario 64 played by hand; the rest of N64 is checked headless. Rumble / Transfer Pak only via the core options menu; gamepad analog input not yet tried with a real pad
- [ ] Run-ahead
- [ ] RetroAchievements (rcheevos)
- [ ] ROM hack auto-patching (IPS/BPS/UPS)
- [ ] Our own NES core, just for fun
