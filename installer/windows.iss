; Installer Windows di Paffetti Dub Chords (Inno Setup 6)
#ifndef AppVer
  #define AppVer "0.4.0"
#endif

[Setup]
AppId={{6B1E2F7A-3C4D-4E5F-9A8B-B1ACC100D5C1}
AppName=Paffetti Dub Chords
AppVersion={#AppVer}
AppVerName=Paffetti Dub Chords {#AppVer}
AppPublisher=Black Loops
DefaultDirName={commoncf64}\VST3\Paffetti Dub Chords.vst3
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir=..\out-win
OutputBaseFilename=Paffetti Dub Chords Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=Paffetti Dub Chords (VST3)
InfoAfterFile=windows-dopo.txt

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "italian"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "german"; MessagesFile: "compiler:Languages\German.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "japanese"; MessagesFile: "compiler:Languages\Japanese.isl"

[Files]
Source: "..\build\PaffettiDubChords_artefacts\Release\VST3\Paffetti Dub Chords.vst3\*"; DestDir: "{commoncf64}\VST3\Paffetti Dub Chords.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
