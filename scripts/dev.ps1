<#
.SYNOPSIS
    Build, test, or run Game Time from any PowerShell window.

.EXAMPLE
    .\scripts\dev.ps1 build            # configure + build (debug)
    .\scripts\dev.ps1 test             # build + run unit tests
    .\scripts\dev.ps1 run              # build + launch the app
    .\scripts\dev.ps1 run -Preset release
    .\scripts\dev.ps1 run --probe-core cores\mesen_libretro.dll
#>
[CmdletBinding(PositionalBinding = $false)]
param(
    [Parameter(Position = 0)]
    [ValidateSet('build', 'test', 'run', 'clean')]
    [string]$Command = 'build',
    [ValidateSet('debug', 'release')]
    [string]$Preset = 'debug',
    [Parameter(ValueFromRemainingArguments)]
    [string[]]$AppArgs
)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$qtBin = 'C:\Qt\6.8.3\msvc2022_64\bin'

# Load the MSVC x64 environment (cl, cmake, ninja) into this PowerShell session once.
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vsPath = & $vswhere -latest -version '[17.0,18.0)' -products * `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vsPath) { throw 'Visual Studio 2022 C++ build tools not found. See docs/SETUP.md.' }
    $vcvars = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'
    $env:PATH = "$(Split-Path $vswhere);$env:PATH"   # vcvars64.bat looks for vswhere on PATH
    cmd /c "`"$vcvars`" >nul 2>&1 && set" | ForEach-Object {
        if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
    }
}
$env:PATH = "$qtBin;$env:PATH"

Push-Location $root
try {
    if ($Command -eq 'clean') { Remove-Item -Recurse -Force "build\$Preset" -ErrorAction SilentlyContinue; return }

    if (-not (Test-Path "build\$Preset\build.ninja")) { cmake --preset $Preset; if ($LASTEXITCODE) { exit $LASTEXITCODE } }
    cmake --build --preset $Preset; if ($LASTEXITCODE) { exit $LASTEXITCODE }

    switch ($Command) {
        'test' { ctest --preset $Preset; exit $LASTEXITCODE }
        'run'  { & "build\$Preset\bin\GameTime.exe" @AppArgs; exit $LASTEXITCODE }
    }
}
finally { Pop-Location }
