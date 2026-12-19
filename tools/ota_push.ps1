# Build the base station firmware and send it over Wi-Fi (no USB). The base must have been
# flashed once over USB with the "Minimal SPIFFS (1.9MB APP with OTA)" partition scheme.
#
#   .\tools\ota_push.ps1                          build and update the base at noteflare.local
#   -Address 192.168.1.40                         if noteflare.local doesn't resolve
#   -Pin 1234                                     the settings PIN (v1.7: updates need one; set it on the page first)
#   -NoBuild                                      send what's already in the build folder
#   -Cli C:\path\to\arduino-cli.exe               if arduino-cli isn't on PATH or in the Arduino IDE
param([string]$Address = "noteflare.local", [string]$Pin = "", [switch]$NoBuild, [string]$Cli = "")
$ErrorActionPreference = "Stop"
if (-not $Cli) {
  $onPath = Get-Command arduino-cli -ErrorAction SilentlyContinue
  $ide = "C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
  $Cli = if ($onPath) { $onPath.Source } elseif (Test-Path $ide) { $ide } else { throw "arduino-cli not found: pass -Cli" }
}
$sketch = Join-Path (Split-Path $PSScriptRoot) "firmware\base_station"
$fqbn   = "esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,UploadMode=cdc,FlashSize=4M,PSRAM=disabled,PartitionScheme=min_spiffs"
$out    = Join-Path $env:TEMP "noteflare-base-build"

if (-not $NoBuild) {
  Write-Host "Building..."
  & $Cli compile --fqbn $fqbn --build-path $out $sketch | Select-String "error|Sketch uses"
  if ($LASTEXITCODE) { throw "Build failed" }
}
$pinHeader = if ($Pin) { @("-H", "X-NoteFlare-Pin: $Pin") } else { @() }
# v1.7 reads the PIN from the header; a v1.6 base being updated to v1.7 only reads it from the address
$q = if ($Pin) { "?pin=$([uri]::EscapeDataString($Pin))" } else { "" }
$r = curl.exe -s -S --max-time 120 -H "X-NoteFlare: 1" @pinHeader -F "file=@$out/base_station.ino.bin" "http://$Address/api/ota/base$q"
Write-Host $r
if ($r -match '"error":"[^"]' -or $r -match '"locked":true' -or -not $r) { throw "Rejected: $r" }
Write-Host "Base updating; waiting for it to come back..."
Start-Sleep 15
for ($i = 0; $i -lt 20; $i++) {
  try { $s = Invoke-RestMethod "http://$Address/api/status" -TimeoutSec 3; Write-Host "Base is back: v$($s.version)"; break } catch { Start-Sleep 3 }
}
