<#
.SYNOPSIS
    Checks that every game in a folder starts and shows a picture with a core.

.DESCRIPTION
    Runs tools\romcheck on each game (one process per game, so a crash only
    affects that game) and writes a CSV report: file, result, frames, colors, message.
    result is ok, blank (only ever one color on screen), loadfail, crash or timeout.

.EXAMPLE
    .\scripts\check-roms.ps1 -Core genesis_plus_gx -Folder "D:\Games\Genesis" -Extensions gen,md,smd,bin
#>
param(
    [Parameter(Mandatory)] [string]$Core,
    [Parameter(Mandatory)] [string]$Folder,
    [string[]]$Extensions = @('*'),
    [int]$Frames = 1200,
    [int]$TimeoutSeconds = 60,
    [string]$Report = "romcheck-report.csv"
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $root 'build\debug\bin\romcheck.exe'
$dll = Join-Path $root "cores\${Core}_libretro.dll"
if (-not (Test-Path $exe)) { throw "Build first: $exe not found" }
if (-not (Test-Path $dll)) { throw "Core not found: $dll (run scripts\get-cores.ps1)" }
$env:PATH = "C:\Qt\6.8.3\msvc2022_64\bin;$env:PATH"

$files = Get-ChildItem -LiteralPath $Folder -Recurse -File |
    Where-Object { $Extensions -contains '*' -or $Extensions -contains $_.Extension.TrimStart('.').ToLower() } |
    Sort-Object FullName
$rows = New-Object System.Collections.Generic.List[object]
$i = 0
foreach ($f in $files) {
    $i++
    $psi = New-Object System.Diagnostics.ProcessStartInfo $exe
    $psi.Arguments = "`"$dll`" `"$($f.FullName)`" $Frames"
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.CreateNoWindow = $true
    $p = [System.Diagnostics.Process]::Start($psi)
    $outTask = $p.StandardOutput.ReadToEndAsync()
    $null = $p.StandardError.ReadToEndAsync()
    if (-not $p.WaitForExit($TimeoutSeconds * 1000)) {
        $p.Kill(); $result = 'timeout'; $frames = 0; $colors = 0; $msg = ''
    } else {
        $line = ($outTask.Result -split "`n" | Where-Object { $_ -match '^(ok|blank|loadfail) ' } | Select-Object -Last 1)
        if ($line) {
            $parts = $line.Trim() -split ' ', 4
            $result = $parts[0]; $frames = [int]$parts[1]; $colors = [int]$parts[2]
            $msg = if ($parts.Count -gt 3) { $parts[3] } else { '' }
        } else {
            $result = 'crash'; $frames = 0; $colors = 0; $msg = ('exit 0x{0:X8}' -f $p.ExitCode)
        }
    }
    $rows.Add([pscustomobject]@{ File = $f.Name; Result = $result; Frames = $frames; Colors = $colors; Message = $msg })
    if ($result -ne 'ok') { Write-Host ("[{0}/{1}] {2}: {3} {4}" -f $i, $files.Count, $result, $f.Name, $msg) }
    elseif ($i % 50 -eq 0) { Write-Host "[$i/$($files.Count)] ..." }
}
$rows | Export-Csv -NoTypeInformation -Encoding UTF8 $Report
$rows | Group-Object Result | ForEach-Object { "{0,-9} {1}" -f $_.Name, $_.Count }
