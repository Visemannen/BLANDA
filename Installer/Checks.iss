// Copyright 2026 Wiseman. SPDX-License-Identifier: AGPL-3.0-only
// Shared by the setup and the built-in uninstaller. Never walk through links.
type
  TFileIdentity = record
    Attr, C1, C2, A1, A2, W1, W2, Volume, SizeHi, SizeLo, Links, IndexHi, IndexLo: Cardinal;
  end;

var
  PartialScan: Boolean;

function Attributes(Path: String): Cardinal;
  external 'GetFileAttributesW@kernel32.dll stdcall';
function DriveKind(Root: String): Cardinal;
  external 'GetDriveTypeW@kernel32.dll stdcall';
function OpenLocal(Path: String; Access, Share: Cardinal; Sec: UINT_PTR;
  Mode, Flags: Cardinal; Template: THandle): THandle;
  external 'CreateFileW@kernel32.dll stdcall';
function FileInfo(H: THandle; var Info: TFileIdentity): Boolean;
  external 'GetFileInformationByHandle@kernel32.dll stdcall';
function ReleaseHandle(H: THandle): Boolean;
  external 'CloseHandle@kernel32.dll stdcall';
function DesktopShell: HWND;
  external 'GetShellWindow@user32.dll stdcall';
function WindowProcess(W: HWND; var Pid: Cardinal): Cardinal;
  external 'GetWindowThreadProcessId@user32.dll stdcall';
function OpenProcessForQuery(Access: Cardinal; Inherit: Boolean; Pid: Cardinal): THandle;
  external 'OpenProcess@kernel32.dll stdcall';
function ProcessToken(H: THandle; Rights: Cardinal; var Token: THandle): Boolean;
  external 'OpenProcessToken@advapi32.dll stdcall';
function KnownFolder(W: HWND; Id: Integer; Token: THandle; Flags: Cardinal; Buffer: String): Integer;
  external 'SHGetFolderPathW@shell32.dll stdcall';

// Query the desktop user in this session even if another account approved UAC.
// CSIDL_FLAG_DONT_VERIFY avoids opening a redirected location during lookup.
function SessionLocalData: String;
var
  Pid: Cardinal;
  Process, Token: THandle;
  Buffer: String;
begin
  Result := '';
  if WindowProcess(DesktopShell, Pid) = 0 then Exit;
  Process := OpenProcessForQuery($1000, False, Pid);
  if Process = 0 then Exit;
  try
    if not ProcessToken(Process, $C, Token) then Exit;
    try
      SetLength(Buffer, 260);
      if KnownFolder(0, $401C, Token, 0, Buffer) = 0 then
        Result := Copy(Buffer, 1, Pos(#0, Buffer) - 1);
    finally
      ReleaseHandle(Token);
    end;
  finally
    ReleaseHandle(Process);
  end;
end;

function PathError(Path: String): String;
begin
  Result := 'Setup cannot safely check this BLANDA location:' + #13#10 + Path + #13#10 +
       'Check that it is a local folder you can access. Leave other plug-ins in place.';
end;

// Have = False means genuinely absent. An access error is never absence.
function LocalPath(Path: String; var Have: Boolean): Boolean;
var
  I: Integer;
  Part: String;
  A, Err: Cardinal;
begin
  Result := False;
  Have := False;
  if (Length(Path) < 3) or (Copy(Path, 2, 2) <> ':\') then Exit;
  if DriveKind(Copy(Path, 1, 3)) <> 3 then Exit;
  for I := 4 to Length(Path) do begin
    if (Path[I] = '\') or (I = Length(Path)) then begin
      if Path[I] = '\' then Part := Copy(Path, 1, I-1) else Part := Path;
      A := Attributes(Part);
      if A = $FFFFFFFF then begin
        Err := DLLGetLastError;
        Result := (Err = 2) or (Err = 3);
        Exit;
      end;
      if (A and $400) <> 0 then Exit;
      if (I < Length(Path)) and ((A and $10) = 0) then Exit;
    end;
  end;
  Have := True;
  Result := True;
end;

function SingleFile(Path: String): Boolean;
var
  H: THandle;
  Info: TFileIdentity;
begin
  Result := False;
  H := OpenLocal(Path, 0, 7, 0, 3, $00200000, 0);
  if H = THandle(-1) then Exit;
  try
    if FileInfo(H, Info) then Result := (Info.Links = 1) and ((Info.Attr and $410) = 0);
  finally
    ReleaseHandle(H);
  end;
end;

function WalkVst(Dir: String; IsTarget, Removing: Boolean; Depth: Integer): String;
var
  F: TFindRec;
  Path, Name: String;
  A: Cardinal;
  Candidate: Boolean;
begin
  Result := '';
  if Depth > 64 then begin PartialScan := True; Exit; end;
  A := Attributes(Dir);
  if (A and $410) <> $10 then begin
    if Depth = 0 then Result := PathError(Dir) else PartialScan := True;
    Exit;
  end;
  if not FindFirst(Dir + '\*', F) then begin
    if Depth = 0 then Result := PathError(Dir) else PartialScan := True;
    Exit;
  end;
  try
    repeat
      if (F.Name <> '.') and (F.Name <> '..') then begin
        Path := Dir + '\' + F.Name;
        Name := Lowercase(F.Name);
        Candidate := (Copy(Name, 1, 6) = 'blanda') and (ExtractFileExt(Name) = '.vst3');
        // Use the directory entry itself. Never query the destination of a link.
        if Candidate then begin
          if ((F.Attributes and $400) <> 0) or not IsTarget or (Depth <> 0) or
            (Removing and ((Name <> 'blanda.vst3') or ((F.Attributes and $10) <> 0))) then begin
            Result := 'Check this copy of BLANDA before continuing:' + #13#10 + Path + #13#10 +
              'Keep only one local copy of BLANDA in your plug-in folders.';
            Exit;
          end;
          if ((F.Attributes and $10) = 0) and not SingleFile(Path) then begin
            Result := PathError(Path);
            Exit;
          end;
        end else if (F.Attributes and $400) <> 0 then begin
          PartialScan := True;
        end else if (F.Attributes and $10) <> 0 then begin
          Result := WalkVst(Path, False, Removing, Depth + 1);
          if Result <> '' then Exit;
        end;
      end;
    until not FindNext(F);
  finally
    FindClose(F);
  end;
end;

function CheckRoot(Dir: String; IsTarget, Removing: Boolean): String;
var
  Exists: Boolean;
begin
  Result := '';
  if not LocalPath(Dir, Exists) then begin Result := PathError(Dir); Exit; end;
  if Exists then Result := WalkVst(Dir, IsTarget, Removing, 0);
end;

function ReviewLocations(Removing: Boolean): String;
var
  Dir, UserData, Active, Name: String;
  Have: Boolean;
  F: TFindRec;
begin
  PartialScan := False;
  Result := CheckRoot(ExpandConstant('{commoncf64}\VST3'), True, Removing);
  if Result <> '' then Exit;
  UserData := ExpandConstant('{localappdata}');
  Active := SessionLocalData;
  if Active = '' then PartialScan := True
  else begin
    Result := CheckRoot(Active + '\Programs\Common\VST3', False, Removing);
    if Result <> '' then Exit;
  end;
  if CompareText(UserData, Active) <> 0 then begin
    Result := CheckRoot(UserData + '\Programs\Common\VST3', False, Removing);
    if Result <> '' then Exit;
  end;
  Dir := ExpandConstant('{autopf}\Wiseman\BLANDA');
  if not LocalPath(Dir, Have) then begin Result := PathError(Dir); Exit; end;
  if not Have then Exit;
  if not FindFirst(Dir + '\*', F) then begin Result := PathError(Dir); Exit; end;
  try
    repeat
      Name := Lowercase(F.Name);
      if (Name = 'notices.txt') or (Copy(Name, 1, 5) = 'unins') then begin
        if ((F.Attributes and $410) <> 0) or not SingleFile(Dir + '\' + F.Name) then begin
          Result := PathError(Dir + '\' + F.Name);
          Exit;
        end;
        if Name = 'notices.txt' then begin
          try
            Name := GetSHA256OfFile(Dir + '\' + F.Name);
            if (CompareText(Name, '{#NoticeHash}') <> 0) and
              (Removing or (CompareText(Name, '93880AC22CB666DCBB601C0A47556328AA12BD3225AD49D39A8B69E2009A199B') <> 0)) then begin
              Result := 'The BLANDA notices have changed. Check ' + Dir + '\' + F.Name;
              Exit;
            end;
          except
            Result := PathError(Dir + '\' + F.Name);
            Exit;
          end;
        end;
      end;
    until not FindNext(F);
  finally
    FindClose(F);
  end;
end;

function ScanNote: String;
begin
  Result := 'Some folders could not be checked. Look for other copies of BLANDA in your own plug-in folders and any extra folders used by your audio host. Leave other plug-ins in place.';
end;
