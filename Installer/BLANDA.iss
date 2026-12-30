; Copyright 2026 Wiseman. SPDX-License-Identifier: AGPL-3.0-only
#include BuildRoot + "\Version.iss"

#define NoticeHash GetSHA256OfFile(BuildRoot + "\Notices.txt")

[Setup]
AppId=Wiseman.BLANDA.VST3.x64
AppName=BLANDA
AppVersion={#BlandaVersion}
AppVerName=BLANDA {#BlandaVersion}
AppPublisher=Wiseman
VersionInfoCompany=Wiseman
VersionInfoVersion={#FileVersion}
VersionInfoProductVersion={#BlandaVersion}
VersionInfoDescription=BLANDA VST® 3 Setup
AppCopyright={#SetupCopyright}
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
WelcomeLabel2=This will install the BLANDA VST® 3 instrument for all users.%n%nClose your audio host before continuing. Check your custom scan folders for other copies of BLANDA.%n%nSave important projects and presets separately. Older projects may sound different.
WizardInfoBefore=Requirements, privacy and licence
InfoBeforeLabel=BLANDA requires the Visual C++ x64 Redistributable and Microsoft Edge WebView2 Runtime.
ConfirmUninstall=Remove BLANDA {#BlandaVersion} from this computer for all users?%n%nPresets, projects and saved backups will stay in place.

[Files]
Source: "{#BuildRoot}\BlandaFiles.exe"; Flags: dontcopy
Source: "{#BuildRoot}\Notices.txt"; DestDir: "{app}"; Flags: ignoreversion

[Code]
#include "Checks.iss"

function RuntimeInfo: String;
var
  Version: String;
  Key: String;
begin
  Result := '';
  if not FileExists(ExpandConstant('{sys}\msvcp140.dll')) or
     not FileExists(ExpandConstant('{sys}\vcruntime140.dll')) or
     not FileExists(ExpandConstant('{sys}\vcruntime140_1.dll')) then
    Result := 'Install or repair Microsoft Visual C++ x64 Redistributable.' + #13#10;
  Key := 'SOFTWARE\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}';
  if not RegQueryStringValue(HKLM32, Key, 'pv', Version) or (Version = '') or (Version = '0.0.0.0') then begin
    Version := '';
    if CompareText(SessionLocalData, ExpandConstant('{localappdata}')) = 0 then
      RegQueryStringValue(HKCU, Key, 'pv', Version);
    if (Version = '') or (Version = '0.0.0.0') then
      Result := Result + 'Check Microsoft Edge WebView2 Evergreen Runtime for your Windows account.' + #13#10;
  end;
end;

var
  Choice: TInputOptionWizardPage;
  Worker, Identity, Operation, Previous, Saved, Answer: String;
  Applied: Boolean;
  Lines: TArrayOfString;

function InitializeSetup: Boolean;
begin
  Result := not WizardSilent;
  if Result and not RegKeyExists(HKLM32, 'SOFTWARE\Microsoft\NET Framework Setup\NDP\v4\Full') then begin
    MsgBox('Install or repair Microsoft .NET Framework 4.8 before running setup.', mbError, MB_OK);
    Result := False;
  end;
end;

procedure ResetChoice;
begin
  // Recreate both radio items. Setting index -1 alone can retain a checked item.
  Choice.CheckListBox.Items.Clear;
  Choice.Add('Yes, save a verified backup before replacing BLANDA.');
  Choice.Add('No, replace BLANDA without keeping a backup.');
  if Choice.SelectedValueIndex <> -1 then RaiseException('Please restart setup to review the backup choice.');
  Answer := '';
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
  ResetChoice;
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

function ReviewPlan: String;
begin
  Result := ReviewLocations(False);
  if Result <> '' then Exit;
  Result := RunWorker('scan');
  if Result <> '' then Exit;
  if GetArrayLength(Lines) <> 3 then begin Result := 'Incomplete installation check.'; Exit; end;
  if Identity <> Lines[0] then ResetChoice;
  Identity := Lines[0];
  Operation := Lines[1];
  Previous := Lines[2];
  if Identity = 'fresh' then Answer := 'fresh';
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Error: String;
begin
  Result := True;
  if CurPageID = wpWelcome then begin
    Identity := '';
    Error := RuntimeInfo;
    if Error <> '' then begin
      if SuppressibleMsgBox('Setup could not confirm all requirements.' + #13#10#13#10 + Error + #13#10 +
        'BLANDA may not open until you install these components. Continue anyway?',
        mbConfirmation, MB_YESNO or MB_DEFBUTTON2, IDYES) <> IDYES then begin
        Result := False;
        Exit;
      end;
    end;
  end;
  if (CurPageID = wpWelcome) or (CurPageID = wpInfoBefore) then begin
    repeat
      Error := ReviewPlan;
      if Error = '' then Break;
      if MsgBox(Error, mbError, MB_RETRYCANCEL) <> IDRETRY then begin
        Result := False;
        Exit;
      end;
    until False;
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
  if PartialScan then Result := Result + NewLine + NewLine + ScanNote;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := 'Review the installation and choose Yes or No before replacing BLANDA.';
  if Applied or (Identity = '') or (Answer = '') then Exit;
  if CompareText(WizardDirValue, ExpandConstant('{autopf}\Wiseman\BLANDA')) <> 0 then begin
    Result := 'Please use the default setup location.';
    Exit;
  end;
  Result := ReviewLocations(False);
  if Result <> '' then Exit;
  Result := RunWorker(Answer + ' ' + Identity);
  if Result <> '' then Exit;
  Saved := '';
  if GetArrayLength(Lines) > 0 then Saved := Lines[0];
  Applied := True;
  Result := RunWorker('verify ' + Identity + ' "' + Saved + '"');
  if Result <> '' then Result := Result + #13#10 + 'Check the recovery location: ' + Saved;
end;

procedure EndTransaction(Mode: String);
var
  Error: String;
begin
  Applied := False;
  Error := RunWorker(Mode + ' ' + Identity + ' "' + Saved + '"');
  if Error <> '' then begin
    if Mode = 'finish' then RaiseException(Error + #13#10 + 'Check the recovery location: ' + Saved);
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
    if Answer = 'no' then Info := Info + #13#10#13#10 + 'No backup was saved.';
    WizardForm.FinishedLabel.Caption := Info;
    WizardForm.FinishedLabel.AdjustHeight;
  end;
end;

function CanRemoveModule: Boolean;
var
  Target: String;
  Have: Boolean;
begin
  Result := False;
  if ReviewLocations(True) <> '' then Exit;
  Target := ExpandConstant('{commoncf64}\VST3\BLANDA.vst3');
  if not LocalPath(Target, Have) then Exit;
  if not Have then begin Result := True; Exit; end;
  try
    Result := SingleFile(Target) and (CompareText(GetSHA256OfFile(Target), '{#ModuleHash}') = 0);
  except
    Result := False;
  end;
end;

function InitializeUninstall: Boolean;
begin
  Result := CanRemoveModule;
  if Result and PartialScan then SuppressibleMsgBox(ScanNote, mbInformation, MB_OK, IDOK);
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
