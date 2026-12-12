; Inno Setup script for the Windows installer. CI runs it as
;   iscc /DAppVersion=<version> /DSourceDir=<windeployqt folder> windows\blockparty.iss
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\deploy"
#endif

[Setup]
AppId={{6B0C2F4E-9A51-4C1B-8E3D-B10C4FA27F11}
AppName=Blockparty
AppVersion={#AppVersion}
AppPublisher=Blockparty contributors
AppPublisherURL=https://github.com/jay-to-the-dee/blockparty
DefaultDirName={autopf}\Blockparty
DefaultGroupName=Blockparty
DisableProgramGroupPage=yes
; Per-user by default (no admin prompt); the dialog offers all users too.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
OutputDir=..
OutputBaseFilename=Blockparty-Windows-Setup
SetupIconFile=..\icons\blockparty.ico
UninstallDisplayIcon={app}\Blockparty.exe
LicenseFile=..\LICENSE
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Blockparty"; Filename: "{app}\Blockparty.exe"
Name: "{autodesktop}\Blockparty"; Filename: "{app}\Blockparty.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Blockparty.exe"; Description: "{cm:LaunchProgram,Blockparty}"; Flags: nowait postinstall skipifsilent
