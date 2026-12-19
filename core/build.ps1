# CLion'un paketli MinGW gcc + CMake + Ninja araç zinciriyle derler.
# CLion'da: File > Open > core klasörü (CMakeLists.txt otomatik algılanır) da kullanılabilir.
$ErrorActionPreference = "Stop"
$clion = Get-ChildItem "$env:LOCALAPPDATA\Programs" -Directory -Filter "CLion*" -ErrorAction SilentlyContinue | Sort-Object Name -Descending | Select-Object -First 1
if (-not $clion) { $clion = Get-ChildItem "$env:ProgramFiles\JetBrains" -Directory -Filter "CLion*" -ErrorAction SilentlyContinue | Sort-Object Name -Descending | Select-Object -First 1 }
if (-not $clion) { throw "CLion bulunamadi. gcc PATH'te ise: cmake -S . -B build -G Ninja" }
$bin = Join-Path $clion.FullName "bin"
$env:PATH = "$bin\mingw\bin;$bin\cmake\win\x64\bin;$bin\ninja\win\x64;" + $env:PATH
Set-Location $PSScriptRoot
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc | Out-Host
cmake --build build | Out-Host
Write-Host "Derlendi: $PSScriptRoot\build\scooter.exe"
