$ErrorActionPreference = 'Stop'
$archive = 'build/pluginval-1.0.4.zip'
$expected = 'c08e61ce3b96db41636f8ec7e76f4c7e2c13ebdac7fa1b5a1f52b4f32ec715ab'
Invoke-WebRequest -Uri 'https://github.com/Tracktion/pluginval/releases/download/v1.0.4/pluginval_Windows.zip' -OutFile $archive -MaximumRetryCount 3
if ((Get-FileHash $archive).Hash -ne $expected) { throw 'Unexpected pluginval archive hash' }
Expand-Archive -Path $archive -DestinationPath build/pluginval -Force
$bundle = (Resolve-Path 'build/PlayBoy_artefacts/Release/VST3/PLAY BOY.vst3').Path
# Wait explicitly because pluginval is a Windows GUI executable.
$process = Start-Process -FilePath 'build/pluginval/pluginval.exe' -ArgumentList "--strictness-level 5 `"$bundle`"" -Wait -PassThru -NoNewWindow -RedirectStandardOutput 'build/pluginval.log' -RedirectStandardError 'build/pluginval-errors.log'
Get-Content build/pluginval.log,build/pluginval-errors.log
if ($process.ExitCode -ne 0) { throw "pluginval failed with exit code $($process.ExitCode)" }
