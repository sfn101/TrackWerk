# Puts the built-in sounds where the Synth Lab reads them: Documents\TrackWerk\Sounds\Built-in (specs/built-in-sounds.md).
# The indexes (*.sounds.txt) come from this folder; the banks are never in git (13-38 MB each), so they are copied from
# -From, by default the owner's folder. Copies, never moves; a bank already there is left alone.
#   powershell -ExecutionPolicy Bypass -File source/synthlab/sounds/install-sounds.ps1 [-From "H:\Semple Packs\sfzs"]
param([string]$From = "H:\Semple Packs\sfzs")
$ErrorActionPreference = "Stop"
$to = Join-Path ([Environment]::GetFolderPath("MyDocuments")) "TrackWerk\Sounds\Built-in"
New-Item -ItemType Directory -Force $to | Out-Null
Copy-Item (Join-Path $PSScriptRoot "*.sounds.txt") $to -Force
# Multi-instrument banks only: large single-instrument banks are never shipped.
$banks = "GeneralUser-GS\GeneralUser-GS.sf2", "MS_Basic-v2.0.0.sf3", "FF14-c3c6-fixed.sf2"
foreach ($b in $banks) {
    $src = Join-Path $From $b
    $dst = Join-Path $to (Split-Path $b -Leaf)
    if (Test-Path $dst) { continue }
    if (Test-Path $src) { Copy-Item $src $dst; "copied $b" } else { "not found: $src (its sounds stay unlisted)" }
}
# Synth data made from their sources (never in git): MELLOTRON's tapes, D500's samples and patches. Each script
# downloads its source at the pinned commit; a file already there is left alone.
$synths = @{ "mellotron-tapes.bin" = "mellotron\make-tapes.py"; "d500-data.bin" = "d500\make-data.py" }
foreach ($f in $synths.Keys) {
    if (Test-Path (Join-Path $to $f)) { continue }
    python (Join-Path $PSScriptRoot "..\candidates\$($synths[$f])") -o (Join-Path $to $f)
}
"Built-in sounds in $to"
