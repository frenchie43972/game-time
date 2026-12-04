# Development setup (Windows)

These are the only tools installed on the machine. Everything else (SDL3, SQLite, etc.) is downloaded by CMake into the `build/` folder.

| Tool | Version | Location | Remove with |
|---|---|---|---|
| VS 2022 Build Tools, C++ workload (includes MSVC, Windows SDK, CMake, Ninja) | 17.14 | `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools` | Visual Studio Installer |
| Qt (msvc2022_64 kit + qtshadertools) | 6.8.3 LTS | `C:\Qt\6.8.3\msvc2022_64` | Delete `C:\Qt` |
| aqtinstall (only used to download Qt) | 3.3.0 | `%LOCALAPPDATA%\GameTimeTools\aqt-venv` | Delete the folder |

## Reinstalling from scratch

```powershell
winget install --id Microsoft.VisualStudio.2022.BuildTools --exact --source winget --override "--wait --passive --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

```powershell
python -m venv "$env:LOCALAPPDATA\GameTimeTools\aqt-venv"; & "$env:LOCALAPPDATA\GameTimeTools\aqt-venv\Scripts\pip.exe" install aqtinstall
```

```powershell
& "$env:LOCALAPPDATA\GameTimeTools\aqt-venv\Scripts\aqt.exe" install-qt windows desktop 6.8.3 win64_msvc2022_64 -m qtshadertools -O C:\Qt
```

> **Why Qt 6.8 and not 6.11+:** Qt changed its download repository layout starting with 6.9/6.10, and aqtinstall 3.3.0 can't read the new layout yet. 6.8 LTS has everything this project needs. Upgrade later through the official Qt installer or a newer aqtinstall.

## Building

From any PowerShell window in the repo (the script loads the MSVC environment itself):

```powershell
.\scripts\dev.ps1 build
```

```powershell
.\scripts\dev.ps1 test
```

```powershell
.\scripts\dev.ps1 run
```

Add `-Preset release` for an optimized build. To check a core DLL: `.\scripts\dev.ps1 run --probe-core path\to\core.dll`.

## Emulator cores

```powershell
.\scripts\get-cores.ps1
```

Downloads the cores from the libretro buildbot into `cores/` (gitignored). Add `-Force` to update them.

## Checking a game collection

Two developer tools are built alongside the app (`build\debug\bin`):

- **Do the games start?** `scripts\check-roms.ps1` runs every game in a folder with a core, headless and as fast as possible, and writes a CSV of the ones that fail to load, crash or stay blank. Zips and 7z files are unpacked first, and OpenGL cores (N64) get an offscreen context.

  ```powershell
  .\scripts\check-roms.ps1 -Core mupen64plus_next -Folder "D:\Games\N64" -Extensions zip,z64,v64,n64
  ```

- **Which games have cheats?** `cheatcoverage` uses the app's own matching to count, per system, the library games that get cheats from the cheat library, and can list the ones that don't:

  ```powershell
  .\build\debug\bin\cheatcoverage.exe "$env:APPDATA\GameTime\gametime.db" "$env:APPDATA\GameTime\cheat-library" unmatched.txt
  ```

## Not needed for playing

Once the app is built and deployed (`windeployqt`), the output folder is self-contained. The tools above are only needed to keep developing.
