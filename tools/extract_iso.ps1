# Extract the retail disc (Drakengard 2 USA, SLUS-21373) into game/ on Windows.
# Counterpart of extract_iso.sh: mounts the ISO with the built-in image mounter
# and copies its contents.
# usage: powershell -File tools/extract_iso.ps1 "X:\path\Drakengard 2 (USA).iso"
param([Parameter(Mandatory = $true)][string]$Iso)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$dest = Join-Path $root "game"
$isoPath = (Resolve-Path -LiteralPath $Iso).Path
$image = Mount-DiskImage -ImagePath $isoPath -PassThru
try {
    $letter = ($image | Get-Volume).DriveLetter
    if (-not $letter) { throw "ISO mounted but no drive letter was assigned" }
    robocopy "${letter}:\" $dest /E /NFL /NDL /NJH /NJS /R:1 /W:1 | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "robocopy failed with exit code $LASTEXITCODE" }
} finally {
    Dismount-DiskImage -ImagePath $isoPath | Out-Null
}
# Files copied off an ISO are read-only; the runtime keeps its memory card next to the ELF.
attrib -R "$dest\*" /S /D
$expected = "17B982EE72C7FF7D922D05576555C5C0DD0AEBB6"
$actual = (Get-FileHash -LiteralPath (Join-Path $dest "SLUS_213.73") -Algorithm SHA1).Hash
if ($actual -eq $expected) { "SLUS_213.73 OK" }
else {
    # The port is made for one release: another one's code is not what config/ maps.
    Write-Error "SLUS_213.73 sha1 $actual is not $expected: this is not the US release the port is made for"
    exit 1
}
