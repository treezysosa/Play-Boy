param([string]$TestHost)
# Run only on a disposable GitHub-managed Windows image.
$ErrorActionPreference = 'Stop'
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Requires hosted runner' }
$bundle = Join-Path $env:CommonProgramFiles 'VST3\PLAY BOY.vst3'
$app = Join-Path $env:ProgramFiles 'Treezysosa\Play Boy'
if ((Test-Path $bundle) -or (Test-Path $app)) { throw 'Existing installation detected' }

function Invoke-SetupCheck([string]$Executable) {
    $result = Start-Process -FilePath $Executable -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART' -Wait -PassThru
    if ($result.ExitCode -ne 0) { throw "$Executable returned $($result.ExitCode)" }
}
Invoke-SetupCheck (Resolve-Path 'Output/PlayBoy-1.0.0-x64.exe').Path
try {
    foreach ($file in 'Contents\x86_64-win\PLAY BOY.vst3','Contents\Resources\moduleinfo.json') {
        $built = Get-FileHash (Join-Path 'build/PlayBoy_artefacts/Release/VST3/PLAY BOY.vst3' $file)
        $installed = Get-FileHash (Join-Path $bundle $file)
        if ($built.Hash -ne $installed.Hash) { throw "Installed file differs $file" }
    }
    & $TestHost $bundle
    if ($LASTEXITCODE -ne 0) { throw 'Installed plugin routing failed' }
} finally {
    Invoke-SetupCheck (Join-Path $app 'unins000.exe')
}
if (Test-Path $bundle) { throw 'Bundle remains after uninstall' }
