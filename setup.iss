#ifndef AppBinary
  #define AppBinary SourcePath + "build\Notepad---.exe"
#endif
#define AppVersion RemoveFileExt(GetVersionNumbersString(AppBinary))

#define PackageName RemoveFileExt(ExtractFileName(AppBinary))

[Setup]
AppId=WUWUPAP.NotepadMinus
#if PackageName == "Notepad---Lite"
AppName=Notepad--- Lite
#else
AppName=Notepad---
#endif
AppVersion={#AppVersion}
AppPublisher=WUWUPAP
AppPublisherURL=https://github.com/WUWUPAP/notepad---
VersionInfoVersion={#GetVersionNumbersString(AppBinary)}
DefaultDirName={localappdata}\Programs\Notepad---
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
SetupIconFile=src\app.ico
UninstallDisplayIcon={app}\Notepad---.exe
OutputDir={#ExtractFileDir(AppBinary)}
OutputBaseFilename={#PackageName}Setup-x64
Compression=lzma2
SolidCompression=yes
AppMutex=Local\NotepadMinus.01
CloseApplications=no
SetupMutex=Local\NotepadMinus.Setup
WizardStyle=modern

[Files]
Source: "{#AppBinary}"; DestDir: "{app}"; DestName: "Notepad---.exe"; Flags: ignoreversion

[Icons]
Name: "{userprograms}\Notepad---"; Filename: "{app}\Notepad---.exe"
Name: "{userdesktop}\Notepad---"; Filename: "{app}\Notepad---.exe"
Name: "{userstartup}\Notepad--- Hotkey"; Filename: "{app}\Notepad---.exe"; Parameters: "--keys"

[Run]
Filename: "{app}\Notepad---.exe"; Parameters: "--keys"; Flags: nowait

[Code]
function OpenEvent(Access: Cardinal; Inherit: Boolean; Name: String): THandle;
  external 'OpenEventW@kernel32.dll stdcall';
function SetEvent(Handle: THandle): Boolean;
  external 'SetEvent@kernel32.dll stdcall';
function CloseHandle(Handle: THandle): Boolean;
  external 'CloseHandle@kernel32.dll stdcall';

// Ask the helper to release Ctrl+Alt+Q before replacing or removing the executable.
function StopHotkey(): Boolean;
var
  Handle: THandle;
  I: Integer;
begin
  Result := True;
  for I := 1 to 60 do begin
    Handle := OpenEvent(2, False, 'Local\NotepadMinus.StopKeys.03');
    if Handle = 0 then exit;
    SetEvent(Handle);
    CloseHandle(Handle);
    Sleep(50);
  end;
  Result := False;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  if not StopHotkey() then
    Result := 'Close the Notepad--- hotkey helper and try again.';
end;

procedure CurUninstallStepChanged(Step: TUninstallStep);
begin
  if Step = usUninstall then
    if not StopHotkey() then
      RaiseException('Close the Notepad--- hotkey helper and try again.');
end;
