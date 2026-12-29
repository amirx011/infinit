; Inno Setup script for the infinit Windows installer.
; The build script passes AppVersion, SourceDir and OutputDir with /D.

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\app\build\windows\x64\runner\Release"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\release"
#endif

[Setup]
AppId={{5B1E4C2A-9D77-4A31-9C0E-7F3D2B6A8E14}
AppName=infinit
AppVersion={#AppVersion}
AppVerName=infinit {#AppVersion}
AppPublisher=infinit
AppPublisherURL=https://github.com/amirx011/infinit
AppSupportURL=https://github.com/amirx011/infinit/issues
AppUpdatesURL=https://github.com/amirx011/infinit/releases
DefaultDirName={autopf}\infinit
DefaultGroupName=infinit
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename=infinit-{#AppVersion}-Setup
SetupIconFile=..\..\app\assets\branding\infinit-icon.ico
LicenseFile=..\..\docs\compliance\licenses\Apache-2.0.txt
UninstallDisplayIcon={app}\infinit.exe
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
CloseApplications=yes
RestartApplications=no
MinVersion=10.0
VersionInfoVersion={#AppVersion}
VersionInfoCompany=infinit
VersionInfoDescription=infinit installer
VersionInfoProductName=infinit
VersionInfoProductVersion={#AppVersion}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional icons:"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\infinit"; Filename: "{app}\infinit.exe"
Name: "{group}\Uninstall infinit"; Filename: "{uninstallexe}"
Name: "{autodesktop}\infinit"; Filename: "{app}\infinit.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\infinit.exe"; Description: "Launch infinit"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{app}"
