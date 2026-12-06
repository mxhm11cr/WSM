; Build with ISCC /DStageDir="..." /DMyAppVersion="0.2.6" WSM-Setup.iss
#ifndef MyAppVersion
  #define MyAppVersion "0.2.6"
#endif
#ifndef AppIdValue
  #define AppIdValue "{{FC777B63-3C0A-4B29-9E05-817D50AA8BA9}"
#endif
#ifndef StageDir
  #define StageDir SourcePath + "..\dist\WSM-" + MyAppVersion + "-win64"
#endif
#ifndef OutputName
  #define OutputName "WSM-Setup-" + MyAppVersion
#endif

[Setup]
AppId={#AppIdValue}
AppName=WSM
AppVersion={#MyAppVersion}
AppPublisher=mxhm11cr
DefaultDirName={localappdata}\Programs\WSM
DefaultGroupName=WSM
UsePreviousAppDir=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#SourcePath}..\dist
OutputBaseFilename={#OutputName}
SetupIconFile={#SourcePath}..\assets\brand\wsm.ico
UninstallDisplayIcon={app}\bin\WsmManager.exe
Compression=lzma2/fast
SolidCompression=yes
WizardStyle=modern
; Do not let Restart Manager shut down a VM or restart an old daemon mid-upgrade.
CloseApplications=no
RestartApplications=no
; WSM registers .dmg/.pkg/.app handlers at runtime; refresh Explorer after uninstall removes them.
ChangesAssociations=yes

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

#ifndef UpgradeSmokeTest
[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional shortcuts:"; Flags: unchecked
[Icons]
Name: "{autoprograms}\WSM"; Filename: "{app}\bin\WsmManager.exe"; WorkingDir: "{app}\bin"
Name: "{autodesktop}\WSM"; Filename: "{app}\bin\WsmManager.exe"; WorkingDir: "{app}\bin"; Tasks: desktopicon
[Run]
Filename: "{app}\bin\WsmManager.exe"; Description: "Launch WSM"; Flags: nowait postinstall skipifsilent unchecked
#endif

[Code]
var
  ConfirmedDirectory: String;
  RegisteredDirectory: String;

function NormalPath(Path: String): String;
begin
  Result := Lowercase(RemoveBackslashUnlessRoot(ExpandFileName(Path)));
end;

function ExistingInstallation: Boolean;
begin
  Result := FileExists(ExpandConstant('{app}\bin\wsmd.exe')) or
    FileExists(ExpandConstant('{app}\bin\WsmManager.exe')) or
    ((RegisteredDirectory <> '') and
     (NormalPath(RegisteredDirectory) = NormalPath(ExpandConstant('{app}'))));
end;

procedure InitializeWizard;
var
  Key, Id: String;
begin
  Id := '{#AppIdValue}';
  StringChangeEx(Id, '{{', '{', True);
  Key := 'Software\Microsoft\Windows\CurrentVersion\Uninstall\' + Id + '_is1';
  if not RegQueryStringValue(HKCU, Key, 'Inno Setup: App Path', RegisteredDirectory) then
    RegQueryStringValue(HKLM, Key, 'Inno Setup: App Path', RegisteredDirectory);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if CurPageID <> wpReady then exit;
  if (RegisteredDirectory <> '') and
     (NormalPath(RegisteredDirectory) <> NormalPath(ExpandConstant('{app}'))) then begin
    SuppressibleMsgBox('WSM is already installed at ' + RegisteredDirectory + '.' + #13#10 +
      'Update that installation to keep using its macOS runtime and avoid running conflicting copies.',
      mbError, MB_OK, IDOK);
    Result := False;
    exit;
  end;
  if ExistingInstallation and (ConfirmedDirectory <> NormalPath(ExpandConstant('{app}'))) then begin
    if WizardSilent then
      Result := ExpandConstant('{param:UPGRADE|0}') = '1'
    else
      Result := MsgBox('An existing WSM installation was found.' + #13#10#13#10 +
        'Update or repair it by replacing its program files?' + #13#10#13#10 +
        'Your macOS runtime, installed Mac apps, passwords and settings will be kept.' + #13#10 +
        'WSM Manager and its background service will close during the update. Stop the macOS runtime in WSM Settings first.',
        mbConfirmation, MB_YESNO or MB_DEFBUTTON1) = IDYES;
    if Result then ConfirmedDirectory := NormalPath(ExpandConstant('{app}'));
  end;
end;

function FileInUse(const FileName: String): Boolean;
var
  Stream: TFileStream;
begin
  Result := False;
  if not FileExists(FileName) then exit;
  try
    Stream := TFileStream.Create(FileName, fmOpenReadWrite or fmShareDenyNone);
    Stream.Free;
  except
    Result := True;
  end;
end;

function RuntimeRunning: Boolean;
begin
  Result := FileInUse(ExpandConstant('{app}\runtime\reims-ctl\qemu\current\bin\qemu-system-x86_64.exe')) or
    FileInUse(ExpandConstant('{app}\runtime\reims-ctl\qemu\current\bin\qemu-system-x86_64w.exe')) or
    FileInUse(ExpandConstant('{app}\runtime\reims-ctl\qemu\current\bin\qemu-img.exe')) or
    FileInUse(ExpandConstant('{app}\cache\cargo\bin\reims-ctl.exe')) or
    FileInUse(ExpandConstant('{app}\cache\cargo\bin\reims-util.exe'));
end;

function ProgramFilesInUse: Boolean;
begin
  Result := FileInUse(ExpandConstant('{app}\bin\wsmd.exe')) or
    FileInUse(ExpandConstant('{app}\bin\WsmManager.exe')) or
    FileInUse(ExpandConstant('{app}\bin\wsm.exe')) or
    FileInUse(ExpandConstant('{app}\bin\wsmlaunch.exe'));
end;

// Finds this installation's WSM programs (never another copy's); with Terminate, closes them.
// DaemonFound reports whether the background service, wsmd.exe, was running.
function FindInstalledPrograms(Terminate: Boolean; var DaemonFound: Boolean): Boolean;
var
  Locator, Services, Processes, Process: Variant;
  I, Code: Integer;
  FileName, TargetBin: String;
begin
  Result := False;
  DaemonFound := False;
  TargetBin := NormalPath(ExpandConstant('{app}\bin')) + '\';
  try
    Locator := CreateOleObject('WbemScripting.SWbemLocator');
    Services := Locator.ConnectServer('', 'root\CIMV2');
    Processes := Services.ExecQuery('SELECT ExecutablePath, ProcessId FROM Win32_Process WHERE ' +
      'Name="wsmd.exe" OR Name="WsmManager.exe" OR Name="wsm.exe" OR Name="wsmlaunch.exe"');
    for I := 0 to Processes.Count - 1 do begin
      Process := Processes.ItemIndex(I);
      if not VarIsNull(Process.ExecutablePath) then begin
        FileName := NormalPath(Process.ExecutablePath);
        if (FileName = TargetBin + 'wsmd.exe') or
           (FileName = TargetBin + 'wsmmanager.exe') or
           (FileName = TargetBin + 'wsm.exe') or
           (FileName = TargetBin + 'wsmlaunch.exe') then begin
          if FileName = TargetBin + 'wsmd.exe' then DaemonFound := True;
          if Terminate then begin
            Log('Closing this installation''s WSM program: ' + FileName);
            Code := Process.Terminate(0);
            if Code <> 0 then exit;
          end;
        end;
      end;
    end;
    Result := True;
  except
    Log('Could not find or close WSM programs automatically: ' + GetExceptionMessage);
  end;
end;

function CloseInstalledPrograms: Boolean;
var
  DaemonFound: Boolean;
begin
  Result := FindInstalledPrograms(True, DaemonFound);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  I: Integer;
begin
  Result := '';
  if not ExistingInstallation then exit;
  if ConfirmedDirectory <> NormalPath(ExpandConstant('{app}')) then begin
    Result := 'The update was not confirmed. Existing files have not been replaced.';
    exit;
  end;
  if RuntimeRunning then begin
    Result := 'The macOS runtime or its installation is still running. Save your Mac documents, stop macOS in WSM Settings and close setup, then try again. Nothing has been replaced.';
    exit;
  end;
  if not CloseInstalledPrograms then begin
    Result := 'Close WSM Manager and its background service, then try again. Nothing has been replaced.';
    exit;
  end;
  for I := 0 to 19 do begin
    if not ProgramFilesInUse then exit;
    Sleep(100);
  end;
  Result := 'WSM is still closing. Please try again in a moment. Nothing has been replaced.';
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo,
  MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := MemoDirInfo;
  if ExistingInstallation then
    Result := 'Update/repair existing WSM program files.' + NewLine +
      'Keep the macOS runtime, Mac apps and settings.' + NewLine + NewLine + Result;
  Result := Result + NewLine + MemoGroupInfo + NewLine + MemoTasksInfo;
end;

{ ---------------------------------------------------------------------------------------------
  Uninstall

  Inno Setup removes only the files it installed. WSM creates the following later, all for the
  current user only:
    - HKCU handlers for .dmg, .pkg and .app, and the optional HKCU Run value (wsmd.exe)
    - a Start menu entry and Desktop shortcut for each Mac app, targeting bin\wsmlaunch.exe
    - the macOS runtime, Mac apps, settings and caches in runtime\, cache\, logs\ and fs\,
      optionally on another drive through junctions (runtime\config\storage-path.txt)
    - a protected SSH key copy in %LOCALAPPDATA%\WSM\ssh when the install drive lacks ACLs
  Windows integration is removed only while it still points at this installation. The macOS
  runtime and settings are deleted only when the user agrees, or with /DELETEDATA=1 when silent.
  --------------------------------------------------------------------------------------------- }

const
  WSM_INVALID_FILE_ATTRIBUTES = -1;
  WSM_FILE_ATTRIBUTE_READONLY = $1;
  WSM_FILE_ATTRIBUTE_DIRECTORY = $10;
  WSM_FILE_ATTRIBUTE_REPARSE_POINT = $400;

var
  DeleteUserData: Boolean;
  StorageTarget: String;
  GuestKey: AnsiString;

function WsmGetFileAttributes(lpFileName: String): Integer;
  external 'GetFileAttributesW@kernel32.dll stdcall';
function WsmSetFileAttributes(lpFileName: String; dwFileAttributes: Integer): BOOL;
  external 'SetFileAttributesW@kernel32.dll stdcall';

function WsmGetLongPathName(lpszShortPath: String; lpszLongPath: String; cchBuffer: Integer): Integer;
  external 'GetLongPathNameW@kernel32.dll stdcall';

{ Short (8.3) and long spellings of one path must compare equal: Inno can report the install
  folder as C:\Users\ABCDEF~1\..., while shortcuts and WSM record the long form. }
function SamePathKey(const Path: String): String;
var
  Buffer, Head, Tail: String;
  Len: Integer;
begin
  Result := NormalPath(Path);
  { GetLongPathName needs an existing path: expand the deepest existing folder, keep the rest. }
  Head := Result;
  Tail := '';
  while Length(Head) > 3 do begin
    SetLength(Buffer, 32768);
    Len := WsmGetLongPathName(Head, Buffer, 32768);
    if (Len > 0) and (Len < 32768) then begin
      Result := NormalPath(Copy(Buffer, 1, Len)) + Tail;
      exit;
    end;
    Tail := '\' + ExtractFileName(Head) + Tail;
    Head := ExtractFileDir(Head);
  end;
end;

function WsmMultiByteToWideChar(CodePage, dwFlags: Cardinal; lpMultiByteStr: AnsiString;
  cbMultiByte: Integer; lpWideCharStr: String; cchWideChar: Integer): Integer;
  external 'MultiByteToWideChar@kernel32.dll stdcall';

{ WSM writes its configuration files in UTF-8 (std::filesystem::path::u8string). }
function DecodeUtf8(const S: AnsiString): String;
var
  Len: Integer;
begin
  Result := '';
  if Length(S) = 0 then exit;
  { A UTF-8 byte never yields more than one UTF-16 code unit. }
  SetLength(Result, Length(S));
  Len := WsmMultiByteToWideChar(65001 { CP_UTF8 }, 0, S, Length(S), Result, Length(S));
  SetLength(Result, Len);
end;

function LauncherPath: String;
begin
  Result := SamePathKey(ExpandConstant('{app}\bin\wsmlaunch.exe'));
end;

{ The program that a command line such as "C:\...\wsmlaunch.exe" --install "%1" starts. }
function CommandProgram(const Command: String): String;
var
  Rest: String;
  QuoteEnd: Integer;
begin
  Result := '';
  if Copy(Command, 1, 1) <> '"' then exit;
  Rest := Copy(Command, 2, Length(Command));
  QuoteEnd := Pos('"', Rest);
  if QuoteEnd > 1 then Result := Copy(Rest, 1, QuoteEnd - 1);
end;

function LaunchesThisInstallation(const Command: String): Boolean;
var
  Exe: String;
begin
  Exe := CommandProgram(Command);
  Result := (Exe <> '') and (SamePathKey(Exe) = LauncherPath);
end;

function UserDataPresent: Boolean;
begin
  Result := DirExists(ExpandConstant('{app}\runtime\config'));
end;

{ Deletes a file or folder tree. Junctions and symbolic links are removed as links: their
  destinations (for example a runtime moved to another drive) are never entered. }
function DeleteTreeNoFollow(const Path: String): Boolean;
var
  FindRec: TFindRec;
  Attrs: Integer;
begin
  Result := True;
  Attrs := WsmGetFileAttributes(Path);
  if Attrs = WSM_INVALID_FILE_ATTRIBUTES then exit;
  if (Attrs and WSM_FILE_ATTRIBUTE_READONLY) <> 0 then
    WsmSetFileAttributes(Path, Attrs - WSM_FILE_ATTRIBUTE_READONLY);
  if (Attrs and WSM_FILE_ATTRIBUTE_DIRECTORY) = 0 then begin
    Result := DeleteFile(Path);
    exit;
  end;
  if (Attrs and WSM_FILE_ATTRIBUTE_REPARSE_POINT) <> 0 then begin
    Result := RemoveDir(Path);
    exit;
  end;
  if FindFirst(AddBackslash(Path) + '*', FindRec) then begin
    try
      repeat
        if (FindRec.Name <> '.') and (FindRec.Name <> '..') then
          if not DeleteTreeNoFollow(AddBackslash(Path) + FindRec.Name) then Result := False;
      until not FindNext(FindRec);
    finally
      FindClose(FindRec);
    end;
  end;
  if not RemoveDir(Path) then Result := False;
  if not Result then Log('Could not remove everything in ' + Path);
end;

function StopRuntimeThroughWsm: Boolean;
var
  Http: Variant;
begin
  Result := False;
  try
    Http := CreateOleObject('WinHttp.WinHttpRequest.5.1');
    { Resolve, connect, send, receive: macOS gets time for a normal shutdown. }
    Http.SetTimeouts(5000, 5000, 10000, 180000);
    Http.Open('POST', 'http://127.0.0.1:17421/api/vm/stop', False);
    Http.Send('');
    Result := Http.Status = 200;
    Log('WSM runtime stop request returned ' + IntToStr(Http.Status));
  except
    Log('Could not ask WSM to stop the macOS runtime: ' + GetExceptionMessage);
  end;
end;

{ Runs at usAppMutexCheck: after Uninstall's own "Are you sure?" confirmation, and early enough
  that Abort still ends Uninstall before anything is removed. }
procedure StopWsmOrAbort;
var
  I: Integer;
  DaemonFound: Boolean;
begin
  Log('Checking that WSM and the macOS runtime are stopped');
  if RuntimeRunning then begin
    if not UninstallSilent then
      if MsgBox('macOS is still running in WSM.' + #13#10#13#10 +
        'WSM will shut it down before uninstalling. Unsaved documents in Mac apps will be lost.' + #13#10#13#10 +
        'Shut down macOS and continue?', mbConfirmation, MB_YESNO or MB_DEFBUTTON2) <> IDYES then Abort;
    { Only this installation's wsmd can hold port 17421 while it runs; another copy fails to bind. }
    if FindInstalledPrograms(False, DaemonFound) and DaemonFound and StopRuntimeThroughWsm then
      for I := 0 to 59 do begin
        if not RuntimeRunning then break;
        Sleep(1000);
      end;
    if RuntimeRunning then begin
      SuppressibleMsgBox('WSM could not shut down macOS.' + #13#10#13#10 +
        'Stop macOS in WSM Settings, or quit WSM from the system tray, then run the uninstaller again. Nothing has been removed.',
        mbError, MB_OK, IDOK);
      Abort;
    end;
  end;

  if not CloseInstalledPrograms then begin
    SuppressibleMsgBox('Close WSM Manager and quit WSM from the system tray, then run the uninstaller again. Nothing has been removed.',
      mbError, MB_OK, IDOK);
    Abort;
  end;
  for I := 0 to 49 do begin
    if not ProgramFilesInUse and not RuntimeRunning then break;
    Sleep(100);
  end;
  if ProgramFilesInUse or RuntimeRunning then begin
    SuppressibleMsgBox('WSM is still closing. Please try again in a moment. Nothing has been removed.',
      mbError, MB_OK, IDOK);
    Abort;
  end;
end;

{ Asked after Uninstall's own confirmation, so declining that removes nothing. }
function AskDeleteUserData: Boolean;
begin
  Result := False;
  if not UserDataPresent then exit;
  if UninstallSilent then
    Result := ExpandConstant('{param:DELETEDATA|0}') = '1'
  else
    Result := MsgBox('Also delete the macOS runtime, installed Mac apps and WSM settings?' + #13#10#13#10 +
      'This frees the space macOS uses (usually 20 GB or more) and cannot be undone.' + #13#10#13#10 +
      'Choose No to keep them; reinstalling WSM in the same folder uses them again.',
      mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES;
end;

{ HKCU\Software\Classes handlers written by register_windows_shell_associations. }
procedure RemoveAssociation(const Ext, ProgId: String);
var
  ExtKey, ProgKey, Command, Current: String;
begin
  ExtKey := 'Software\Classes\' + Ext;
  ProgKey := 'Software\Classes\' + ProgId;
  if RegQueryStringValue(HKCU, ProgKey + '\shell\open\command', '', Command) and
     LaunchesThisInstallation(Command) then begin
    Log('Removing file type handler ' + ProgId);
    RegDeleteKeyIncludingSubkeys(HKCU, ProgKey);
  end;
  { Leave the extension to whichever program owns it now, unless it points at a removed handler. }
  if not RegKeyExists(HKCU, ProgKey) and RegQueryStringValue(HKCU, ExtKey, '', Current) and
     (CompareText(Current, ProgId) = 0) then begin
    Log('Removing ' + Ext + ' association');
    RegDeleteValue(HKCU, ExtKey, '');
    RegDeleteKeyIfEmpty(HKCU, ExtKey);
  end;
end;

procedure RemoveLauncherShortcutsIn(Shell: Variant; const Dir: String);
var
  FindRec: TFindRec;
  Link: Variant;
  Lnk, Target: String;
begin
  if FindFirst(AddBackslash(Dir) + '*.lnk', FindRec) then begin
    try
      repeat
        if (FindRec.Attributes and WSM_FILE_ATTRIBUTE_DIRECTORY) = 0 then begin
          Lnk := AddBackslash(Dir) + FindRec.Name;
          Target := '';
          try
            Link := Shell.CreateShortcut(Lnk);
            Target := Link.TargetPath;
          except
            Log('Could not read shortcut ' + Lnk + ': ' + GetExceptionMessage);
          end;
          if (Target <> '') and (SamePathKey(Target) = LauncherPath) then begin
            Log('Removing Mac app shortcut ' + Lnk);
            DeleteFile(Lnk);
          end;
        end;
      until not FindNext(FindRec);
    finally
      FindClose(FindRec);
    end;
  end;
end;

procedure RemoveWindowsIntegration;
var
  Shell: Variant;
  Value: String;
begin
  if RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'WSM', Value) and
     LaunchesThisInstallation(Value) then begin
    Log('Removing WSM automatic startup');
    RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'WSM');
  end;

  RemoveAssociation('.dmg', 'WSM.MacDiskImage');
  RemoveAssociation('.pkg', 'WSM.MacPackage');
  RemoveAssociation('.app', 'WSM.MacAppBundle');

  try
    Shell := CreateOleObject('WScript.Shell');
    RemoveLauncherShortcutsIn(Shell, ExpandConstant('{userprograms}'));
    RemoveLauncherShortcutsIn(Shell, ExpandConstant('{userprograms}\WSM Apps'));
    RemoveLauncherShortcutsIn(Shell, ExpandConstant('{userdesktop}'));
    { Taskbar pins of Mac apps are copies of their shortcuts; Explorer drops a pin whose
      shortcut is gone. Windows offers no supported way to unpin programmatically. }
    RemoveLauncherShortcutsIn(Shell, ExpandConstant('{userappdata}\Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar'));
    RemoveDir(ExpandConstant('{userprograms}\WSM Apps'));
  except
    Log('Could not check Mac app shortcuts: ' + GetExceptionMessage);
  end;
end;

{ runtime\config\storage-path.txt names the folder chosen for the runtime on another drive.
  WSM created vms, installers and tmp inside it; anything else there is left alone. }
procedure ReadStorageTarget;
var
  Raw: AnsiString;
begin
  StorageTarget := '';
  if not LoadStringFromFile(ExpandConstant('{app}\runtime\config\storage-path.txt'), Raw) then exit;
  StorageTarget := RemoveBackslashUnlessRoot(Trim(DecodeUtf8(Raw)));
  if (Length(StorageTarget) < 4) or (StorageTarget[2] <> ':') or (StorageTarget[3] <> '\') then
    StorageTarget := '';
end;

{ Refuse to empty folders that cannot be WSM's own, such as a drive root or the user profile. }
function SafeDataRoot(const App: String): Boolean;
var
  P: String;
begin
  P := NormalPath(App);
  Result := (Length(P) > 3) and
    (P <> NormalPath(ExpandConstant('{%USERPROFILE}'))) and
    (P <> NormalPath(ExpandConstant('{localappdata}'))) and
    (P <> NormalPath(ExpandConstant('{userappdata}'))) and
    (P <> NormalPath(ExpandConstant('{userdocs}'))) and
    (P <> NormalPath(ExpandConstant('{userdesktop}')));
end;

procedure RemoveSshKeyCopies;
var
  FindRec: TFindRec;
  Base, KeyDir: String;
  Contents: AnsiString;
begin
  Base := ExpandConstant('{localappdata}\WSM\ssh');
  if (Length(GuestKey) = 0) or not DirExists(Base) then exit;
  if FindFirst(Base + '\*', FindRec) then begin
    try
      repeat
        if (FindRec.Name <> '.') and (FindRec.Name <> '..') and
           ((FindRec.Attributes and WSM_FILE_ATTRIBUTE_DIRECTORY) <> 0) and
           ((FindRec.Attributes and WSM_FILE_ATTRIBUTE_REPARSE_POINT) = 0) then begin
          KeyDir := Base + '\' + FindRec.Name;
          { Copies are per installation; only one holding this installation's key is removed. }
          if LoadStringFromFile(KeyDir + '\id_ed25519', Contents) and (Contents = GuestKey) then begin
            Log('Removing SSH key copy ' + KeyDir);
            DeleteTreeNoFollow(KeyDir);
          end;
        end;
      until not FindNext(FindRec);
    finally
      FindClose(FindRec);
    end;
  end;
  RemoveDir(Base);
end;

{ The directory a reims-ctl registry line `dir = '...'` or `dir = "..."` names, else ''. }
function TomlDirValue(const Line: String): String;
var
  S: String;
  I: Integer;
begin
  Result := '';
  S := Trim(Line);
  if Copy(S, 1, 3) <> 'dir' then exit;
  S := Trim(Copy(S, 4, Length(S)));
  if Copy(S, 1, 1) <> '=' then exit;
  S := Trim(Copy(S, 2, Length(S)));
  if Copy(S, 1, 1) = '''' then begin
    S := Copy(S, 2, Length(S));
    I := Pos('''', S);
    if I > 0 then Result := Copy(S, 1, I - 1);
  end else if Copy(S, 1, 1) = '"' then begin
    I := 2;
    while I <= Length(S) do begin
      if S[I] = '"' then exit;
      if (S[I] = '\') and (I < Length(S)) then I := I + 1;
      Result := Result + S[I];
      I := I + 1;
    end;
    Result := '';
  end;
end;

function InsideInstallation(Dir: String): Boolean;
var
  D, A: String;
begin
  StringChangeEx(Dir, '/', '\', True);
  D := SamePathKey(Dir);
  A := SamePathKey(ExpandConstant('{app}')) + '\';
  Result := (Dir <> '') and (Copy(D, 1, Length(A)) = A);end;

{ Installations from before WSM isolated its runtime registry (runtime\config\reims-ctl) listed
  their VM in reims-ctl's shared one, %USERPROFILE%\.config\reims-ctl\vms.toml, which other
  reims-ctl VMs may share. Only [[vm]] tables whose directory is inside this installation are
  removed; every other byte of the file is kept as it was. }
procedure RemoveLegacyRegistryEntries;
var
  FileName: String;
  Raw, Line, Block, Output: AnsiString;
  I: Integer;
  InVm, Drop, Removed: Boolean;
begin
  FileName := ExpandConstant('{%USERPROFILE}\.config\reims-ctl\vms.toml');
  if not LoadStringFromFile(FileName, Raw) then exit;
  Output := '';
  Block := '';
  InVm := False;
  Drop := False;
  Removed := False;
  I := 1;
  while I <= Length(Raw) + 1 do begin
    Line := '';
    while (I <= Length(Raw)) and (Raw[I] <> #10) do begin
      Line := Line + Raw[I];
      I := I + 1;
    end;
    if I <= Length(Raw) then Line := Line + #10;
    I := I + 1;
    if (Line = '') and (I > Length(Raw) + 1) then break;
    if Copy(Trim(DecodeUtf8(Line)), 1, 1) = '[' then begin
      if InVm and Drop then Removed := True else Output := Output + Block;
      Block := '';
      InVm := Trim(DecodeUtf8(Line)) = '[[vm]]';
      Drop := False;
    end;
    if InVm and InsideInstallation(TomlDirValue(DecodeUtf8(Line))) then Drop := True;
    Block := Block + Line;
  end;
  if InVm and Drop then Removed := True else Output := Output + Block;
  if not Removed then exit;
  Log('Removing this installation''s VM from ' + FileName);
  if Trim(DecodeUtf8(Output)) = '' then
    DeleteFile(FileName)
  else if not SaveStringToFile(FileName, Output, False) then
    Log('Could not update ' + FileName);
  RemoveDir(ExtractFileDir(FileName));
end;

procedure RemoveUserData;
var
  App, RootFile: String;
  Root: AnsiString;
begin
  App := ExpandConstant('{app}');
  if not SafeDataRoot(App) then begin
    Log('Not deleting WSM data from ' + App + ': it is not a dedicated WSM folder');
    exit;
  end;
  Log('Deleting the macOS runtime and WSM data from ' + App);
  DeleteTreeNoFollow(App + '\runtime');
  DeleteTreeNoFollow(App + '\cache');
  DeleteTreeNoFollow(App + '\logs');
  DeleteTreeNoFollow(App + '\fs');
  if StorageTarget <> '' then begin
    Log('Deleting the macOS runtime from ' + StorageTarget);
    DeleteTreeNoFollow(StorageTarget + '\vms');
    DeleteTreeNoFollow(StorageTarget + '\installers');
    DeleteTreeNoFollow(StorageTarget + '\tmp');
    RemoveDir(StorageTarget);
  end;
  RemoveSshKeyCopies;
  RootFile := ExpandConstant('{localappdata}\WSM\root.txt');
  if LoadStringFromFile(RootFile, Root) and (SamePathKey(Trim(DecodeUtf8(Root))) = SamePathKey(App)) then
    DeleteFile(RootFile);
  RemoveDir(ExpandConstant('{localappdata}\WSM'));
  RemoveDir(App);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usAppMutexCheck then
    StopWsmOrAbort
  else if CurUninstallStep = usUninstall then begin
    RemoveWindowsIntegration;
    DeleteUserData := AskDeleteUserData;
    if DeleteUserData then begin
      { Paths are compared while they still exist, so short and long forms resolve. }
      if SafeDataRoot(ExpandConstant('{app}')) then RemoveLegacyRegistryEntries;
      ReadStorageTarget;
      if not LoadStringFromFile(ExpandConstant('{app}\runtime\config\guest\id_ed25519'), GuestKey) then
        GuestKey := '';
    end;
  end else if CurUninstallStep = usPostUninstall then begin
    { Caches shared by WSM copies on this account; nothing in them is needed again. }
    DeleteFile(ExpandConstant('{%TEMP}\wsm_stream_frame.ppm'));
    DeleteTreeNoFollow(ExpandConstant('{%TEMP}\WSM-Update'));
    if DeleteUserData then RemoveUserData;
  end;
end;
