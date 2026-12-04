; FlowChart installer (Inno Setup 7 or 6, https://jrsoftware.org/isdl.php).
; Made by CMake: cmake --preset installer, then cmake --build --preset installer --target installer
; CMake passes AppVersion, Publisher, ExePath, SourceRoot and OutputDir (/D...). Defaults below are for running ISCC by hand.

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef Publisher
  #define Publisher "Ozgur Kalay"
#endif
#ifndef SourceRoot
  #define SourceRoot ".."
#endif
#ifndef ExePath
  #define ExePath SourceRoot + "\build\installer\FlowChart.exe"
#endif
#ifndef OutputDir
  #define OutputDir SourceRoot + "\build\installer"
#endif

[Setup]
; AppId identifies the app to Windows for updates and uninstalling: never change it.
AppId={{4CEF3002-DFD3-4C06-82F4-25D4FB4A1EEC}
AppName=FlowChart
AppVersion={#AppVersion}
AppVerName=FlowChart {#AppVersion}
AppPublisher={#Publisher}
; Per-user install, no admin needed: {autopf} = %LOCALAPPDATA%\Programs
PrivilegesRequired=lowest
DefaultDirName={autopf}\FlowChart
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename=FlowChart-Setup-{#AppVersion}
SetupIconFile={#SourceRoot}\resources\flowchart.ico
UninstallDisplayIcon={app}\FlowChart.exe
; Shown before installing; the user must accept it.
LicenseFile={#SourceRoot}\LICENSE
UninstallDisplayName=FlowChart
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
CloseApplications=yes

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Dirs]
; The app's own folders (the app also creates them if they are missing). Kept on uninstall unless the user says so.
Name: "{userappdata}\FlowChart"; Flags: uninsneveruninstall
Name: "{userappdata}\FlowChart\ImportedFonts"; Flags: uninsneveruninstall
; Default place for new projects. Never removed.
Name: "{userdocs}\FlowChart Projects"; Flags: uninsneveruninstall

[Files]
Source: "{#ExePath}"; DestDir: "{app}"; DestName: "FlowChart.exe"; Flags: ignoreversion
Source: "{#SourceRoot}\ImportedFonts\readme.txt"; DestDir: "{userappdata}\FlowChart\ImportedFonts"; Flags: onlyifdoesntexist uninsneveruninstall

[Icons]
Name: "{autoprograms}\FlowChart"; Filename: "{app}\FlowChart.exe"
Name: "{autodesktop}\FlowChart"; Filename: "{app}\FlowChart.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\FlowChart.exe"; Description: "{cm:LaunchProgram,FlowChart}"; Flags: nowait postinstall skipifsilent

[Code]
// Uninstall: ask before removing the settings and imported fonts. Projects are never touched.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Folder: String;
begin
  if CurUninstallStep = usPostUninstall then
  begin
    Folder := ExpandConstant('{userappdata}\FlowChart');
    if DirExists(Folder) then
      if SuppressibleMsgBox('Also remove your FlowChart settings and imported fonts?' + #13#10#13#10 +
                            'Your projects are not touched.', mbConfirmation, MB_YESNO or MB_DEFBUTTON2, IDNO) = IDYES then
        DelTree(Folder, True, True, True);
  end;
end;
