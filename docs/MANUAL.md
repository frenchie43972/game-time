# Game Time user manual

Game Time plays games from classic consoles on Windows: NES, SNES, Nintendo 64, PlayStation, TurboGrafx-16 and TurboGrafx-CD, Sega Genesis, Sega CD, Master System, Game Gear, and Neo Geo. You bring the games (and, for some systems, a BIOS file from your own console); Game Time finds them, names them, shows their box art, and plays them with save states, rewind, cheats and picture filters.

Press **F1** in the library, or click **?** in the top bar, to open this manual inside the app. The Help page also lists your current controls, including any you have changed.

## Contents

1. Getting started
2. The library
3. Playing a game
4. Controls
5. Save states and battery saves
6. Fast-forward and rewind
7. Cheats and memory search
8. Picture: scaling and filters
9. Game settings and core options
10. Couch mode
11. Gamepads
12. Changing the controls
13. Settings
14. Where your files are kept
15. Troubleshooting

## 1. Getting started

**Emulator cores.** Each system is played by an emulator "core" (a DLL in the `cores` folder next to `GameTime.exe`). They come with Game Time. If none are found, the library says so.

| System | Core | BIOS needed |
|---|---|---|
| NES | Mesen | none |
| SNES | Snes9x | none |
| Nintendo 64 | Mupen64Plus-Next | none |
| Genesis, Master System, Game Gear | Genesis Plus GX | none |
| Sega CD | Genesis Plus GX | `bios_CD_U.bin` (or `_E`, `_J`) |
| TurboGrafx-16 | Beetle PCE Fast | none |
| TurboGrafx-CD | Beetle PCE Fast | `syscard3.pce` |
| PlayStation | SwanStation | `scph5501.bin` (or 5500, 5502, 1001) |
| Neo Geo | FinalBurn Neo | `neogeo.zip` |

**BIOS files.** Go to **Settings → BIOS files** and click **Add BIOS files…**. Game Time checks each file and renames known good dumps to the name the core expects. A system whose BIOS is missing shows it there, and its games say why they won't start.

**Add your games.** Click **Add ROM folder…** in the library (or **Settings → Game folders → Add folder…**) and choose the folder that holds your games. Subfolders are included. Game Time scans the folder, names each game from the No-Intro and Redump databases, and downloads its box art. The first scan also downloads the game databases and libretro's cheat collection, so it needs an internet connection once.

Games can be loose files or inside `.zip` and `.7z` files. A zipped game is unpacked when you play it and kept for next time (the oldest unpacked games are removed once they pass 8 GB).

## 2. The library

- **Systems** are listed on the left (in a menu behind ☰ on a narrow window), with how many games each has. **All games**, **Favorites** and **Recently played** are at the top.
- **Search** with the box in the top bar: it matches titles as you type.
- **Box art** appears for every game the cover collection has. Games without a cover show their title on a coloured tile.
- **Select** a game to see its details: system, region, database name, file, how long you have played it and when. From there you can **Play**, mark it as a **favorite** (star), open its **Game settings**, or **Show in folder**.
- **Play** a game by double-clicking it, selecting it and pressing **Enter**, or clicking **Play**.
- **Open game file…** plays a single file without adding a folder. You can also drag a game file onto the window.
- **Rescan** (Settings → Game folders) picks up new and removed files. Game Time also checks for changes each time it starts.

Playtime only counts while a game is running and not paused.

## 3. Playing a game

When a game starts it fills the window. Press **Esc** to go back to the library; the game's battery save (if it has one) is written first.

**Multi-disc games** (PlayStation, Sega CD): keep each disc as its own file with "(Disc 1)", "(Disc 2)" and so on in the name (zipped is fine). Game Time lists the game once and starts it with every disc loaded. Press **F8** to change to the next disc when the game asks. Your memory card is shared by all the discs. An `.m3u` file listing the discs, one per line, also works.

**Nintendo 64.** The N64 has an analog stick and four yellow C buttons:

- The **arrow keys** push the analog stick (on a gamepad, the left stick works directly).
- **I / J / K / L** are C-up, C-left, C-down and C-right (on a gamepad, the right stick).
- N64 **A** is **Z**, N64 **B** is **A**, the **Z trigger** is **E**, **L / R** are **Q / W**, and **Start** is **Enter**.

## 4. Controls

These are the default controls. Every one can be changed (see section 12), and the Help page shows the ones you are actually using.

| Controller | Keyboard | Gamepad |
|---|---|---|
| D-pad | Arrow keys | D-pad or left stick |
| B / A | Z / X | A / B (bottom / right) |
| Y / X | A / S | X / Y (left / top) |
| L / R | Q / W | LB / RB |
| L2 / R2 | E / R | LT / RT |
| Start / Select | Enter / Shift | Start / Back |
| Right stick (N64 C buttons) | I / J / K / L | Right stick |

**Hotkeys** work while a game is running. On a gamepad, hold **Back** and press the button shown.

| Hotkey | Keyboard | Gamepad (Back +) |
|---|---|---|
| Save state | F2 | Y |
| Load state | F4 | X |
| Previous / next state slot | F6 / F7 | D-pad left / right |
| Fast-forward (hold) | Tab | RB |
| Rewind (hold) | Backspace | LB |
| Pause | P | A |
| Game settings menu | F10 | B |
| Next disc | F8 | D-pad down |
| Cheats | F9 | none |
| Scaling mode | F3 | none |
| Full screen | F11 or Alt+Enter | D-pad up |
| Reset the game | Ctrl+R | none |
| Back to the library | Esc | Start |

**Leaving a game.** Esc (or Back + Start) asks **Leave game?** with three choices: **Save state and leave** (saves to the current slot first), **Leave**, or **Cancel**. Your in-game save is always kept. To go straight back without the question, turn off **Settings → Controls → Ask before leaving a game**.

In the library: **F1** opens this manual, **F12** opens couch mode.

## 5. Save states and battery saves

**Battery saves** are the game's own saves (a cartridge's save memory, a PlayStation memory card). Game Time keeps them automatically: save in the game as you normally would.

**Save states** capture the whole game at any moment, so you can return to exactly that point.

- **F2** saves to the current slot, **F4** loads it.
- There are 10 slots (0 to 9). **F6** and **F7** change slot; the slot number is shown briefly.
- The game settings menu (**F10**) shows each slot with a picture of when it was saved.

A save state belongs to the core that made it: keep playing a game in the same core to use its states.

## 6. Fast-forward and rewind

- **Hold Tab** to run the game at 4× speed (sound is muted while fast-forwarding).
- **Hold Backspace** to rewind: the game runs backwards for as long as you hold it, then carries on from there. It's easiest to see in action, for example jump and rewind the jump.

Rewind is on by default and keeps 20 seconds. Change it in **Settings → Rewind** (on/off and how far back), or per game in its game settings. Rewinding uses memory; a longer length uses more. A few cores can't save states (or can only save them once the game has fully started); Game Time says when rewind isn't available, and N64 rewind starts working a few seconds into the game.

## 7. Cheats and memory search

Press **F9** in a game to open the cheat menu. The game pauses while it's open.

**Ready-made cheats.** The first time you play a game, Game Time looks it up in libretro's cheat collection and adds its cheats to the menu, **all switched off**. A message says how many it found. Turn any of them on with its switch, and off again the same way. A few games libretro's collection doesn't cover (SaGa Frontier and SaGa Frontier 2) get cheats that come with Game Time instead.

**Adding a code.** Click **Add cheat**, give it a name and type the code. Game Genie, GameShark, Action Replay and raw codes all work: the core decodes them. Several codes for one cheat go on one line joined with `+`, or one per line.

Codes are made for one system: a GameShark code like `8111A7C4 03E7` only works on N64 and PlayStation games. If you type one into, say, an NES game, Game Time says so and tells you what that system uses instead (NES: Game Genie codes like `SZVXASVK`, or RAM codes like `RAM:066D=FF`).

**Importing a .cht file.** Click **Import .cht…** to add cheats from a libretro `.cht` file. Duplicates are skipped.

Cheats are saved per game. They all switch off when you leave the game, so every game starts clean: open F9 and switch on the ones you want.

**What a cheat does isn't always visible right away.** "Infinite Rupee" in The Legend of Zelda, for example, stops rupees from going down when you spend them; it doesn't add any. Try spending some to see it work.

**Tip:** some games check their own ROM when they start (Sonic the Hedgehog on Genesis is one) and show a red or blank screen if a Game Genie code is already on. Start the game first, then turn the cheat on after the title screen.

**Memory search** finds where a game keeps a number, like lives, health or money, and turns it into a cheat:

1. On the **Memory search** tab, click **Start 8-bit search** (numbers up to 255) or **Start 16-bit search** (bigger numbers).
2. Close the menu and play until the number changes (lose a life, for example).
3. Open the menu again and keep only the addresses that changed the same way: **Decreased**, **Increased**, **Changed**, **Unchanged**, or **Equal to value** (type the number shown on screen).
4. Repeat steps 2 and 3 until only a few addresses are left.
5. Click one to make a cheat that holds it at a value you choose.

Some cores don't give access to the system's memory; the tab says so for those games.

## 8. Picture: scaling and filters

**Scaling** (Settings → Video, or **F3** in a game to switch):

- **Whole-number scaling** makes every game pixel the same size, so the picture stays sharp and even. There may be borders around it.
- **Fit to window** fills as much of the window as possible at the right shape.
- **Stretch** fills the whole window, distorting the shape.

**Picture filter** (Settings → Video) makes the picture look like an old TV:

- **Scanlines** adds the thin dark lines between rows that old TVs showed.
- **CRT** adds scanlines, a slightly curved screen, a soft glow and the fine colour mask of a tube TV.

What to look for: start a game, then switch the filter and compare. The effect is subtle in a small window; it looks best full screen with whole-number scaling at 3× or larger. Any game can have its own filter (section 9).

**Full screen:** F11 or Alt+Enter. **Settings → Video → Full screen when a game starts** does it automatically and goes back to a window when you return to the library.

## 9. Game settings and core options

Each game can have its own settings that override the global ones: scaling, picture filter, rewind on/off and rewind length. Open them from the game's details panel (**Game settings**) or in a game with **F10** → **This game's settings**. Turn on **Use global settings for this game** to go back.

**Core options** (F10 → Core options) are the emulator's own settings for this game, such as the N64 renderer's resolution, Rumble Pak or Transfer Pak, or PlayStation rendering options. They are saved per game. Some need the game to be restarted (Ctrl+R) to take effect.

The **F10 menu** also has **Resume**, **Save state** and **Load state** for the current slot, and **Back to library**.

## 10. Couch mode

Couch mode is a full-screen library for playing from the sofa with a gamepad or the arrow keys. Open it with **F12**, the 🎮 button in the top bar, or **Start** on a gamepad.

- **A / Enter** plays the selected game.
- **B / Esc** leaves couch mode.
- **LB / RB** (or **Page Up / Page Down**) change shelf: All, Favorites, Recently played and each system.
- **Y / F** marks a favorite.

## 11. Gamepads

Gamepads are optional. Plug one in at any time (Xbox, PlayStation, Switch Pro and most other USB or Bluetooth pads work). The first pad is player 1 and the second player 2. In the library and menus, the pad moves the selection: A chooses, B goes back.

On a pad, hotkeys need **Back** held (Select, Share or View, depending on the pad), so normal play never triggers them by accident. Holding Back and pressing Start returns to the library.

## 12. Changing the controls

Yes: every button and hotkey can be changed, for the keyboard and for gamepads.

1. Go to **Settings → Controls**.
2. Click the binding you want to change (in the Keyboard or Gamepad column).
3. Press the new key or pad button.

Right-click a binding to clear it. **Restore default controls** puts everything back. If a key is already used by another action, Game Time moves it to the new one and the old action is left without it. Your controls are saved and apply to every game.

## 13. Settings

- **Game folders:** the folders Game Time scans, with **Add folder…**, **Remove**, **Rescan**, and **Update game databases** (downloads the latest databases and renames games from them).
- **Video:** scaling, picture filter, full screen when a game starts.
- **Audio:** volume.
- **Rewind:** on/off and how far back.
- **Controls:** see section 12.
- **BIOS files:** which BIOS each system needs, whether it's there and correct, **Add BIOS files…** and **Open BIOS folder**.
- **Storage:** where Game Time keeps your data, with **Open folder**.

## 14. Where your files are kept

Everything Game Time creates is in `%APPDATA%\GameTime` (Settings → Storage → **Open folder**):

| Folder or file | What it holds |
|---|---|
| `saves` | Battery saves |
| `states` | Save states |
| `cheats` | Your cheats, per game |
| `bios` | BIOS files |
| `thumbnails` | Downloaded box art |
| `database` | The game databases |
| `cheat-library` | libretro's cheat collection |
| `cache\unpacked` | Zipped games that have been unpacked |
| `overrides` | Per-game settings |
| `gametime.db` | The library: games, favorites, playtime |
| `settings.ini` | Settings and controls |

Your game files are never changed or moved.

## 15. Troubleshooting

**A game won't start.** If it says a BIOS is missing, add it in Settings → BIOS files. If the file is a bad dump or for a system Game Time doesn't support, it says it couldn't load the game.

**A game shows its file name instead of its title.** It isn't in the game databases (common for hacks, translations, homebrew and unlicensed games). It still plays.

**A game has no box art.** The cover collection doesn't have it, which is common for unlicensed and homebrew games.

**No sound.** Check Settings → Audio → Volume and that the game isn't fast-forwarding (Tab) or paused (P).

**A cheat gives a red or blank screen.** Turn it off, reset (Ctrl+R), and turn it on after the title screen (section 7).

**Rewind isn't available.** The core can't save states for this game, or the states are too large. N64 rewind starts a few seconds after the game boots.

**The picture looks blurry.** Use whole-number scaling (F3) or a larger window.
