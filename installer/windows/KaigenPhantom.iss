; Kaigen Phantom — Windows installer (Inno Setup 7)
;
; Build (from the repo root, after a Release build):
;   & "$env:TEMP\opencode\inno\app\ISCC.exe" installer\windows\KaigenPhantom.iss
;
; Output: dist\KaigenPhantom-<version>-Windows-x64-Setup.exe

#define MyAppName      "Kaigen Phantom"
#define MyAppVersion   "0.9.0"
#define MyAppPublisher "Kaigen"
#define BuildDir       "..\..\build\KaigenPhantom_artefacts\Release"

[Setup]
AppId={{7E2C9A54-3F1B-4C6D-9A8E-2B5D4F6A1C30}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion} (RC1)
AppPublisher={#MyAppPublisher}
VersionInfoVersion=0.9.0.0
VersionInfoProductName={#MyAppName}
VersionInfoCompany={#MyAppPublisher}
DefaultDirName={autopf}\Kaigen\{#MyAppName}
DefaultGroupName=Kaigen
DisableProgramGroupPage=yes
WizardStyle=modern
OutputDir=..\..\dist
OutputBaseFilename=KaigenPhantom-0.9.0-rc1-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\Kaigen Phantom.exe
InfoBeforeFile=PRERELEASE.txt

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "vst3";       Description: "VST3 plugin (recommended for Ableton and other DAWs)"; GroupDescription: "Components:"
Name: "standalone"; Description: "Standalone application";                                GroupDescription: "Components:"
Name: "docs";       Description: "Documentation (tutorial, preset library, sound design)";  GroupDescription: "Components:"

[Files]
; VST3 bundle into the system-wide VST3 folder every DAW scans.
Source: "{#BuildDir}\VST3\Kaigen Phantom.vst3\*"; DestDir: "{commoncf}\VST3\Kaigen Phantom.vst3"; \
    Flags: ignoreversion recursesubdirs createallsubdirs; Tasks: vst3

; Standalone application.
Source: "{#BuildDir}\Standalone\Kaigen Phantom.exe"; DestDir: "{app}"; \
    Flags: ignoreversion; Tasks: standalone

; Documentation.
Source: "..\..\docs\TUTORIAL.md";          DestDir: "{app}\docs"; Flags: ignoreversion; Tasks: docs
Source: "..\..\docs\PRESET_LIBRARY.md";    DestDir: "{app}\docs"; Flags: ignoreversion; Tasks: docs
Source: "..\..\docs\sound-design-guide.md"; DestDir: "{app}\docs"; Flags: ignoreversion; Tasks: docs
Source: "..\..\README.md";                 DestDir: "{app}\docs"; Flags: ignoreversion; Tasks: docs

[Icons]
Name: "{group}\Kaigen Phantom"; Filename: "{app}\Kaigen Phantom.exe"; Tasks: standalone

[Run]
Filename: "{app}\Kaigen Phantom.exe"; Description: "Launch Kaigen Phantom"; \
    Flags: postinstall nowait skipifsilent; Tasks: standalone
