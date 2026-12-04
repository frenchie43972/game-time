<#
.SYNOPSIS
    Downloads the emulator cores Game Time uses into the repo's cores\ folder.

.DESCRIPTION
    Cores come from the libretro nightly buildbot (Windows x64). Existing cores
    are skipped unless -Force is given.

.EXAMPLE
    .\scripts\get-cores.ps1
    .\scripts\get-cores.ps1 -Force
#>
param([switch]$Force)

$ErrorActionPreference = 'Stop'
$cores = @(
    'mesen',             # NES
    'snes9x',            # SNES
    'genesis_plus_gx',   # Genesis, Sega CD, Master System, Game Gear
    'mednafen_pce_fast', # TurboGrafx-16 / CD
    'swanstation',       # PlayStation
    'fbneo',             # Neo Geo
    'mupen64plus_next'   # Nintendo 64
)
$dest = Join-Path (Split-Path $PSScriptRoot -Parent) 'cores'
New-Item -ItemType Directory -Force $dest | Out-Null
$tmp = Join-Path ([IO.Path]::GetTempPath()) "gametime-cores-$PID"
New-Item -ItemType Directory -Force $tmp | Out-Null

try {
    foreach ($core in $cores) {
        $dll = "${core}_libretro.dll"
        if ((Test-Path (Join-Path $dest $dll)) -and -not $Force) {
            Write-Host "have  $dll"
            continue
        }
        $zip = Join-Path $tmp "$core.zip"
        Invoke-WebRequest "https://buildbot.libretro.com/nightly/windows/x86_64/latest/$dll.zip" -OutFile $zip -UseBasicParsing
        Expand-Archive $zip -DestinationPath (Join-Path $tmp $core) -Force
        Copy-Item (Join-Path $tmp "$core\$dll") $dest -Force
        Write-Host "got   $dll"
    }
} finally {
    Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
}
