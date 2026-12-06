; Windows installer + uninstaller for Streameowr (Inno Setup). Called as: ISCC /DVersion=0.6.0 packaging/windows.iss
; Files are staged in ..\stage by the release workflow. Works offline.
; The uninstaller removes everything it installed. Your scenes and settings (%APPDATA%\Studio 87\Streameowr) are kept
; unless you answer Yes when it asks. A silent uninstall always keeps them.
[Setup]
AppId={{6B0E7B7E-52C1-4B0B-9A87-5773AE0E0087}
AppName=Streameowr
AppVersion={#Version}
AppPublisher=Studio 87
AppPublisherURL=https://github.com/SpeakingColors/Streameowr
DefaultDirName={autopf}\Studio 87\Streameowr
DefaultGroupName=Studio 87\Streameowr
OutputDir=..\Output
OutputBaseFilename=Streameowr-Setup
LicenseFile=..\LICENSE
SetupIconFile=..\packaging\streameowr.ico
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2
SolidCompression=yes
UninstallDisplayName=Streameowr
UninstallDisplayIcon={app}\Streameowr.exe
CloseApplications=yes

[Messages]
SelectDirLabel3=Setup will install the Streameowr app and its manual into the following folder.

[Tasks]
Name: "desktopicon"; Description: "Put a Streameowr icon on the desktop"

[Files]
Source: "..\stage\Streameowr.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\stage\Streameowr-manual.pdf"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\stage\ffmpeg.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\stage\ffmpeg-LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\stage\StreameowrCamera.dll"; DestDir: "{app}"; Flags: ignoreversion regserver 64bit
Source: "..\stage\camera-LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion

[Dirs]
Name: "{commonappdata}\Studio 87\Streameowr"; Permissions: users-modify

[Icons]
Name: "{group}\Streameowr"; Filename: "{app}\Streameowr.exe"
Name: "{group}\Streameowr manual"; Filename: "{app}\Streameowr-manual.pdf"
Name: "{group}\Uninstall Streameowr"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Streameowr"; Filename: "{app}\Streameowr.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Streameowr.exe"; Description: "Start Streameowr"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{app}"
Type: filesandordirs; Name: "{commonappdata}\Studio 87\Streameowr"

[Code]
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  data, vendor: String;
begin
  if CurUninstallStep <> usPostUninstall then exit;
  data := ExpandConstant('{userappdata}\Studio 87\Streameowr');
  vendor := ExpandConstant('{userappdata}\Studio 87');
  if DirExists(data) and (not UninstallSilent) then
    if MsgBox('Also delete your saved Streameowr scenes and settings?' + #13#10 + #13#10 + data + #13#10 + #13#10 +
              'Choose No to keep them (recommended if you plan to reinstall).', mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
      DelTree(data, True, True, True);
  RemoveDir(vendor);
  RemoveDir(ExpandConstant('{autopf}\Studio 87'));
end;
