$ErrorActionPreference = 'Stop'
$dest = Join-Path $PSScriptRoot 'esptool.exe'
if (Test-Path $dest) { Write-Host 'esptool.exe already exists; not replacing.'; exit 0 }
$zip = Join-Path $env:TEMP ([Guid]::NewGuid().ToString()+'.zip')
$dir = Join-Path $env:TEMP ([Guid]::NewGuid().ToString())
try {
    Invoke-WebRequest -UseBasicParsing -Uri 'https://github.com/espressif/esptool/releases/download/v4.9.0/esptool-v4.9.0-windows-amd64.zip' -OutFile $zip
    $expected='8e66e686341eddf8c56f4df77288098680c6251e6d98750992798a5f4e87354b'
    if ((Get-FileHash $zip -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected) { throw 'SHA256 mismatch' }
    Expand-Archive -LiteralPath $zip -DestinationPath $dir
    Copy-Item (Join-Path $dir 'esptool-windows-amd64\esptool.exe') $dest
    Write-Host 'Verified esptool v4.9.0 ready.'
} finally {
    if (Test-Path $zip) { Remove-Item $zip -Force }
    if (Test-Path $dir) { Remove-Item $dir -Recurse -Force }
}
