# snapshot.ps1 - poor man's version control, until git is installed.
#
# WHY THIS EXISTS
# ---------------
# On 2 Nov 2026 DW-02 was working on firmware 1.12, broke on 1.13 and recovered
# on 1.14. The obvious next step -- flash 1.12 again and find which change did
# it -- was impossible: those versions existed only as binaries already
# overwritten on the devices. No history, nothing to diff, nothing to revert to.
#
# A real repository is the right answer and takes thirty seconds to create:
#
#     winget install --id Git.Git -e --source winget
#     git init; git add -A; git commit -m "baseline"
#
# This script is the stopgap for until that happens. It is strictly worse than
# git -- no diffs, no branches, no blame -- but it means a version you flashed
# still exists tomorrow.
#
# USAGE
#   .\tools\snapshot.ps1              archive the current source
#   .\tools\snapshot.ps1 -Note "scan disabled"
#
# Run it BEFORE each flash, so the archive matches what went onto the device.

param([string]$Note = "")

$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent

# Version comes from config.h, so the archive is named after the firmware it
# holds rather than a timestamp nobody can map back to a device.
$cfg = Get-Content (Join-Path $root "src\config.h") -Raw
if ($cfg -notmatch '#define\s+FIRMWARE_VERSION\s+"([^"]+)"') {
    Write-Error "Could not read FIRMWARE_VERSION from src/config.h"
}
$version = $Matches[1]

$stamp  = Get-Date -Format "yyMMdd-HHmm"
$suffix = if ($Note) { "-" + ($Note -replace '[^\w\-]', '_') } else { "" }
$outDir = Join-Path $root "snapshots"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$zip = Join-Path $outDir "$version-$stamp$suffix.zip"

if (Test-Path $zip) { Remove-Item $zip }

# src/ and the build config only. .pio is build output and would dwarf the rest.
$items = @(
    (Join-Path $root "src"),
    (Join-Path $root "platformio.ini")
)
Compress-Archive -Path $items -DestinationPath $zip

$size = [math]::Round((Get-Item $zip).Length / 1KB, 1)
Write-Host "snapshot: $zip  ($size KB)"
Write-Host "firmware $version$(if ($Note) { "  --  $Note" })"
