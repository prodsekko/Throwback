; THROWBACK installer (Inno Setup 6)
; Built by GitHub Actions. Paths are relative to this file.

#define AppName "Throwback"
#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#define BuildDir "..\build\Throwback_artefacts\Release"

[Setup]
AppId={{3B7E1C52-8D4A-4F0B-9E6C-2A7D5F1B8C44}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Sekko's Lab
DefaultDirName={commonpf64}\Throwback
DisableDirPage=yes
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=Throwback-{#AppVersion}-Windows-Setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\Throwback.exe

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "desktopicon"; Description: "Crear un acceso directo en el escritorio (app independiente)"; Flags: unchecked

[Files]
; VST3 plugin bundle -> C:\Program Files\Common Files\VST3
Source: "{#BuildDir}\VST3\Throwback.vst3\*"; DestDir: "{commoncf64}\VST3\Throwback.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
; Standalone app -> C:\Program Files\Throwback
Source: "{#BuildDir}\Standalone\Throwback.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Throwback"; Filename: "{app}\Throwback.exe"
Name: "{commondesktop}\Throwback"; Filename: "{app}\Throwback.exe"; Tasks: desktopicon

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Throwback.vst3"
