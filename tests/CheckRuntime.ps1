# Check the actual plugin import table. CI machines already have the MSVC runtime.
$ErrorActionPreference = 'Stop'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$dumpbin = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'VC\Tools\MSVC\**\bin\Hostx64\x64\dumpbin.exe' | Select-Object -First 1
if (-not $dumpbin) { throw 'Cannot locate Visual Studio dumpbin' }
$plugin = 'build/PlayBoy_artefacts/Release/VST3/PLAY BOY.vst3/Contents/x86_64-win/PLAY BOY.vst3'
$report = & $dumpbin /nologo /dependents $plugin
if ($LASTEXITCODE -ne 0) { throw 'Cannot inspect VST3 dependencies' }
$report | Set-Content build/Dependencies.txt
$report
if (-not ($report -match 'KERNEL32\.dll')) { throw 'No import list found' }
if ($report -match '^\s*(MSVCP|VCRUNTIME|CONCRT)\d.*\.dll\s*$') {
    throw 'Plugin still requires a separately installed Visual C++ runtime'
}
