; Copyright 2026 Wiseman. SPDX-License-Identifier: AGPL-3.0-only
#include BuildRoot + "\Version.iss"

[Setup]
AppId=Wiseman.BLANDA.VST3.x64
AppName=BLANDA
AppVersion={#BlandaVersion}
AppVerName=BLANDA {#BlandaVersion}
AppPublisher=Wiseman
VersionInfoCompany=Wiseman
VersionInfoVersion={#FileVersion}
VersionInfoProductVersion={#BlandaVersion}
VersionInfoDescription=BLANDA VST3 Setup
AppCopyright=Copyright 2026 Wiseman
DefaultDirName={autopf}\Wiseman\BLANDA
UsePreviousAppDir=no
UsePreviousTasks=no
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=no
DisableReadyPage=no
DisableFinishedPage=no
PrivilegesRequired=admin
SetupArchitecture=x64
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
CloseApplications=no
RestartApplications=no
AllowCancelDuringInstall=no
SetupMutex=Global\Wiseman.BLANDA.Install.x64
UninstallDisplayName=BLANDA {#BlandaVersion} (VST3)
WizardStyle=classic dynamic
WizardSmallImageFile={#BuildRoot}\Blanda.png
InfoBeforeFile={#BuildRoot}\Notices.txt
Compression=lzma2
SolidCompression=yes
OutputDir={#BuildRoot}\Downloads
OutputBaseFilename=Install BLANDA

[Messages]
WelcomeLabel1=Welcome to the BLANDA {#BlandaVersion} Setup Wizard
WelcomeLabel2=This will install the BLANDA VST3 instrument for all users.%n%nClose your audio host before continuing. Check your custom scan folders for other copies of BLANDA.%n%nSave important projects and presets separately. Older projects may sound different.
WizardInfoBefore=Requirements, privacy and licence
InfoBeforeLabel=BLANDA requires the Visual C++ x64 Redistributable and Microsoft Edge WebView2 Runtime.
ConfirmUninstall=Remove BLANDA {#BlandaVersion} from this computer for all users?%n%nPresets, projects and saved backups will stay in place.

[Files]
Source: "{#BuildRoot}\BlandaFiles.exe"; Flags: dontcopy
Source: "{#BuildRoot}\Notices.txt"; DestDir: "{app}"; Flags: ignoreversion

[Code]
var
  Choice: TInputOptionWizardPage;
  Worker, Identity, Operation, Previous, Saved, Answer: String;
  Applied, CleanupError: Boolean;
  Lines: TArrayOfString;

function InitializeSetup: Boolean;
begin
  Result := not WizardSilent;
end;

procedure InitializeWizard;
begin
  ExtractTemporaryFile('BlandaFiles.exe');
  Worker := ExpandConstant('{tmp}\BlandaFiles.exe');
  Choice := CreateInputOptionPage(wpInfoBefore, 'Automatic backup',
    'Keep a copy of the previous version of BLANDA?',
    'This applies to the plug-in only. Your presets and projects stay in place.' + #13#10#13#10 +
    'Backup location if you choose Yes:' + #13#10 + ExpandConstant('{commoncf64}\BLANDA Backups'),
    True, False);
  Choice.Add('Yes, save a verified backup before replacing BLANDA.');
  Choice.Add('No, replace BLANDA without keeping a backup.');
  Choice.SelectedValueIndex := -1;
end;

function RunWorker(Args: String): String;
var
  Code: Integer;
begin
  Result := '';
  SetArrayLength(Lines, 0);
  DeleteFile(Worker + '.txt');
  if not Exec(Worker, Args, '', SW_HIDE, ewWaitUntilTerminated, Code) then begin
    Result := SysErrorMessage(Code);
    Exit;
  end;
  LoadStringsFromFile(Worker + '.txt', Lines);
  if Code <> 0 then begin
    Result := 'Setup could not verify the BLANDA installation.';
    if GetArrayLength(Lines) > 0 then Result := Lines[0];
  end;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Error: String;
begin
  Result := True;
  if CurPageID = wpWelcome then begin
    repeat
      Error := RunWorker('scan');
      if (Error = '') and (GetArrayLength(Lines) <> 3) then Error := 'Incomplete installation check.';
      if Error = '' then Break;
      if MsgBox(Error, mbError, MB_RETRYCANCEL) <> IDRETRY then begin
        Result := False;
        Exit;
      end;
    until False;
    Identity := Lines[0];
    Operation := Lines[1];
    Previous := Lines[2];
    Choice.SelectedValueIndex := -1;
    Answer := '';
    if Identity = 'fresh' then Answer := 'fresh';
  end;
  if CurPageID = Choice.ID then begin
    case Choice.SelectedValueIndex of
      0: Answer := 'yes';
      1: Answer := 'no';
    else
      MsgBox('Select Yes or No to continue.', mbInformation, MB_OK);
      Result := False;
    end;
  end;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (PageID = Choice.ID) and (Identity = 'fresh');
end;

function UpdateReadyMemo(Space, NewLine, UserInfo, Dir, SetupType, Components, Group, Tasks: String): String;
begin
  Result := Operation + ' BLANDA {#BlandaVersion} for all users' + NewLine +
    ExpandConstant('{commoncf64}\VST3\BLANDA.vst3') + NewLine + NewLine;
  if Identity <> 'fresh' then begin
    Result := Result + 'Existing version: ' + Previous + NewLine;
    if Answer = 'yes' then
      Result := Result + 'Automatic backup: Yes' + NewLine + ExpandConstant('{commoncf64}\BLANDA Backups')
    else
      Result := Result + 'Automatic backup: No. The current plug-in will be overwritten.';
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := 'Review the installation and choose Yes or No before replacing BLANDA.';
  if Applied or (Identity = '') or (Answer = '') then Exit;
  if CompareText(WizardDirValue, ExpandConstant('{autopf}\Wiseman\BLANDA')) <> 0 then begin
    Result := 'Please use the default setup location.';
    Exit;
  end;
  Result := RunWorker(Answer + ' ' + Identity);
  if Result <> '' then Exit;
  Saved := '';
  if GetArrayLength(Lines) > 0 then Saved := Lines[0];
  Applied := True;
end;

procedure EndTransaction(Mode: String);
var
  Error: String;
begin
  Applied := False;
  if (Mode = 'finish') and (Answer <> 'no') then Exit;
  Error := RunWorker(Mode + ' ' + Identity + ' "' + Saved + '"');
  if Error <> '' then begin
    CleanupError := True;
    SuppressibleMsgBox(Error + #13#10 + 'Check the recovery location: ' + Saved, mbError, MB_OK, IDOK);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and Applied then EndTransaction('finish');
end;

procedure DeinitializeSetup;
begin
  if Applied then EndTransaction('undo');
end;

procedure CurPageChanged(CurPageID: Integer);
var
  Info: String;
begin
  if CurPageID = wpFinished then begin
    Info := 'BLANDA {#BlandaVersion} has been installed. Restart your audio host and rescan instruments.';
    if Answer = 'yes' then Info := Info + #13#10#13#10 + 'Previous version saved to:' + #13#10 + Saved;
    if Answer = 'no' then begin
      if CleanupError then Info := Info + #13#10#13#10 + 'Check temporary files at ' + Saved
      else Info := Info + #13#10#13#10 + 'No backup was saved.';
    end;
    WizardForm.FinishedLabel.Caption := Info;
    WizardForm.FinishedLabel.AdjustHeight;
  end;
end;

function Attributes(Path: String): Cardinal;
  external 'GetFileAttributesW@kernel32.dll stdcall uninstallonly';

function CanRemoveModule: Boolean;
var
  Dir, Target: String;
  Files: TFindRec;
begin
  Result := False;
  if FindFirst(ExpandConstant('{localappdata}\Programs\Common\VST3\BLANDA*.vst3'), Files) then begin
    FindClose(Files);
    Exit;
  end;
  Dir := ExpandConstant('{commoncf64}\VST3');
  Target := Dir + '\BLANDA.vst3';
  if not DirExists(Dir) then begin Result := True; Exit; end;
  if ((Attributes(ExpandConstant('{commoncf64}')) or Attributes(Dir)) and $400) <> 0 then Exit;
  if FindFirst(Dir + '\BLANDA*.vst3', Files) then begin
    try
      repeat
        if (CompareText(Files.Name, 'BLANDA.vst3') <> 0) or ((Files.Attributes and $410) <> 0) then Exit;
      until not FindNext(Files);
    finally
      FindClose(Files);
    end;
  end;
  if not FileExists(Target) then begin Result := True; Exit; end;
  try
    Result := CompareText(GetSHA256OfFile(Target), '{#ModuleHash}') = 0;
  except
    Result := False;
  end;
end;

function InitializeUninstall: Boolean;
begin
  Result := CanRemoveModule;
  if not Result then
    SuppressibleMsgBox('Close your host and check for changed, linked or duplicate BLANDA files. Setup will leave them in place.', mbError, MB_OK, IDOK);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Target: String;
begin
  if CurUninstallStep = usUninstall then begin
    Target := ExpandConstant('{commoncf64}\VST3\BLANDA.vst3');
    if not CanRemoveModule then RaiseException('The installation changed. BLANDA was left in place.');
    if FileExists(Target) and not DeleteFile(Target) then
      RaiseException('Close your audio host and try uninstalling again.');
  end;
end;
