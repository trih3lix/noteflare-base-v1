# Builds and runs the PC-side tests: tests/test_*.cpp + firmware/base_station/src/*.cpp.
# Uses the first C++17 compiler it finds: g++, clang++, zig (python -m pip install ziglang) or MSVC cl.
#   .\tests\run_tests.ps1             exit code 0 = every test passed
#   .\tests\run_tests.ps1 -Sanitize   also trap undefined behaviour (not with cl)
param([ValidateSet("auto", "g++", "clang++", "zig", "cl")][string]$Compiler = "auto", [switch]$Sanitize)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$src  = @(Get-ChildItem "$PSScriptRoot\test_*.cpp") + @(Get-ChildItem "$root\firmware\base_station\src\*.cpp") |
        ForEach-Object { $_.FullName }
$exe  = Join-Path $env:TEMP "noteflare_v1_tests_$PID.exe"

function Have($n) { [bool](Get-Command $n -ErrorAction SilentlyContinue) }
function HaveZig { try { & python -m ziglang version *> $null; $LASTEXITCODE -eq 0 } catch { $false } }
if ($Compiler -eq "auto") {
  $Compiler = if (Have "g++") { "g++" } elseif (Have "clang++") { "clang++" } elseif (HaveZig) { "zig" } elseif (Have "cl") { "cl" } else { "" }
  if (-not $Compiler) { Write-Host "No C++ compiler found. Install one, e.g.  python -m pip install ziglang"; exit 2 }
}
Write-Host "Host tests with $Compiler$(if ($Sanitize) { ' + UB sanitizer' })"
$flags = @("-std=c++17", "-O1", "-Wall", "-Wextra", "-o", $exe)
if ($Sanitize -and $Compiler -ne "cl") { $flags += @("-fsanitize=undefined", "-fsanitize-trap=undefined") }
$ErrorActionPreference = "Continue"   # warnings arrive on stderr
switch ($Compiler) {
  "g++"     { & g++ @flags @src }
  "clang++" { & clang++ @flags @src }
  "zig"     { & python -m ziglang c++ @flags @src }
  "cl"      { & cl /nologo /std:c++17 /EHsc /O1 "/Fe:$exe" @src }
}
if ($LASTEXITCODE) { Write-Host "TEST BUILD FAILED"; exit 1 }
& $exe
$code = $LASTEXITCODE
Remove-Item $exe, ($exe -replace '\.exe$', '.pdb') -ErrorAction SilentlyContinue
exit $code
