[Setup]
AppName=WaveForge
AppVersion=0.1.0
AppPublisher=WaveForge
DefaultDirName={autopf}\WaveForge
DefaultGroupName=WaveForge
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
OutputDir=..\dist
OutputBaseFilename=WaveForge-Installer
Compression=lzma
SolidCompression=yes
UninstallDisplayIcon={app}\WaveForge.exe

[Files]
Source: "..\build\WaveForge_artefacts\Release\WaveForge.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\WaveForge"; Filename: "{app}\WaveForge.exe"
Name: "{autodesktop}\WaveForge"; Filename: "{app}\WaveForge.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Crear acceso directo en el escritorio"; Flags: unchecked

[Run]
Filename: "{app}\WaveForge.exe"; Description: "Abrir WaveForge"; Flags: nowait postinstall skipifsilent
