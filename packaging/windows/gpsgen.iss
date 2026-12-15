; Inno Setup script for GPSGen. Built by build_windows.bat:
;   ISCC /DSourceDir=<dist> /DAppVersion=1.0.0 /DOutputDir=<dir> gpsgen.iss

#ifndef AppVersion
  #define AppVersion "1.0.2"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\build-windows\dist"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\build-windows\installer"
#endif

[Setup]
AppId={{6C1B2F4E-3E1D-4C55-9C2A-5B7E0E1A9D47}
AppName=GPSGen
AppVersion={#AppVersion}
AppPublisher=GPSGen contributors
AppComments=GPS L1 signal simulator for HackRF (wired receiver tests)
DefaultDirName={autopf}\GPSGen
DefaultGroupName=GPSGen
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename=GPSGen-{#AppVersion}-setup
SetupIconFile=..\..\resources\icons\gpsgen.ico
UninstallDisplayIcon={app}\gpsgen.exe
LicenseFile=..\..\LICENSE
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
PrivilegesRequiredOverridesAllowed=dialog

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\GPSGen"; Filename: "{app}\gpsgen.exe"
Name: "{group}\{cm:UninstallProgram,GPSGen}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\GPSGen"; Filename: "{app}\gpsgen.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\gpsgen.exe"; Description: "{cm:LaunchProgram,GPSGen}"; Flags: nowait postinstall skipifsilent
