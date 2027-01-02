; StormDock's installer, built by build.ps1 -Setup with Inno Setup 6. One file: StormDockSetup.exe.
; - It installs for this Windows user only and needs no administrator. StormDock updates itself by replacing its own exe, so this user
;   must be able to change its folder. One that needs an administrator (such as Program Files) is still a choice: Windows asks once, and
;   that folder alone is made changeable by this user. A folder with other things in it is never opened up like that.
; - The version is the exe's own, which comes from src\version.h. StormDock keeps the one in Windows' apps list right after it updates
;   itself (noteVersion in src\update.cpp, which knows this AppId).
; - A running StormDock is closed the way its own Exit does it, and opened again afterwards. Settings aren't touched.
; - Uninstalling keeps settings, saved setups, imported icons and backups unless the person ticks them. Silent: /REMOVESETTINGS and /REMOVEBACKUPS.
; - Where backups go is a choice too, kept in HKCU\Software\StormDock (src\backups.cpp reads it). StormDock itself moves the ones already
;   made, the next time it starts. Silent: /BACKUPS="folder", and /MOVEBACKUPS=no to leave them where they are.
; - Programs keep the window-skin parts they were given loaded until they close. Nothing waits for that: each part's name sums its contents, so
;   a new version's go beside the old ones, which StormDock takes away once it can (skinsTidyParts in src\skins.cpp).
; - A silent install never asks anything: what it can't do goes in the log (/LOG=) and it stops with nothing changed.
#if !defined(Exe) || !defined(Skin64) || !defined(Skin32) || !defined(SkinHelper)
  #error Build this with build.ps1 -Setup
#endif
#define AppVersion GetVersionNumbersString(Exe)
#define AppVersion Copy(AppVersion, 1, RPos(".", AppVersion) - 1)
#define SkinPath ExtractFilePath(Exe)
#define Guid "7C1E5B0A-2F64-4D39-A8B1-53D6E90F4C27"
#define Site "https://github.com/Link1565v2/StormDock-Public"

[Setup]
AppId={{{#Guid}}
AppName=StormDock
AppVersion={#AppVersion}
AppVerName=StormDock {#AppVersion}
AppPublisher=StormDock
AppPublisherURL={#Site}
AppSupportURL={#Site}/issues
AppUpdatesURL={#Site}/releases
VersionInfoVersion={#AppVersion}
VersionInfoDescription=StormDock Setup
DefaultDirName={autopf}\StormDock
DisableWelcomePage=no
DisableDirPage=no
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
; (CheckFolder asks instead, and only when there's something else in it)
DirExistsWarning=no
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputBaseFilename=StormDockSetup
SetupIconFile=..\branding\stormdock-square.ico
UninstallDisplayIcon={app}\StormDock.exe
UninstallDisplayName=StormDock
LicenseFile=..\LICENSE
WizardStyle=modern dark
WizardImageFile=..\branding\setup-side.png
WizardSmallImageFile=..\branding\setup-small.png
CloseApplications=no
RestartApplications=no
Compression=lzma2/max
SolidCompression=yes

[Messages]
WelcomeLabel2=This puts StormDock {#AppVersion} on your PC, for your Windows account only. You choose the folder, where backups go, the shortcuts and whether it starts with Windows.%n%nIf StormDock is already here, it's updated and your icons and settings are kept.
WizardLicense=Licence
LicenseLabel=StormDock is free software. Please read this before you install it.
LicenseLabel3=StormDock is provided as is, with no warranty of any kind, and you use it at your own risk (sections 15 and 16). The licence is the GNU AGPL-3.0.
LicenseAccepted=I &accept the licence
LicenseNotAccepted=I &don't accept the licence
FinishedHeadingLabel=StormDock Is Installed
FinishedLabel=Right-click the dock, or its icon by the clock, for Settings.
FinishedLabelNoIcons=Right-click the dock, or its icon by the clock, for Settings.
ConfirmUninstall=Remove %1 from this PC now?
UninstalledAll=%1 was removed from this PC.

[Tasks]
Name: startmenu; Description: "Put StormDock in the Start menu"
Name: desktopicon; Description: "Put StormDock on the desktop"; Flags: unchecked
Name: startup; Description: "Start StormDock with Windows"

[Files]
Source: "{#Exe}"; DestDir: "{app}"; DestName: "StormDock.exe"; Flags: ignoreversion
; The window-skin parts, loaded in place so nothing is written out at runtime. One that's already there may be in use, and has nothing to change.
Source: "{#SkinPath}{#Skin64}"; DestDir: "{app}"; Flags: ignoreversion; Check: PartMissing('{#Skin64}')
Source: "{#SkinPath}{#Skin32}"; DestDir: "{app}"; Flags: ignoreversion; Check: PartMissing('{#Skin32}')
Source: "{#SkinPath}{#SkinHelper}"; DestDir: "{app}"; Flags: ignoreversion; Check: PartMissing('{#SkinHelper}')
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

[InstallDelete]
; (unticked this time: take away the one the last Setup made)
Type: files; Name: "{userprograms}\StormDock.lnk"; Tasks: not startmenu; Check: Updating
Type: files; Name: "{userdesktop}\StormDock.lnk"; Tasks: not desktopicon; Check: Updating

[Icons]
Name: "{userprograms}\StormDock"; Filename: "{app}\StormDock.exe"; Tasks: startmenu
Name: "{userdesktop}\StormDock"; Filename: "{app}\StormDock.exe"; Tasks: desktopicon

[Run]
; (through Explorer when Setup itself was run as administrator, so StormDock isn't: Windows won't let you drag files onto it then)
Filename: "{app}\StormDock.exe"; Description: "Open StormDock"; Flags: nowait postinstall skipifsilent; Check: OpenItself(False)
Filename: "{win}\explorer.exe"; Parameters: """{app}\StormDock.exe"""; Description: "Open StormDock"; Flags: nowait postinstall skipifsilent; Check: OpenItself(True)

[UninstallDelete]
; (left by StormDock's own updates)
Type: files; Name: "{app}\StormDock.old.exe"
Type: files; Name: "{app}\StormDock.new.exe"
Type: files; Name: "{app}\StormDock.failed.exe"

[Code]
const
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';
  ApprovedKey = 'Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run';
  UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{' + '{#Guid}' + '}_is1';
  ChoiceKey = 'Software\StormDock';
  WM_CLOSE = $10;
  SYNCHRONIZE = $100000;
  QUERY_LIMITED = $1000;

var
  PrevDir: String;                      // where StormDock is installed now, '' if it isn't
  ClosedExe: String;                    // the StormDock that was closed, to be opened again
  Grant: Boolean;                       // the folder has to be opened up by an administrator
  Granted: String;
  TasksSeen, Installed: Boolean;
  BackupPage: TInputQueryWizardPage;    // (not Inno's own page for a folder: it stops at a drive that's only unplugged)
  MoveBackups: Boolean;
  DropSettings, DropBackups: Boolean;   // uninstalling

function FindWindowEx(Parent, After: HWND; ClassName: String; Title: LongInt): HWND; external 'FindWindowExW@user32.dll stdcall';
function GetWindowThreadProcessId(Wnd: HWND; var Pid: DWORD): DWORD; external 'GetWindowThreadProcessId@user32.dll stdcall';
function OpenProcess(Access: DWORD; Inherit: BOOL; Pid: DWORD): THandle; external 'OpenProcess@kernel32.dll stdcall';
function QueryFullProcessImageName(Process: THandle; Flags: DWORD; Name: String; var Size: DWORD): BOOL; external 'QueryFullProcessImageNameW@kernel32.dll stdcall';
function WaitForSingleObject(H: THandle; Ms: DWORD): DWORD; external 'WaitForSingleObject@kernel32.dll stdcall';
function CloseHandle(H: THandle): BOOL; external 'CloseHandle@kernel32.dll stdcall';
function OpenMutex(Access: DWORD; Inherit: BOOL; Name: String): THandle; external 'OpenMutexW@kernel32.dll stdcall';
function CreateFile(Name: String; Access, Share, Security, Disposition, Flags: DWORD; Template: THandle): THandle; external 'CreateFileW@kernel32.dll stdcall';
function CreateDirectory(Name: String; Security: DWORD): BOOL; external 'CreateDirectoryW@kernel32.dll stdcall';
function GetDriveType(Root: String): DWORD; external 'GetDriveTypeW@kernel32.dll stdcall';
function GetProp(Wnd: HWND; Name: String): THandle; external 'GetPropW@user32.dll stdcall';
function RemoveProp(Wnd: HWND; Name: String): THandle; external 'RemovePropW@user32.dll stdcall';
function EnableWindow(Wnd: HWND; Enable: BOOL): BOOL; external 'EnableWindow@user32.dll stdcall';
function ShowWindow(Wnd: HWND; Show: Integer): BOOL; external 'ShowWindow@user32.dll stdcall';

function SameFile(A, B: String): Boolean;
begin
  Result := (A <> '') and (CompareText(RemoveBackslashUnlessRoot(A), RemoveBackslashUnlessRoot(B)) = 0);
end;

function Within(A, B: String): Boolean;
begin
  A := Lowercase(AddBackslash(A)); B := Lowercase(AddBackslash(B));
  Result := (B <> '\') and (Copy(A, 1, Length(B)) = B);
end;

// ---- closing a running StormDock ----

// Is a StormDock that uses this user's usual settings running? (The name main.cpp gives it. A test copy with its own settings isn't it.)
function UsualRunning: Boolean;
var
  Name: String;
  H: THandle;
begin
  Name := AnsiLowercase(ExpandConstant('{userappdata}\StormDock'));
  StringChangeEx(Name, '\', '/', True);
  H := OpenMutex(SYNCHRONIZE, False, 'Local\StormDock ' + Name);
  Result := H <> 0;
  if Result then CloseHandle(H);
end;

function ExeOf(Pid: DWORD): String;
var
  H: THandle;
  N: DWORD;
begin
  Result := '';
  H := OpenProcess(QUERY_LIMITED, False, Pid);
  if H = 0 then Exit;
  N := 2048;
  SetLength(Result, N);
  if QueryFullProcessImageName(H, 0, Result, N) then SetLength(Result, N) else Result := '';
  CloseHandle(H);
end;

// A StormDock window: one from this folder, or (Dir empty) from anywhere.
function FindDock(Dir: String; var Pid: DWORD; var Path: String): HWND;
begin
  Result := 0;
  repeat
    Result := FindWindowEx(0, Result, 'StormDockMain', 0);
    if Result = 0 then Exit;
    Pid := 0;
    GetWindowThreadProcessId(Result, Pid);
    Path := ExeOf(Pid);
  until (Dir = '') or SameFile(ExtractFileDir(Path), Dir);
end;

function InUse(Path: String): Boolean;
var
  H: THandle;
begin
  Result := False;
  if not FileExists(Path) then Exit;
  H := CreateFile(Path, $40000000, 7, 0, 3, 0, 0);          // to write, sharing everything: Windows refuses with 32 while it's running
  if (H = 0) or (H = $FFFFFFFF) then Result := DLLGetLastError = 32 else CloseHandle(H);
end;

// '' once none is running from Dir (nor, with Others, the one in use from anywhere else), else why not.
function CloseDocks(Dir: String; Others: Boolean): String;
var
  Wnd: HWND;
  H: THandle;
  Pid: DWORD;
  Path: String;
  I, Pass: Integer;
begin
  Result := '';
  for Pass := 1 to 5 do begin
    Wnd := 0;
    if Dir <> '' then Wnd := FindDock(Dir, Pid, Path);
    if (Wnd = 0) and Others and UsualRunning then Wnd := FindDock('', Pid, Path);
    if Wnd = 0 then Break;
    Log('Closing ' + Path);
    H := OpenProcess(SYNCHRONIZE, False, Pid);
    if PostMessage(Wnd, WM_CLOSE, 0, 0) then begin
      if ClosedExe = '' then ClosedExe := Path;
      if H <> 0 then WaitForSingleObject(H, 45000) else Sleep(3000);        // (just after an update it can take 30 seconds)
    end;
    if H <> 0 then CloseHandle(H);
    if ExeOf(Pid) <> '' then begin
      if SameFile(ClosedExe, Path) then ClosedExe := '';
      Result := 'StormDock is running and didn''t close. If one of its windows is waiting for an answer, close that. If StormDock was started as administrator, right-click its icon by the clock and choose Exit StormDock.';
      Exit;
    end;
  end;
  if Dir = '' then Exit;
  // Its helpers end by themselves once it has (one of them puts the desktop's icons back). The skin parts aren't waited for: see the top.
  for I := 1 to 60 do begin
    if not InUse(AddBackslash(Dir) + 'StormDock.exe') then Exit;
    Sleep(250);
  end;
  Result := 'Something is still using ' + AddBackslash(Dir) + 'StormDock.exe. Wait a moment, then try again.';
end;

function CloseOrAsk(Dir: String; Others, Silent: Boolean): String;
begin
  repeat
    Result := CloseDocks(Dir, Others);
  until (Result = '') or Silent or (TaskDialogMsgBox('StormDock Couldn''t Be Closed', Result, mbError, MB_RETRYCANCEL, ['Try Again', 'Cancel'], 0) <> IDRETRY);
end;

procedure OpenDock(Exe: String);
var
  Code: Integer;
begin
  Log('Opening ' + Exe);
  if IsAdmin then Exec(ExpandConstant('{win}\explorer.exe'), '"' + Exe + '"', '', SW_SHOWNORMAL, ewNoWait, Code)
  else Exec(Exe, '--as-before', ExtractFileDir(Exe), SW_SHOWNORMAL, ewNoWait, Code);
end;

// Only when it wasn't running before: one that was is opened again as Setup ends, whatever is ticked.
function OpenItself(Admin: Boolean): Boolean;
begin
  Result := (ClosedExe = '') and (Admin = IsAdmin);
end;

// ---- the folder ----

function Updating: Boolean;
begin
  Result := PrevDir <> '';
end;

// Nothing in it but StormDock's own files (or nothing at all, or it isn't there yet).
function OnlyOurs(Dir: String): Boolean;
var
  F: TFindRec;
  N: String;
begin
  Result := True;
  if not FindFirst(AddBackslash(Dir) + '*', F) then Exit;
  try
    repeat
      N := Lowercase(F.Name);
      if (N = '.') or (N = '..') then Continue;
      if (F.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0) or not (WildcardMatch(N, 'stormdock*.exe') or WildcardMatch(N, 'stormskin*') or WildcardMatch(N, 'unins0*') or (N = 'license.txt') or (N = 'license')) then Result := False;
    until not Result or not FindNext(F);
  finally
    FindClose(F);
  end;
end;

// Tries it for real: makes the folder and a file in it, then takes away whatever wasn't there before. 0, or Windows' error number.
function TryFolder(Dir: String): Integer;
var
  Up, Probe: String;
  Made: TArrayOfString;
  I, N: Integer;
  H: THandle;
begin
  Result := 0;
  Dir := RemoveBackslashUnlessRoot(Dir);
  N := 0;
  Up := Dir;
  while not DirExists(Up) and (ExtractFileDir(Up) <> Up) and (Up <> '') do begin
    if FileExists(Up) then begin Result := 183; Exit; end;        // a file has that name
    N := N + 1;
    SetArrayLength(Made, N);
    Made[N - 1] := Up;
    Up := ExtractFileDir(Up);
  end;
  I := N - 1;
  while (I >= 0) and (Result = 0) do begin
    if CreateDirectory(Made[I], 0) then I := I - 1 else Result := DLLGetLastError;
  end;
  if Result = 0 then begin
    Probe := AddBackslash(Dir) + 'stormdock-setup-check.tmp';
    H := CreateFile(Probe, $40000000, 0, 0, 2, 0, 0);
    if (H = 0) or (H = $FFFFFFFF) then Result := DLLGetLastError
    else begin
      CloseHandle(H);
      DeleteFile(Probe);
      // (an older copy may be there that only an administrator can change)
      if FileExists(AddBackslash(Dir) + 'StormDock.exe') then begin
        H := CreateFile(AddBackslash(Dir) + 'StormDock.exe', $10000, 7, 0, 3, 0, 0);
        if (H = 0) or (H = $FFFFFFFF) then begin if DLLGetLastError = 5 then Result := 5; end else CloseHandle(H);
      end;
    end;
  end;
  for I := 0 to N - 1 do RemoveDir(Made[I]);
end;

function OnNetwork(Dir: String): Boolean;
begin
  Result := (Copy(Dir, 1, 2) = '\\') or (GetDriveType(AddBackslash(ExtractFileDrive(Dir))) = 4);
end;

// '' when StormDock can go in Dir; Admin then says whether an administrator has to open it up first.
function FolderProblem(Dir: String; var Admin: Boolean): String;
var
  E: Integer;
begin
  Result := '';
  Admin := False;
  E := TryFolder(Dir);
  if (E = 0) and IsAdmin then
    Admin := (Within(Dir, ExpandConstant('{commonpf64}')) or Within(Dir, ExpandConstant('{commonpf32}')) or Within(Dir, ExpandConstant('{win}'))) and not SameFile(Dir, PrevDir);
  if (E = 0) and not Admin then Exit;
  if E = 183 then Result := 'There''s a file with that name, so a folder can''t be made there.'
  else if (E = 19) then Result := 'That disk is write-protected.'
  else if (E = 112) or (E = 39) then Result := 'That disk is full.'
  else if (E <> 5) and (E <> 0) then Result := 'Windows says: ' + SysErrorMessage(E) + '.'
  else if OnNetwork(Dir) then Result := 'You don''t have permission to change files there.'
  else if not OnlyOurs(Dir) then Result := 'That folder needs an administrator, and it has other files in it. StormDock needs a folder of its own there, such as ' + AddBackslash(Dir) + 'StormDock.'
  else Admin := True;
end;

function ExeVersion(Dir: String): Int64;
begin
  Result := 0;
  if (Dir <> '') and FileExists(AddBackslash(Dir) + 'StormDock.exe') then GetPackedVersion(AddBackslash(Dir) + 'StormDock.exe', Result);
end;

// The newest StormDock already here, if it's newer than this one.
function NewerHere(Dir: String): String;
var
  A, B, Mine: Int64;
begin
  Result := '';
  A := ExeVersion(Dir); B := ExeVersion(PrevDir);
  if ComparePackedVersion(B, A) > 0 then A := B;
  StrToVersion('{#AppVersion}.0', Mine);
  if ComparePackedVersion(A, Mine) > 0 then begin
    Result := VersionToStr(A);
    if Copy(Result, Length(Result) - 1, 2) = '.0' then Result := Copy(Result, 1, Length(Result) - 2);
  end;
end;

function UserName: String;
begin
  Result := GetEnv('USERDOMAIN') + '\' + GetUserNameString;
end;

// Lets this user change StormDock's folder. Runs as administrator.
function OpenUp(Dir, User: String): Boolean;
var
  Code: Integer;
begin
  Result := False;
  Dir := RemoveBackslashUnlessRoot(Dir);
  if (Length(Dir) < 4) or (Copy(Dir, 2, 2) <> ':\') or (Pos('"', Dir + User) > 0) or not OnlyOurs(Dir) or not ForceDirectories(Dir) then Exit;
  Result := Exec(ExpandConstant('{sys}\icacls.exe'), '"' + Dir + '" /grant "' + User + ':(OI)(CI)M"', '', SW_HIDE, ewWaitUntilTerminated, Code) and (Code = 0);
end;

// A copy of this Setup. Windows refuses to run the file that's running now as administrator, without even asking.
function CopyOfMe: String;
var
  A, B: TFileStream;
begin
  Result := ExpandConstant('{tmp}\StormDockSetup.exe');
  A := TFileStream.Create(ExpandConstant('{srcexe}'), fmOpenRead or fmShareDenyNone);         // (FileCopy can't: Setup has it open)
  try
    B := TFileStream.Create(Result, fmCreate);
    try
      B.CopyFrom(A, A.Size, 1048576);
    finally
      B.Free;
    end;
  finally
    A.Free;
  end;
end;

function GetPermission(Dir: String): String;
var
  Me: String;
  Code: Integer;
  New: Boolean;
begin
  Result := '';
  if not IsAdmin and (TryFolder(Dir) = 0) then begin Grant := False; Exit; end;        // someone has already seen to it
  New := not DirExists(Dir);
  if IsAdmin then begin
    if not OpenUp(Dir, UserName) then Result := 'That folder couldn''t be made ready.';
  end else try
    Me := CopyOfMe;
  except
    Result := 'Setup couldn''t get ready to ask: ' + GetExceptionMessage + '.';
  end;
  if (Result = '') and (Me <> '') and not ShellExec('runas', Me, '/SILENT /OPENUP="' + RemoveBackslashUnlessRoot(Dir) + '" /FORUSER="' + UserName + '"', '', SW_SHOWNORMAL, ewWaitUntilTerminated, Code) then begin
    Log('Asking for permission: ' + IntToStr(Code));
    if Code = 1223 then Result := 'Windows wasn''t given permission.' else Result := 'Windows says: ' + SysErrorMessage(Code) + '.';
  end;
  if (Result = '') and (TryFolder(Dir) <> 0) then Result := 'Windows gave permission, but the folder still can''t be changed.';
  if (Result = '') and New then Granted := Dir;
  if Result <> '' then Result := Result + ' StormDock can''t go in ' + Dir + ' without it, so nothing has been changed.' + #13#10#13#10 + 'Try again, or go back and choose another folder.' else Grant := False;
end;

function CheckFolder: Boolean;
var
  Dir, Why, Newer: String;
begin
  Result := True;
  Grant := False;
  Dir := RemoveBackslashUnlessRoot(Trim(WizardDirValue));
  // (left to Setup's own messages: not a full path, or a drive that isn't there)
  if (Length(Dir) < 4) or ((Copy(Dir, 2, 2) <> ':\') and (Copy(Dir, 1, 2) <> '\\')) or not DirExists(AddBackslash(ExtractFileDrive(Dir))) then Exit;
  Why := FolderProblem(Dir, Grant);
  if Why <> '' then begin
    TaskDialogMsgBox('StormDock Can''t Go In That Folder', Dir + #13#10#13#10 + Why, mbError, MB_OK, ['Choose Another Folder'], 0);
    Result := False;
    Exit;
  end;
  if Grant then
    Result := TaskDialogMsgBox('That Folder Needs An Administrator', Dir + #13#10#13#10 + 'StormDock updates itself, so your account must be able to change its folder. Setup can ask Windows for permission to set that up. It only applies to StormDock''s own folder, and updates then work without asking again.' + #13#10#13#10 + 'Windows asks when you press Install. If you''d rather not, choose another folder; the usual one needs no permission.',
      mbConfirmation, MB_YESNO, ['Use This Folder', 'Choose Another Folder'], IDYES) = IDYES;
  if Result and not Grant and not OnlyOurs(Dir) and not SameFile(Dir, PrevDir) then
    Result := TaskDialogMsgBox('That Folder Has Other Files In It', Dir + #13#10#13#10 + 'StormDock can go in there with them, and uninstalling it leaves them alone. A folder of its own is tidier.', mbConfirmation, MB_YESNO, ['Choose Another Folder', 'Use It Anyway'], 0) = IDNO;
  if not Result then Exit;
  Newer := NewerHere(Dir);
  if Newer <> '' then
    Result := TaskDialogMsgBox('You Have A Newer StormDock', 'StormDock ' + Newer + ' is on this PC, and this Setup has {#AppVersion}. Your settings are kept either way, but the older one may not understand all of them.', mbConfirmation, MB_YESNO, ['Keep ' + Newer, 'Go Back To {#AppVersion}'], 0) = IDNO;
end;

// ---- where backups go ----

function UsualBackups: String;
begin
  Result := ExpandConstant('{userdocs}\StormDock Backups');
end;

function Choice(Name: String): String;
begin
  if not RegQueryStringValue(HKCU, ChoiceKey, Name, Result) then Result := '';
  Result := RemoveBackslashUnlessRoot(Result);
end;

function BackupsNow: String;
begin
  Result := Choice('BackupFolder');
  if Result = '' then Result := UsualBackups;
end;

function AnyLike(Dir, Pattern: String): Boolean;
var
  F: TFindRec;
begin
  Result := FindFirst(AddBackslash(Dir) + Pattern, F);
  if Result then FindClose(F);
end;

function HasBackups(Dir: String): Boolean;
begin
  Result := AnyLike(Dir, 'StormDock ????-??-?? ??-??-??-???.ini') or AnyLike(Dir + '\Desktop Icons', 'Icons ????-??-?? ??-??-??.txt') or AnyLike(Dir + '\Windows Icons', '* ????-??-?? ??-??-??.txt') or AnyLike(Dir + '\Windows Sounds', '* ????-??-?? ??-??-??.txt') or AnyLike(Dir + '\Windows Cursors', '* ????-??-?? ??-??-??.txt') or AnyLike(Dir + '\Saved Setups', '* ????-??-?? ??-??-??-???*.stormdock') or AnyLike(Dir + '\Window Skins', '* ????-??-?? ??-??-??-???.stormskin');
end;

// A folder of their own, not loose among other things.
function OwnFolder(Dir: String): String;
var
  F: TFindRec;
  Other: Boolean;
begin
  Result := RemoveBackslashUnlessRoot(Trim(Dir));
  if SameFile(Result, BackupsNow) or (CompareText(ExtractFileName(Result), 'StormDock Backups') = 0) or HasBackups(Result) then Exit;
  Other := Length(Result) <= 3;
  if not Other and FindFirst(AddBackslash(Result) + '*', F) then try
    repeat if (F.Name <> '.') and (F.Name <> '..') then Other := True; until Other or not FindNext(F);
  finally
    FindClose(F);
  end;
  if Other then Result := AddBackslash(Result) + 'StormDock Backups';
end;

// '' when backups can go in Dir. The one in use now always can: its drive may only be unplugged, and StormDock copes with that.
function BackupProblem(Dir: String): String;
begin
  Result := '';
  if SameFile(Dir, BackupsNow) then Exit;
  if Copy(Dir, 1, 2) = '\\' then Result := 'That folder is on another PC. The main backup is written after every change, so it has to be on this one. You can add a second copy on the network later, in Settings.'
  else if (Length(Dir) < 4) or (Copy(Dir, 2, 2) <> ':\') then Result := 'Enter a full folder, with its drive, such as D:\StormDock Backups.'
  else if OnNetwork(Dir) then Result := 'That drive is on another PC. The main backup is written after every change, so it has to be on this one. You can add a second copy on the network later, in Settings.'
  else if not DirExists(AddBackslash(ExtractFileDrive(Dir))) then Result := 'There is no drive ' + ExtractFileDrive(Dir) + ' on this PC just now.'
  else if Within(Dir, ExpandConstant('{userappdata}\StormDock')) then Result := 'That''s where your settings are kept. If that folder is lost, the backups would be lost with it.'
  else if Within(Dir, ExpandConstant('{commonpf64}')) or Within(Dir, ExpandConstant('{commonpf32}')) or Within(Dir, ExpandConstant('{win}')) or (TryFolder(Dir) <> 0) then Result := 'Your account can''t save files there.';
end;

function CheckBackups: Boolean;
var
  Dir, Why: String;
  Button: Integer;
begin
  Dir := OwnFolder(BackupPage.Values[0]);
  Why := BackupProblem(Dir);
  Result := Why = '';
  if not Result then begin
    TaskDialogMsgBox('Backups Can''t Go In That Folder', Trim(Dir + #13#10#13#10 + Why), mbError, MB_OK, ['Choose Another Folder'], 0);
    Exit;
  end;
  MoveBackups := False;
  if not SameFile(Dir, BackupsNow) and HasBackups(BackupsNow) then begin
    Why := 'If you leave them there they stay safe, but you can''t restore them from Settings.';
    if SameFile(BackupsNow, UsualBackups) then Why := 'If you leave them there, you can still restore them from Settings.';
    Button := TaskDialogMsgBox('Move Your Backups Too?', 'You already have backups in:' + #13#10 + BackupsNow + #13#10#13#10 + 'StormDock can move them to the new folder when it next opens. ' + Why, mbConfirmation, MB_YESNOCANCEL, ['Move Them', 'Leave Them There', 'Cancel'], 0);
    Result := (Button = IDYES) or (Button = IDNO);
    MoveBackups := Button = IDYES;
  end;
  if Result then BackupPage.Values[0] := Dir;
end;

procedure SetBackups(Dir: String);
var
  Was: String;
begin
  Was := BackupsNow;
  if SameFile(Dir, Was) then Exit;
  if MoveBackups and HasBackups(Was) then RegWriteStringValue(HKCU, ChoiceKey, 'MoveBackupsFrom', Was);
  if SameFile(Dir, UsualBackups) then RegDeleteValue(HKCU, ChoiceKey, 'BackupFolder') else RegWriteStringValue(HKCU, ChoiceKey, 'BackupFolder', Dir);
  RegDeleteKeyIfEmpty(HKCU, ChoiceKey);
end;

// ---- Setup ----

procedure BrowseBackups(Sender: TObject);
var
  Dir: String;
begin
  Dir := BackupPage.Values[0];
  if BrowseForFolder('Choose where StormDock keeps its backups.', Dir, True) then BackupPage.Values[0] := OwnFolder(Dir);
end;

procedure InitializeWizard;
var
  Browse: TNewButton;
begin
  BackupPage := CreateInputQueryPage(wpSelectDir, 'Where Should Backups Go?', 'StormDock keeps a dated copy of your settings after every change.', 'The usual folder is a good choice. Another drive is safer still, in case this one fails. You can change it later in Settings, under Backups.');
  BackupPage.Add('Backup folder:', False);
  Browse := TNewButton.Create(BackupPage);
  Browse.Parent := BackupPage.Surface;
  Browse.Caption := 'B&rowse...';
  Browse.Width := WizardForm.DirBrowseButton.Width; Browse.Height := WizardForm.DirBrowseButton.Height;
  Browse.Left := BackupPage.SurfaceWidth - Browse.Width;
  BackupPage.Edits[0].Width := Browse.Left - ScaleX(10);
  Browse.Top := BackupPage.Edits[0].Top + (BackupPage.Edits[0].Height - Browse.Height) div 2;
  Browse.OnClick := @BrowseBackups;
  BackupPage.Values[0] := BackupsNow;
end;

// Does it start with Windows now? (Turned off in Task Manager counts as no: Windows notes that beside it, with an odd number.)
function StartsNow: Boolean;
var
  B: AnsiString;
begin
  Result := RegValueExists(HKCU, RunKey, 'StormDock');
  if Result and RegQueryBinaryValue(HKCU, ApprovedKey, 'StormDock', B) and (Length(B) > 0) then Result := Ord(B[1]) mod 2 = 0;
end;

function InitializeSetup: Boolean;
var
  Dir: String;
begin
  Dir := ExpandConstant('{param:OPENUP|}');         // this Setup again, as administrator, only to open up the folder
  if Dir <> '' then begin
    if IsAdmin then OpenUp(Dir, ExpandConstant('{param:FORUSER|}'));
    Result := False;
    Exit;
  end;
  Result := True;
  if not RegQueryStringValue(HKCU, UninstallKey, 'InstallLocation', PrevDir) then PrevDir := '';
  PrevDir := RemoveBackslashUnlessRoot(PrevDir);
end;

function NextButtonClick(PageID: Integer): Boolean;
var
  Why: String;
begin
  Result := True;
  if WizardSilent then Exit;
  if PageID = wpSelectDir then Result := CheckFolder;
  if PageID = BackupPage.ID then Result := CheckBackups;
  if (PageID = wpReady) and Grant then begin
    Why := GetPermission(WizardDirValue);
    if Why <> '' then TaskDialogMsgBox('That Folder Still Needs An Administrator', Why, mbError, MB_OK, ['OK'], 0);
    Result := Why = '';
  end;
end;

// Shows what's so now, not what was ticked last time: it may have been changed in StormDock since.
procedure CurPageChanged(PageID: Integer);
begin
  if (PageID <> wpSelectTasks) or TasksSeen then Exit;
  TasksSeen := True;
  if StartsNow then WizardSelectTasks('startup') else if Updating or UsualRunning then WizardSelectTasks('!startup');
end;

function UpdateReadyMemo(Space, NewLine, UserInfo, Dir, SetupType, Components, Group, Tasks: String): String;
begin
  Result := Dir + NewLine;
  if Grant then Result := Result + Space + '(Windows will ask for permission)' + NewLine;
  Result := Result + NewLine + 'Backups go in:' + NewLine + Space + BackupPage.Values[0] + NewLine;
  if MoveBackups then Result := Result + Space + '(the ones you have are moved there)' + NewLine;
  if Updating and not SameFile(PrevDir, WizardDirValue) then Result := Result + NewLine + 'Moves from:' + NewLine + Space + PrevDir + NewLine;
  if Tasks <> '' then Result := Result + NewLine + Tasks + NewLine;
  if UsualRunning then Result := Result + NewLine + 'StormDock is running. It will be closed, then opened again.' + NewLine;
  if FileExists(ExpandConstant('{userappdata}\StormDock\settings.ini')) then Result := Result + NewLine + 'Your icons and settings are kept.' + NewLine;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Dir: String;
  Admin: Boolean;
begin
  Dir := ExpandConstant('{app}');
  Result := '';
  if WizardSilent then begin
    Result := FolderProblem(Dir, Admin);
    if Admin and IsAdmin then begin if not OpenUp(Dir, UserName) then Result := 'That folder couldn''t be made ready.'; end
    else if Admin then Result := Dir + ' needs an administrator. Run Setup without /SILENT to be asked for permission, or choose another folder with /DIR=.';
    if (Result = '') and (NewerHere(Dir) <> '') and (ExpandConstant('{param:OLDER|no}') = 'no') then Result := 'StormDock ' + NewerHere(Dir) + ' is already here, and this Setup has {#AppVersion}. Add /OLDER=yes to go back to it.';
    if (Result = '') and (ExpandConstant('{param:BACKUPS|}') <> '') then begin
      BackupPage.Values[0] := OwnFolder(ExpandConstant('{param:BACKUPS|}'));
      MoveBackups := CompareText(ExpandConstant('{param:MOVEBACKUPS|yes}'), 'no') <> 0;
      Result := BackupProblem(BackupPage.Values[0]);
      if Result <> '' then Result := 'Backups can''t go in ' + BackupPage.Values[0] + '. ' + Result;
    end;
    if Result <> '' then Exit;
  end;
  Result := CloseOrAsk(Dir, True, WizardSilent);
  if (Result = '') and Updating and not SameFile(PrevDir, Dir) then Result := CloseOrAsk(PrevDir, False, WizardSilent);
end;

// Is this window-skin part not there yet, or damaged? Its name ends in the start of its own SHA-256.
function PartMissing(Name: String): Boolean;
var
  Path: String;
begin
  Path := ExpandConstant('{app}\') + Name;
  Result := True;
  if FileExists(Path) then try
    Result := Pos('-' + Copy(GetSHA256OfFile(Path), 1, 16) + '.', Lowercase(Name)) = 0;
  except
    Log('Can''t read ' + Path + ': ' + GetExceptionMessage);
  end;
end;

// The window-skin parts in a folder StormDock is leaving. A program that had one keeps the file open until it closes, so a file that can't be
// deleted is moved to the temporary folder instead: Windows allows that, and tidies up there by itself.
procedure RemoveParts(Dir: String);
var
  F: TFindRec;
begin
  Dir := AddBackslash(Dir);
  if not FindFirst(Dir + 'StormSkin*', F) then Exit;
  try
    repeat
      if not DeleteFile(Dir + F.Name) and not RenameFile(Dir + F.Name, AddBackslash(GetEnv('TEMP')) + GetDateTimeString('yyyymmddhhnnss', '-', ':') + '-' + F.Name) then Log('Still in use, so left: ' + Dir + F.Name);
    until not FindNext(F);
  finally
    FindClose(F);
  end;
end;

// StormDock's own files in a folder it's no longer in. Anything else there is left.
procedure ClearFolder(Dir: String);
var
  F: TFindRec;
begin
  Dir := AddBackslash(Dir);
  DeleteFile(Dir + 'StormDock.exe'); DeleteFile(Dir + 'StormDock.old.exe'); DeleteFile(Dir + 'StormDock.new.exe'); DeleteFile(Dir + 'StormDock.failed.exe'); DeleteFile(Dir + 'LICENSE.txt');
  RemoveParts(Dir);
  if FindFirst(Dir + 'unins0??.*', F) then try
    repeat DeleteFile(Dir + F.Name); until not FindNext(F);
  finally
    FindClose(F);
  end;
  RemoveDir(Dir);
end;

procedure CurStepChanged(Step: TSetupStep);
var
  Wanted: Boolean;
begin
  if Step <> ssPostInstall then Exit;
  Installed := True;
  SetBackups(BackupPage.Values[0]);
  // (a silent update asks nothing, so it stays as it was)
  if Updating and not TasksSeen then Wanted := StartsNow else Wanted := WizardIsTaskSelected('startup');
  if Wanted then begin
    RegWriteStringValue(HKCU, RunKey, 'StormDock', ExpandConstant('"{app}\StormDock.exe" --as-before'));       // (it comes back as it was left, with or without the dock)
    if not StartsNow then RegDeleteValue(HKCU, ApprovedKey, 'StormDock');
  end else if not Updating or TasksSeen then RegDeleteValue(HKCU, RunKey, 'StormDock');
  if Updating and not SameFile(PrevDir, ExpandConstant('{app}')) then ClearFolder(PrevDir);
end;

procedure DeinitializeSetup;
var
  Exe: String;
begin
  if (Granted <> '') and not Installed then RemoveDir(Granted);       // (only when it's empty)
  if ClosedExe = '' then Exit;
  Exe := ClosedExe;
  if Installed then Exe := ExpandConstant('{app}\StormDock.exe');
  if FileExists(Exe) and not UsualRunning then OpenDock(Exe);
end;

// ---- Uninstall ----

function Given(Name: String): Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do if CompareText(ParamStr(I), Name) = 0 then Result := True;
end;

procedure Place(Form: TSetupForm; T: TNewStaticText; Caption: String; Left, W: Integer; var Y: Integer);
begin
  T.Parent := Form; T.AutoSize := False; T.WordWrap := True; T.Left := Left; T.Top := Y; T.Width := W - Left; T.Caption := Caption; T.AdjustHeight;
  Y := Y + T.Height;
end;

procedure Tick(Form: TSetupForm; C: TNewCheckBox; Caption: String; W: Integer; var Y: Integer);
begin
  C.Parent := Form; C.Left := ScaleX(20); C.Top := Y; C.Width := W - C.Left; C.Height := ScaleY(20); C.Caption := Caption;
  Y := Y + C.Height + ScaleY(2);
end;

function AskWhatToKeep: Boolean;
var
  Form: TSetupForm;
  Head, Text, Note1, Note2: TNewStaticText;
  Settings, Backups: TNewCheckBox;
  Go, Cancel: TNewButton;
  W, Y: Integer;
  Also: String;
begin
  if not SameFile(BackupsNow, UsualBackups) and HasBackups(UsualBackups) then Also := #13#10 + UsualBackups;
  Form := CreateCustomForm(ScaleX(470), ScaleY(290), False, False);
  try
    Form.Caption := 'Uninstall StormDock';
    W := Form.ClientWidth - ScaleX(20);
    Y := ScaleY(18);
    Head := TNewStaticText.Create(Form);
    Head.Font.Size := 12;
    Place(Form, Head, 'What Should Be Kept?', ScaleX(20), W, Y);
    Y := Y + ScaleY(8);
    Text := TNewStaticText.Create(Form);
    Place(Form, Text, 'StormDock closes, and your desktop and Windows'' icons, sounds and cursors go back to how they were if you changed them. Your settings, saved setups, imported packs and backups stay on this PC, ready if you install it again, unless you tick them here.', ScaleX(20), W, Y);
    Y := Y + ScaleY(14);
    Settings := TNewCheckBox.Create(Form);
    Tick(Form, Settings, 'Also delete my settings, saved setups and imported packs', W, Y);
    Note1 := TNewStaticText.Create(Form);
    Place(Form, Note1, ExpandConstant('{userappdata}\StormDock'), ScaleX(38), W, Y);
    Y := Y + ScaleY(12);
    Backups := TNewCheckBox.Create(Form);
    Tick(Form, Backups, 'Also delete my StormDock backups', W, Y);
    Note2 := TNewStaticText.Create(Form);
    Place(Form, Note2, BackupsNow + Also + #13#10 + 'What you delete here can''t be brought back. A second backup folder you chose in Settings is left alone.', ScaleX(38), W, Y);
    Y := Y + ScaleY(20);
    Go := TNewButton.Create(Form);
    Cancel := TNewButton.Create(Form);
    Go.Parent := Form; Go.Caption := 'Continue'; Go.ModalResult := mrOk; Go.Default := True;
    Cancel.Parent := Form; Cancel.Caption := 'Cancel'; Cancel.ModalResult := mrCancel; Cancel.Cancel := True;
    Go.Width := ScaleX(90); Go.Height := ScaleY(25); Go.Top := Y;
    Cancel.Width := Go.Width; Cancel.Height := Go.Height; Cancel.Top := Y;
    Cancel.Left := W - Cancel.Width; Go.Left := Cancel.Left - ScaleX(10) - Go.Width;
    Form.ClientHeight := Y + Go.Height + ScaleY(16);
    Form.ActiveControl := Go;
    Result := Form.ShowModal = mrOk;
    DropSettings := Settings.Checked;
    DropBackups := Backups.Checked;
  finally
    Form.Free;
  end;
end;

function InitializeUninstall: Boolean;
begin
  DropSettings := Given('/REMOVESETTINGS');
  DropBackups := Given('/REMOVEBACKUPS');
  Result := UninstallSilent or AskWhatToKeep;
  if Result then Result := CloseOrAsk(ExpandConstant('{app}'), False, UninstallSilent) = '';
end;

// StormDock's helper puts the desktop's icons back as it closes. If both were ended at once some time ago they're still hidden: put them back.
procedure ShowDesktopIcons;
var
  Prog, Def, List: HWND;
  H: THandle;
  Owner, Off: DWORD;
begin
  Prog := FindWindowEx(0, 0, 'Progman', 0);
  Def := 0;
  if Prog <> 0 then Def := FindWindowEx(Prog, 0, 'SHELLDLL_DefView', 0);
  Prog := 0;
  while Def = 0 do begin
    Prog := FindWindowEx(0, Prog, 'WorkerW', 0);
    if Prog = 0 then Exit;
    Def := FindWindowEx(Prog, 0, 'SHELLDLL_DefView', 0);
  end;
  List := FindWindowEx(Def, 0, 'SysListView32', 0);
  if List = 0 then Exit;
  Owner := GetProp(List, 'StormDockFences');
  if Owner = 0 then Exit;
  H := OpenProcess(SYNCHRONIZE, False, Owner);
  if H <> 0 then begin                    // (another StormDock that's still running has them)
    Off := WaitForSingleObject(H, 0);
    CloseHandle(H);
    if Off <> 0 then Exit;
  end;
  Log('Putting the desktop''s icons back');
  RemoveProp(List, 'StormDockFences');
  RemoveProp(List, 'StormDockGuard');
  EnableWindow(List, True);
  if not RegQueryDWordValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced', 'HideIcons', Off) or (Off = 0) then ShowWindow(List, 8);
end;

// Only files with the names StormDock gives them: people keep other things in there too.
procedure DeleteLike(Dir, Pattern: String);
var
  F: TFindRec;
begin
  if not FindFirst(AddBackslash(Dir) + Pattern, F) then Exit;
  try
    repeat
      if F.Attributes and FILE_ATTRIBUTE_DIRECTORY = 0 then DeleteFile(AddBackslash(Dir) + F.Name);
    until not FindNext(F);
  finally
    FindClose(F);
  end;
end;

procedure RemoveBackups(Dir: String);
begin
  if (Length(Dir) < 4) or (Copy(Dir, 2, 2) <> ':\') then Exit;
  DeleteLike(Dir, 'StormDock ????-??-?? ??-??-??-???.ini*');
  DeleteLike(Dir + '\Desktop Icons', 'Icons ????-??-?? ??-??-??.txt*');
  RemoveDir(Dir + '\Desktop Icons');
  DeleteLike(Dir + '\Windows Icons', 'First ????-??-?? ??-??-??.txt*');
  DeleteLike(Dir + '\Windows Icons', 'Icons ????-??-?? ??-??-??.txt*');
  RemoveDir(Dir + '\Windows Icons');
  DeleteLike(Dir + '\Windows Sounds', 'First ????-??-?? ??-??-??.txt*');
  DeleteLike(Dir + '\Windows Sounds', 'Sounds ????-??-?? ??-??-??.txt*');
  RemoveDir(Dir + '\Windows Sounds');
  DeleteLike(Dir + '\Windows Cursors', 'First ????-??-?? ??-??-??.txt*');
  DeleteLike(Dir + '\Windows Cursors', 'Cursors ????-??-?? ??-??-??.txt*');
  RemoveDir(Dir + '\Windows Cursors');
  DeleteLike(Dir + '\Saved Setups', '* ????-??-?? ??-??-??-???.stormdock*');
  DeleteLike(Dir + '\Saved Setups', '* ????-??-?? ??-??-??-??? (Deleted).stormdock*');
  RemoveDir(Dir + '\Saved Setups');
  DeleteLike(Dir + '\Window Skins', '* ????-??-?? ??-??-??-???.stormskin*');
  RemoveDir(Dir + '\Window Skins');
  RemoveDir(Dir);
end;

// (Skin Parts: where a StormDock.exe on its own keeps them)
procedure RemoveSkinParts;
begin
  RemoveParts(ExpandConstant('{app}'));
  if UsualRunning then Exit;
  RemoveParts(ExpandConstant('{userappdata}\StormDock\Skin Parts'));
  RemoveDir(ExpandConstant('{userappdata}\StormDock\Skin Parts'));
end;

function IconState: String;
begin
  Result := ExpandConstant('{localappdata}\StormDock Windows Icons');
end;

// Windows' icons go back to what they were before StormDock's, while StormDock.exe is still here to do it. Its copies of the icons are only
// deleted once nothing points at them, so whatever happens Windows is never left with icons that are gone.
procedure PutIconsBack;
var
  Ask, Reg: String;
  Code: Integer;
begin
  if UsualRunning or not DirExists(IconState) then Exit;
  if not UninstallSilent then Ask := ' ask';           // ordinary folders are changed for the whole PC, so Windows asks for an administrator
  Reg := IconState + '\Put Back What I Had.reg';
  if Exec(ExpandConstant('{app}\StormDock.exe'), '--windows-icons uninstall' + Ask, '', SW_HIDE, ewWaitUntilTerminated, Code) and ((Code = 0) or (Code = 1)) then
    Log('Windows'' icons: ' + IntToStr(Code))
  else if FileExists(Reg) and Exec(ExpandConstant('{sys}\reg.exe'), 'import "' + Reg + '"', '', SW_HIDE, ewWaitUntilTerminated, Code) then
    Log('Windows'' icons, from the .reg file: ' + IntToStr(Code));
end;

// The same for Windows' sounds and cursors.
function SenseState(What: String): String;
begin
  Result := ExpandConstant('{localappdata}\StormDock Windows ') + What;
end;

procedure PutSensesBack(What: String);
var
  Reg: String;
  Code: Integer;
begin
  if UsualRunning or not DirExists(SenseState(What)) then Exit;
  Reg := SenseState(What) + '\Put Back What I Had.reg';
  if Exec(ExpandConstant('{app}\StormDock.exe'), '--windows-' + Lowercase(What) + ' uninstall', '', SW_HIDE, ewWaitUntilTerminated, Code) and ((Code = 0) or (Code = 1)) then
    Log('Windows'' ' + What + ': ' + IntToStr(Code))
  else if FileExists(Reg) and Exec(ExpandConstant('{sys}\reg.exe'), 'import "' + Reg + '"', '', SW_HIDE, ewWaitUntilTerminated, Code) then
    Log('Windows'' ' + What + ', from the .reg file: ' + IntToStr(Code));
end;

// Windows' accent colour, if StormDock was stopped before it could put that back.
procedure PutAccentBack;
var
  Reg: String;
  Code: Integer;
begin
  Reg := ExpandConstant('{userappdata}\StormDock\Put Back My Colour.reg');
  if UsualRunning or not FileExists(Reg) then Exit;
  if Exec(ExpandConstant('{app}\StormDock.exe'), '--accent-back', '', SW_HIDE, ewWaitUntilTerminated, Code) and (Code = 0) then
    Log('Windows'' accent colour: put back')
  else if Exec(ExpandConstant('{sys}\reg.exe'), 'import "' + Reg + '"', '', SW_HIDE, ewWaitUntilTerminated, Code) then
    Log('Windows'' accent colour, from the .reg file: ' + IntToStr(Code));
end;

procedure RemoveSenses(Dir, What: String);
begin
  DelTree(Dir + '\' + What, True, True, True);
  if not DirExists(SenseState(What) + '\In Use') then begin
    DeleteLike(SenseState(What), '*.txt*');
    DeleteLike(SenseState(What), 'Put Back *.reg*');
    DeleteLike(SenseState(What), 'Sign In.wav');
    RemoveDir(SenseState(What));
  end;
end;

procedure RemoveData;
var
  Dir: String;
begin
  if DropSettings then begin
    Dir := ExpandConstant('{userappdata}\StormDock');
    DeleteLike(Dir, 'settings.ini*');
    DeleteLike(Dir, 'update.ini');
    DelTree(Dir + '\Icon Sets', True, True, True);
    DelTree(Dir + '\System Icons', True, True, True);
    RemoveSenses(Dir, 'Sounds');
    RemoveSenses(Dir, 'Cursors');
    // (while Windows still uses an icon in there, the way back stays too)
    DeleteLike(IconState + '\Tray', '*.ico');
    RemoveDir(IconState + '\Tray');
    if not DirExists(IconState + '\In Use') then begin
      DeleteLike(IconState, '*.txt*');
      DeleteLike(IconState, 'Put Back *.reg*');
      RemoveDir(IconState);
    end;
    DeleteLike(Dir + '\Setups', '*.stormdock');
    DeleteLike(Dir + '\Setups', '*.stormdock.new');
    DeleteLike(Dir + '\Setups', '*.stormdock.damaged');
    RemoveDir(Dir + '\Setups');
    DeleteLike(Dir + '\Window Skins', '*.stormskin');
    RemoveDir(Dir + '\Window Skins');
    DeleteLike(Dir, 'window-skins.state');
    DeleteLike(Dir, 'window-accent.state');
    DeleteLike(Dir, 'Put Back My Colour.reg');
    RemoveDir(Dir);
  end;
  // The choice of folder stays for as long as there are backups in it, so StormDock finds them if it's installed again.
  if DropBackups then begin
    RemoveBackups(BackupsNow);
    RemoveBackups(UsualBackups);
    RemoveBackups(Choice('MoveBackupsFrom'));
    RegDeleteValue(HKCU, ChoiceKey, 'MoveBackupsFrom');
    if DropSettings then RegDeleteValue(HKCU, ChoiceKey, 'BackupFolder');
    RegDeleteKeyIfEmpty(HKCU, ChoiceKey);
  end;
end;

procedure CurUninstallStepChanged(Step: TUninstallStep);
var
  S: String;
begin
  if Step = usUninstall then begin
    ShowDesktopIcons;
    PutIconsBack;
    PutSensesBack('Sounds');
    PutSensesBack('Cursors');
    PutAccentBack;
    RemoveSkinParts;
    // Its own startup entry, not one for a copy kept somewhere else.
    if not RegQueryStringValue(HKCU, RunKey, 'StormDock', S) then S := '';
    StringChangeEx(S, ' --as-before', '', True);
    if (S <> '') and SameFile(RemoveQuotes(S), ExpandConstant('{app}\StormDock.exe')) then begin
      RegDeleteValue(HKCU, RunKey, 'StormDock');
      RegDeleteValue(HKCU, ApprovedKey, 'StormDock');
    end;
  end;
  if (Step = usPostUninstall) and (DropSettings or DropBackups) then begin
    if not UsualRunning then RemoveData
    else begin
      S := 'Another copy of StormDock is running and using your settings and backups, so they were kept.';
      Log(S);
      if not UninstallSilent then TaskDialogMsgBox('Your Settings Were Kept', S, mbInformation, MB_OK, ['OK'], 0);
    end;
  end;
end;

// Changed their mind after StormDock was closed: open it again.
procedure DeinitializeUninstall;
begin
  if (ClosedExe <> '') and FileExists(ClosedExe) and not UsualRunning then OpenDock(ClosedExe);
end;
