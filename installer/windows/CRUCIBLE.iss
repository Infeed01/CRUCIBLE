; Installer Windows di CRUCIBLE (Inno Setup 6). Compilato dalla CI: iscc /DAPPVER=x.y.z /DSRC=<cartella con CRUCIBLE.vst3> CRUCIBLE.iss
#ifndef APPVER
  #define APPVER "0.0.0"
#endif
#ifndef SRC
  #define SRC "..\..\dist"
#endif

[Setup]
AppId={{A316B88E-97CD-4067-9815-B1CBC6E673ED}
AppName=CRUCIBLE
AppVersion={#APPVER}
AppVerName=CRUCIBLE {#APPVER}
AppPublisher=INFEED
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DirExistsWarning=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UsedUserAreasWarning=no
OutputBaseFilename=CRUCIBLE-{#APPVER}-Windows-Installer
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=CRUCIBLE {#APPVER} (INFEED)
UninstallFilesDir={commonappdata}\INFEED\CRUCIBLE\uninstall

[Messages]
WelcomeLabel2=This will install CRUCIBLE {#APPVER} by INFEED (VST3) on your computer.%n%nThe plugin goes into Common Files\VST3: you don't need to move any file by hand, and a new version replaces the old one. Your own presets are kept.%n%nClose your DAW before continuing.

[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\CRUCIBLE.vst3"

[Files]
Source: "{#SRC}\CRUCIBLE.vst3\*"; DestDir: "{commoncf64}\VST3\CRUCIBLE.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
