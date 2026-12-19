# Checks and builds the base firmware. Flashes nothing.
#   .\tools\build.ps1              host tests (twice: plain and with the UB sanitizer), then the ESP32 compile
#   -NoCompile                     host tests only
#   -BuildPath D:\somewhere        build folder (default: %TEMP%\noteflare-base-build, the one ota_push.ps1 sends)
#   -Cli C:\path\arduino-cli.exe   if arduino-cli isn't on PATH or in the Arduino IDE
param([switch]$NoCompile, [string]$BuildPath = (Join-Path $env:TEMP "noteflare-base-build"), [string]$Cli = "")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

& "$root\tests\run_tests.ps1"; if ($LASTEXITCODE) { throw "Host tests failed" }
& "$root\tests\run_tests.ps1" -Sanitize; if ($LASTEXITCODE) { throw "Host tests failed under the UB sanitizer" }
if ($NoCompile) { exit 0 }

if (-not $Cli) {
  $onPath = Get-Command arduino-cli -ErrorAction SilentlyContinue
  $ide = "C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
  $Cli = if ($onPath) { $onPath.Source } elseif (Test-Path $ide) { $ide } else { throw "arduino-cli not found: pass -Cli" }
}
$fqbn = "esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,UploadMode=cdc,FlashSize=4M,PSRAM=disabled,PartitionScheme=min_spiffs"
Write-Host "Compiling for the ESP32-S3 (a few minutes)..."
$ErrorActionPreference = "Continue"
$log = & $Cli compile --fqbn $fqbn --warnings default --build-path $BuildPath "$root\firmware\base_station" 2>&1
$code = $LASTEXITCODE
$log | Select-String "error|warning:|Sketch uses|Global variables" | ForEach-Object { Write-Host $_ }
if ($code) { throw "ESP32 compile failed" }
Write-Host "PASS. Image: $BuildPath\base_station.ino.bin"
