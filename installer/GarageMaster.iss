[Setup]
AppId=GarageMaster
AppName=GarageMaster
AppVersion={#AppVersion}
DefaultDirName={localappdata}\Programs\GarageMaster
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\build-installer
OutputBaseFilename=GarageMaster-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Files]
Source: "{#PayloadDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\GarageMaster"; Filename: "{app}\GarageMaster.exe"

[Run]
Filename: "{app}\GarageMaster.exe"; Description: "Запустить GarageMaster"; Flags: nowait postinstall skipifsilent
