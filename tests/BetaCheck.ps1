$ErrorActionPreference = 'Stop'
$root = (Resolve-Path 'build/Candidate').Path
$check = Join-Path $root 'Check-PlayBoy.ps1'
$bundle = Join-Path $root 'Manual/PLAY BOY.vst3'
$testFolder = (New-Item -ItemType Directory -Path 'build/Incomplete bundle').FullName
$missingHost = Join-Path $testFolder 'FL64.exe'
$ok = & $check -Bundle $bundle -FLExecutable $missingHost -AsObject
if ($ok.Revision -ne $env:GITHUB_SHA -or $ok.BundleBinary -ne 'Match' -or
    $ok.BundleMetadata -ne 'Match' -or $ok.InstallerFile -ne 'Match') { throw 'Valid package rejected' }
if ($ok.FLStudio -notlike 'Not detected*' -or $ok.FLStudioSession -notlike 'Not tested*') {
    throw 'Unexpected host claim'
}
$folder = New-Item -ItemType Directory -Path "$testFolder/Contents/Resources" -Force
'changed' | Set-Content -LiteralPath (Join-Path $folder.FullName 'moduleinfo.json')
$bad = & $check -Bundle $testFolder -FLExecutable $missingHost -AsObject
if ($bad.BundleBinary -ne 'Missing' -or $bad.BundleMetadata -ne 'Different') {
    throw 'Missing binary or mismatched metadata went undetected'
}
& $check -Bundle $bundle
