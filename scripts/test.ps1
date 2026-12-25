$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root 'dist'
New-Item -ItemType Directory -Force -Path $out | Out-Null
& "$env:ProgramFiles\Windhawk\Compiler\bin\clang++.exe" -fno-temp-file -std=c++23 -target x86_64-w64-mingw32 -static -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -DNTDDI_VERSION=0x0A000008 -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN "$root\tests\logic.cpp" -lws2_32 -luser32 -lgdi32 -lgdiplus -ldwmapi -lcomctl32 -o "$out\logic.exe"
if ($LASTEXITCODE) { throw 'Test build failed' }
& "$out\logic.exe"
if ($LASTEXITCODE) { throw 'Tests failed' }
'Logic checks passed'


