[Setup]
AppId=Treezysosa.PlayBoy
AppName=PLAY BOY
AppVersion=1.0.0
DefaultDirName={autopf}\Treezysosa\Play Boy
DisableDirPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputBaseFilename=PlayBoy-1.0.0-x64
Compression=lzma2
[Files]
Source: "build\PlayBoy_artefacts\Release\VST3\PLAY BOY.vst3\*"; DestDir: "{commoncf64}\VST3\PLAY BOY.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "README.md"; DestDir: "{app}"
Source: "build\_deps\juce-src\LICENSE.md"; DestDir: "{app}"; DestName: "JUCE-LICENSE.md"
Source: "packaging\START-HERE.txt"; DestDir: "{app}"
Source: "build\_deps\juce-src\modules\juce_audio_processors\format_types\VST3_SDK\LICENSE.txt"; DestDir: "{app}"; DestName: "VST3-SDK-LICENSE.txt"
