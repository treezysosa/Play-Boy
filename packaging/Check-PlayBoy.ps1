# Optional read-only check for an extracted PLAY BOY candidate on Windows.
# No network requests, registry changes, plugin execution or report upload.
[CmdletBinding()]
param(
    [string]$Bundle = (Join-Path $env:CommonProgramFiles 'VST3\PLAY BOY.vst3'),
    [string]$FLExecutable,
    [switch]$AsObject
)
$ErrorActionPreference = 'Stop'
$manifest = @{}
foreach ($line in Get-Content -LiteralPath (Join-Path $PSScriptRoot 'SHA256SUMS.txt')) {
    if ($line -notmatch '^([a-fA-F0-9]{64})  (.+)$') { throw 'Malformed SHA256SUMS.txt. Extract the original archive again.' }
    $manifest[$Matches[2]] = $Matches[1]
}

function Compare-CandidateFile([string]$Path, [string]$Entry) {
    if (-not $manifest.ContainsKey($Entry)) { return 'No reference hash' }
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return 'Missing' }
    if ((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $manifest[$Entry]) { return 'Different' }
    return 'Match'
}

$buildPath = Join-Path $PSScriptRoot 'BUILD.json'
if ((Compare-CandidateFile $buildPath 'BUILD.json') -ne 'Match') {
    throw 'Build metadata does not match the manifest. Extract the original archive again.'
}
$build = Get-Content -LiteralPath $buildPath -Raw | ConvertFrom-Json
$binary = 'Contents/x86_64-win/PLAY BOY.vst3'
$metadata = 'Contents/Resources/moduleinfo.json'
$installer = 'PlayBoy-1.0.0-x64.exe'
$platform = Get-ItemProperty -LiteralPath 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'
$edition = if ($platform.InstallationType -ne 'Client') { 'Non-desktop Windows' }
           elseif ([int]$platform.CurrentBuildNumber -ge 22000) { 'Windows 11' }
           elseif ([int]$platform.CurrentBuildNumber -ge 10240) { 'Windows 10' }
           else { 'Earlier Windows' }

# Only read file version resources. Do not launch a DAW or scan project directories.
$versions = @()
if ($FLExecutable) {
    if (Test-Path -LiteralPath $FLExecutable -PathType Leaf) {
        $versions += (Get-Item -LiteralPath $FLExecutable).VersionInfo.FileVersion
    }
} else {
    $vendor = Join-Path $env:ProgramFiles 'Image-Line'
    if (Test-Path -LiteralPath $vendor -PathType Container) {
        foreach ($folder in Get-ChildItem -LiteralPath $vendor -Directory -Filter 'FL Studio*') {
            $exe = Join-Path $folder.FullName 'FL64.exe'
            if (Test-Path -LiteralPath $exe -PathType Leaf) {
                $versions += (Get-Item -LiteralPath $exe).VersionInfo.FileVersion
            }
        }
    }
}
$result = [pscustomobject][ordered]@{
    Version = $build.version
    Revision = $build.revision
    Windows = "$edition build $($platform.CurrentBuildNumber)"
    Architecture = $env:PROCESSOR_ARCHITECTURE
    FLStudio = if ($versions -join '') { $versions -join ', ' } else { 'Not detected at checked location' }
    InstallerFile = Compare-CandidateFile (Join-Path $PSScriptRoot $installer) $installer
    BundleBinary = Compare-CandidateFile (Join-Path $Bundle $binary) "Manual/PLAY BOY.vst3/$binary"
    BundleMetadata = Compare-CandidateFile (Join-Path $Bundle $metadata) "Manual/PLAY BOY.vst3/$metadata"
    FLStudioSession = 'Not tested by this check'
}
if ($AsObject) { return $result }
$result | Format-List
if ($result.InstallerFile -ne 'Match') {
    Write-Warning 'Check the installer against a fresh download before using it.'
}
if ($result.BundleBinary -ne 'Match' -or $result.BundleMetadata -ne 'Match') {
    Write-Warning 'Check the installed location and version. A different build may already be installed.'
}
Write-Output 'File matches do not verify publisher identity or DAW operation. See BETA-REPORT.txt.'
