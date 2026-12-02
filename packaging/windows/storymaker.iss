; Inno Setup script for the Windows installer. Expects dist\StoryMaker, as
; made by build-dist.sh:
;
;   ISCC /DAppVersion=0.1.0 packaging\windows\storymaker.iss
#ifndef AppVersion
  #error Pass the version with /DAppVersion=x.y.z
#endif

[Setup]
; Identifies the app to Windows across versions. Never change it.
AppId={{6E0C5B0E-3B0D-4C57-9F0B-5B1B7A3F2D94}
AppName=StoryMaker
AppVersion={#AppVersion}
AppPublisher=Grojman
AppPublisherURL=https://github.com/Grojman/StoryMakerQt
DefaultDirName={autopf}\StoryMaker
DisableProgramGroupPage=yes
; Installs for the current user, so no administrator prompt.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
ChangesAssociations=yes
LicenseFile=..\..\LICENSE
SetupIconFile=storymaker.ico
UninstallDisplayIcon={app}\StoryMakerQt.exe
OutputDir=..\..\dist
OutputBaseFilename=StoryMaker-Windows-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "..\..\dist\StoryMaker\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{autoprograms}\StoryMaker"; Filename: "{app}\StoryMakerQt.exe"
Name: "{autodesktop}\StoryMaker"; Filename: "{app}\StoryMakerQt.exe"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\.bkf\OpenWithProgids"; ValueType: string; ValueName: "StoryMaker.Book"; ValueData: ""; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\StoryMaker.Book"; ValueType: string; ValueData: "StoryMaker book"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\StoryMaker.Book\DefaultIcon"; ValueType: string; ValueData: "{app}\StoryMakerQt.exe,0"
Root: HKA; Subkey: "Software\Classes\StoryMaker.Book\shell\open\command"; ValueType: string; ValueData: """{app}\StoryMakerQt.exe"" ""%1"""

[Run]
Filename: "{app}\StoryMakerQt.exe"; Description: "{cm:LaunchProgram,StoryMaker}"; Flags: nowait postinstall skipifsilent
