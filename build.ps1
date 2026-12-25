# Build IAP + APP and merge them into meihua_full.hex (for the first WCH-Link flash)
# Usage:  powershell -ExecutionPolicy Bypass -File build.ps1 [clean]
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$make = 'C:\MounRiver\MounRiver_Studio\toolchain\Build Tools\bin\make.exe'

foreach ($p in 'iap', 'app') {
    Push-Location (Join-Path $root $p)
    try {
        if ($args -contains 'clean') { & $make clean }
        & $make
        if ($LASTEXITCODE -ne 0) { throw "$p build failed" }
    } finally { Pop-Location }
}

# Merge: IAP (0x0000) without its EOF record + APP (0x1000)
$iapHex = Join-Path $root 'iap\build\meihua_iap.hex'
$appHex = Join-Path $root 'app\build\meihua_app.hex'
$iap = @([System.IO.File]::ReadAllLines($iapHex))
$app = @([System.IO.File]::ReadAllLines($appHex))
if ($iap[$iap.Count - 1] -ne ':00000001FF') { throw 'IAP hex does not end with an EOF record' }
$out = Join-Path $root 'meihua_full.hex'
[System.IO.File]::WriteAllLines($out, [string[]]($iap[0..($iap.Count - 2)] + $app))
Write-Host "OK -> $out"
Write-Host "  first flash (WCH-Link):  meihua_full.hex"
Write-Host "  USB update (WCHMcuIAP):  app\build\meihua_app.bin"
