$ErrorActionPreference = 'Stop'
$root = (New-Item -ItemType Directory -Path 'build/Candidate').FullName
foreach ($folder in 'Manual','Screenshots','Notices','QA') {
    New-Item -ItemType Directory -Path (Join-Path $root $folder) | Out-Null
}
Copy-Item 'Output/PlayBoy-1.0.0-x64.exe','README.md','packaging/START-HERE.txt','packaging/Check-PlayBoy.ps1','packaging/BETA-REPORT.txt' $root
Copy-Item 'build/PlayBoy_artefacts/Release/VST3/PLAY BOY.vst3' "$root/Manual" -Recurse
Copy-Item 'build/Editor*.png' "$root/Screenshots"
Copy-Item 'build/_deps/juce-src/LICENSE.md' "$root/Notices/JUCE-LICENSE.md"
Copy-Item 'build/_deps/juce-src/modules/juce_audio_processors/format_types/VST3_SDK/LICENSE.txt' "$root/Notices/VST3-SDK-LICENSE.txt"
Copy-Item 'build/pluginval.log','build/pluginval-errors.log','build/Dependencies.txt','build/Tests.xml' "$root/QA"
@{
    version = '1.0.0'
    platform = 'Windows x64 VST3'
    revision = $env:GITHUB_SHA
    run = "$env:GITHUB_SERVER_URL/$env:GITHUB_REPOSITORY/actions/runs/$env:GITHUB_RUN_ID"
    validator = 'Tracktion pluginval 1.0.4 level 5'
    signing = (Get-AuthenticodeSignature "$root/PlayBoy-1.0.0-x64.exe").Status.ToString()
} | ConvertTo-Json | Set-Content "$root/BUILD.json" -Encoding utf8
$manifest = Get-ChildItem $root -Recurse -File | Sort-Object FullName | ForEach-Object {
    $relative = [IO.Path]::GetRelativePath($root, $_.FullName).Replace('\','/')
    "$((Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant())  $relative"
}
$manifest | Set-Content "$root/SHA256SUMS.txt" -Encoding ascii
