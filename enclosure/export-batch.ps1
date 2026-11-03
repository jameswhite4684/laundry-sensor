# Export lid + bottom STLs for a range of unit IDs, without editing the .scad.
#
# Six units means twelve exports by hand, each one a chance to slice DW-03's lid
# against DW-04's bottom. This loop removes that.
#
#   .\export-batch.ps1                 # units 01..06
#   .\export-batch.ps1 -From 3 -To 3   # just DW-03
#
# The plug carries no ID, so it is exported once and any plug fits any case.

param(
    [int]$From = 1,
    [int]$To   = 6,
    [string]$OpenScad = "C:\Program Files\OpenSCAD\openscad.exe",
    [string]$OutDir   = "stl"
)

$ErrorActionPreference = "Stop"
$scadFile = Join-Path $PSScriptRoot "dw-case.scad"

if (-not (Test-Path $OpenScad)) {
    Write-Error "OpenSCAD not found at '$OpenScad'. Pass -OpenScad with the real path."
}
if (-not (Test-Path $scadFile)) {
    Write-Error "dw-case.scad not found next to this script."
}

$outPath = Join-Path $PSScriptRoot $OutDir
New-Item -ItemType Directory -Force -Path $outPath | Out-Null

foreach ($n in $From..$To) {
    $id = "{0:00}" -f $n
    foreach ($part in @("bottom", "lid")) {
        $stl = Join-Path $outPath "DW-$id-$part.stl"
        Write-Host "  DW-$id  $part"
        & $OpenScad -o $stl -D "part=`"$part`"" -D "unit_id=`"$id`"" $scadFile
        if ($LASTEXITCODE -ne 0) { Write-Error "OpenSCAD failed on DW-$id $part" }
    }
}

# Plug last, once. No ID on it.
$stl = Join-Path $outPath "plug.stl"
Write-Host "  plug (shared)"
& $OpenScad -o $stl -D "part=`"plug`"" $scadFile
if ($LASTEXITCODE -ne 0) { Write-Error "OpenSCAD failed on the plug" }

Write-Host ""
Write-Host "Done -> $outPath"
Write-Host "Slice each unit's lid and bottom TOGETHER. Mixing IDs across a pair"
Write-Host "is the mistake this script exists to prevent."
