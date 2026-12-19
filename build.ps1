param([switch]$Probe,[switch]$Tests,[switch]$Backup,[switch]$LightTest,[switch]$Icon,[switch]$Integration,[switch]$Visual,[switch]$Motion,[switch]$RateCheck,[switch]$RestoreDpi,[switch]$Signature)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$build = Join-Path $PSScriptRoot 'build'
New-Item -Force -ItemType Directory -Path $build | Out-Null
$env:TEMP = $env:TMP = $build
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install MSVC x64 and the Windows SDK first.' }
$vc = (Get-ChildItem "$vs\VC\Tools\MSVC" -Directory | Sort-Object {[version]$_.Name} -Descending | Select-Object -First 1).FullName
$kit = (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots').KitsRoot10
$ver = (Get-ChildItem "$kit\Include" -Directory | Where-Object {Test-Path "$($_.FullName)\um\Windows.h"} | Sort-Object {[version]$_.Name} -Descending | Select-Object -First 1).Name
$env:INCLUDE = "$vc\include;$kit\Include\$ver\ucrt;$kit\Include\$ver\shared;$kit\Include\$ver\um;$kit\Include\$ver\winrt"
$env:LIB = "$vc\lib\x64;$kit\Lib\$ver\ucrt\x64;$kit\Lib\$ver\um\x64"
$env:PATH = "$vc\bin\Hostx64\x64;$kit\bin\$ver\x64;$env:PATH"
$opts = @('/nologo','/std:c++20','/utf-8','/EHsc','/permissive-','/W4','/wd4244','/wd4305','/O2','/MT','/GS','/Gy','/Gw','/Brepro','/DUNICODE','/D_UNICODE','/DNOMINMAX','/DWIN32_LEAN_AND_MEAN','/Isrc','/Fobuild\')
$link = @('/link','/INCREMENTAL:NO','/OPT:REF,ICF','/Brepro','hid.lib','setupapi.lib','user32.lib','advapi32.lib')
if ($Signature) {
    & cl @opts tests\signature.cpp /Febuild\signature.exe @link /SUBSYSTEM:CONSOLE gdiplus.lib gdi32.lib shell32.lib comdlg32.lib comctl32.lib ole32.lib dwmapi.lib
    if ($LASTEXITCODE -eq 0) { & .\build\signature.exe }
} elseif ($RestoreDpi) {
    & cl @opts tests\restore_dpi.cpp /Febuild\restore_dpi.exe @link
} elseif ($RateCheck) {
    & cl @opts tests\rate_check.cpp /Febuild\rate_check.exe @link gdi32.lib
} elseif ($Motion) {
    & cl @opts tests\motion.cpp /Febuild\motion.exe @link gdi32.lib
} elseif ($Visual) {
    & cl @opts tests\visual.cpp /Febuild\visual.exe @link
} elseif ($Integration) {
    & cl @opts tests\integration.cpp /Febuild\integration.exe @link
} elseif ($Icon) {
    & cl @opts assets\icon.cpp /Febuild\icon.exe @link gdiplus.lib gdi32.lib
    if ($LASTEXITCODE -eq 0) { & .\build\icon.exe }
} elseif ($LightTest) {
    & cl @opts tests\light.cpp /Febuild\light.exe @link
} elseif ($Backup) {
    & cl @opts tests\backup.cpp /Febuild\backup.exe @link
} elseif ($Probe) {
    & cl @opts tests\probe.cpp /Febuild\probe.exe @link
} elseif ($Tests) {
    & cl @opts tests\unit.cpp /Febuild\unit.exe @link
    if ($LASTEXITCODE -eq 0) { & .\build\unit.exe }
} else {
    & rc /nologo /fo build\aether.res assets\aether.rc
    if ($LASTEXITCODE) { throw 'Resource build failed' }
    & cl @opts src\main.cpp build\aether.res /Febuild\AetherControl.exe @link /SUBSYSTEM:WINDOWS /MANIFEST:NO gdiplus.lib gdi32.lib shell32.lib comdlg32.lib comctl32.lib ole32.lib dwmapi.lib
}
if ($LASTEXITCODE) { throw "Failure ($LASTEXITCODE)" }



