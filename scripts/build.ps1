# Compiles windhawk-dns-switcher.wh.cpp with the toolchain Windhawk ships.
#   powershell -ExecutionPolicy Bypass -File scripts\build.ps1
# Output: dist\windhawk-dns-switcher.wh.cpp (the file Windhawk installs) and dist\windhawk-dns-switcher.dll
$ErrorActionPreference = 'Stop'
$PSNativeCommandArgumentPassing = 'Legacy'

$root = Split-Path -Parent $PSScriptRoot
$compiler = Join-Path $env:ProgramFiles 'Windhawk\Compiler'
$clang = Join-Path $compiler 'bin\clang++.exe'
if (-not (Test-Path $clang)) { throw "Windhawk compiler not found at $clang" }

# The mod calls the engine's Wh_* API, which lives in windhawk.dll: the import library that makes
# those calls resolve comes with the engine, and its path is in windhawk.ini.
$iniPath = Join-Path $env:ProgramFiles 'Windhawk\windhawk.ini'
$iniText = [IO.File]::ReadAllText($iniPath)
$engineLib = Join-Path (Join-Path $env:ProgramFiles ('Windhawk\' + (
    [regex]::Match($iniText, '(?m)^EnginePath=(.+)$').Groups[1].Value.Trim()))) '64\windhawk.lib'
if (-not (Test-Path $engineLib)) { throw "windhawk.lib not found at $engineLib" }

$source = Join-Path $root 'windhawk-dns-switcher.wh.cpp'
$modId = (Select-String -Path $source -Pattern '^// @id\s+([a-z0-9-]+)\s*$').Matches.Groups[1].Value
if (!$modId -or (Split-Path $source -Leaf) -ne "$modId.wh.cpp") { throw 'Mod ID must match the source filename' }
$version = (Select-String -Path $source -Pattern '^// @version\s+(\S+)').Matches.Groups[1].Value
if (!$version) { throw 'Missing mod version' }
$dist = Join-Path $root 'dist'
New-Item -ItemType Directory -Force -Path $dist | Out-Null

$flags = @(
    '-x', 'c++', '-std=c++23', '-target', 'x86_64-w64-mingw32',
    '-DUNICODE', '-D_UNICODE', '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00',
    '-D_WIN32_IE=0x0A00', '-DNTDDI_VERSION=0x0A000008', '-D__USE_MINGW_ANSI_STDIO=0',
    # No -DWH_EDITING: that one is for the editor's language server, and it stubs Wh_Log out and
    # leaves the mod id as the placeholder. A library the engine loads needs both real.
    '-DWH_MOD', ('-DWH_MOD_ID=L\"local@' + $modId + '\"'), ('-DWH_MOD_VERSION=L\"' + $version + '\"'), '-DWIN32_LEAN_AND_MEAN',
    "-I$(Join-Path $compiler 'include')",
    "-L$(Join-Path $compiler 'x86_64-w64-mingw32\lib')",
    '-include', 'windhawk_api.h',
    '-Wno-pragma-pack', '-Wno-pragma-system-header-outside-header',
    '-O2', '-shared', '-Wl,--export-all-symbols'
)
$libs = @(
    # -x none: everything above is compiled as C++; from here the inputs take their type from the
    # extension, so the import library is linked instead of parsed as source.
    '-x', 'none',
    $engineLib,
    '-luser32', '-lgdi32', '-lgdiplus', '-ldwmapi', '-lole32', '-loleaut32', '-lruntimeobject', '-lwindowsapp', '-lshell32', '-lcomctl32', '-lws2_32', '-liphlpapi', '-ladvapi32'
)

& $clang -fno-temp-file @flags $source '-o' (Join-Path $dist 'windhawk-dns-switcher.dll') @libs
if ($LASTEXITCODE -ne 0) { throw "clang failed with exit code $LASTEXITCODE" }

Copy-Item $source (Join-Path $dist 'windhawk-dns-switcher.wh.cpp') -Force
Write-Host "Built dist\windhawk-dns-switcher.dll and copied the .wh.cpp into dist\"




