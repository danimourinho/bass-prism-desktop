; Windows installer recipe for Bass Prism (made with Inno Setup, free).
; Built automatically by GitHub (see .github/workflows/build.yml) after the plugins are made.
; To build by hand on Windows: run "make" first, then open this file in Inno Setup and press Compile.

#define AppName "Bass Prism"
#define AppVersion "1.3.1"
#define AppPublisher "HLG Audio Labs"
#define AppURL "https://github.com/danimourinho/bass-prism-desktop"

[Setup]
; this ID tells Windows that new versions replace the old one (never change it)
AppId={{45C1D0CA-5466-441E-8E24-3A22D603AA91}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}
AppUpdatesURL={#AppURL}
; the uninstaller lives here; the plugins go to the folders picked on the "plugin folders" page (see [Code])
DefaultDirName={autopf}\{#AppPublisher}\{#AppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
OutputDir=..\dist
OutputBaseFilename=Bass-Prism-{#AppVersion}-Setup
UninstallDisplayName={#AppName} {#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0

[Types]
Name: "full"; Description: "VST3 and CLAP"
Name: "custom"; Description: "Choose"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin (for most music programs)"; Types: full custom; Flags: fixed
Name: "clap"; Description: "CLAP plugin (for music programs that use CLAP)"; Types: full

[Files]
Source: "..\bin\bass-prism.vst3\*"; DestDir: "{code:Vst3Dir}\bass-prism.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\bin\bass-prism.clap"; DestDir: "{code:ClapDir}"; Components: clap; Flags: ignoreversion
; Bass Prism Link: brings TONE3000 sign-ins back from the web browser (see [Registry])
Source: "..\bin\bass-prism-link.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\THIRD-PARTY.txt"; DestDir: "{app}"; Flags: ignoreversion

[Registry]
; bassprism:// addresses (TONE3000 sends the browser back to one after the player picks an IR) open Bass Prism Link
Root: HKLM; Subkey: "Software\Classes\bassprism"; ValueType: string; ValueName: ""; ValueData: "URL:Bass Prism Link"; Flags: uninsdeletekey
Root: HKLM; Subkey: "Software\Classes\bassprism"; ValueType: string; ValueName: "URL Protocol"; ValueData: ""
Root: HKLM; Subkey: "Software\Classes\bassprism\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\bass-prism-link.exe"" ""%1"""

[UninstallDelete]
; remove the plugin folder itself too, if it is empty after uninstalling
Type: dirifempty; Name: "{code:Vst3Dir}\bass-prism.vst3\Contents\x86_64-win"
Type: dirifempty; Name: "{code:Vst3Dir}\bass-prism.vst3\Contents"
Type: dirifempty; Name: "{code:Vst3Dir}\bass-prism.vst3"

[Messages]
FinishedLabel=Bass Prism is installed.%n%nRestart your music program and let it scan for new plugins. Bass Prism appears under HLG Audio Labs.

[Code]
// The "plugin folders" page: the standard folders are filled in, and the player can pick others.
// A later version starts with the folders picked last time. For silent installs: /VST3DIR="..." /CLAPDIR="..."
var
  Dirs: TInputDirWizardPage;
  OldVst3, OldClap: String;
  Upgrade: Boolean;

function IsUpgrade: Boolean;
begin
  Result := RegKeyExists(HKLM64, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{45C1D0CA-5466-441E-8E24-3A22D603AA91}_is1');
end;

procedure InitializeWizard;
begin
  Upgrade := IsUpgrade;   // asked now, before this install writes its own entry
  Dirs := CreateInputDirPage(wpSelectComponents, 'Plugin folders', 'Where should Bass Prism be installed?',
    'Keep these folders if you are not sure: every music program looks there.' + #13#10 + #13#10 +
    'If you pick another folder, add it to the plugin folders in the settings of your music program too.', False, '');
  Dirs.Add('VST3 folder:');
  Dirs.Add('CLAP folder:');
  OldVst3 := GetPreviousData('Vst3Dir', ExpandConstant('{commoncf64}\VST3'));
  OldClap := GetPreviousData('ClapDir', ExpandConstant('{commoncf64}\CLAP'));
  Dirs.Values[0] := RemoveBackslashUnlessRoot(ExpandConstant('{param:VST3DIR|' + OldVst3 + '}'));
  Dirs.Values[1] := RemoveBackslashUnlessRoot(ExpandConstant('{param:CLAPDIR|' + OldClap + '}'));
end;

procedure CurPageChanged(CurPageID: Integer);
var
  Clap: Boolean;
begin
  if CurPageID <> Dirs.ID then Exit;
  Clap := WizardIsComponentSelected('clap');   // no CLAP, no CLAP folder to pick
  Dirs.Edits[1].Enabled := Clap;
  Dirs.Buttons[1].Enabled := Clap;
  Dirs.PromptLabels[1].Enabled := Clap;
end;

function Vst3Dir(Param: String): String;
begin
  Result := RemoveBackslash(Dirs.Values[0]);
end;

function ClapDir(Param: String): String;
begin
  Result := RemoveBackslash(Dirs.Values[1]);
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  SetPreviousData(PreviousDataKey, 'Vst3Dir', Dirs.Values[0]);
  SetPreviousData(PreviousDataKey, 'ClapDir', Dirs.Values[1]);
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo, MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := MemoComponentsInfo + NewLine + NewLine + 'VST3 folder:' + NewLine + Space + Dirs.Values[0];
  if WizardIsComponentSelected('clap') then
    Result := Result + NewLine + NewLine + 'CLAP folder:' + NewLine + Space + Dirs.Values[1];
end;

// moved to another folder: take the old copy away, or the music program would find Bass Prism twice
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep <> ssPostInstall) or not Upgrade then Exit;
  if CompareText(RemoveBackslash(OldVst3), Vst3Dir('')) <> 0 then
    DelTree(RemoveBackslash(OldVst3) + '\bass-prism.vst3', True, True, True);
  if WizardIsComponentSelected('clap') and (CompareText(RemoveBackslash(OldClap), ClapDir('')) <> 0) then
    DeleteFile(RemoveBackslash(OldClap) + '\bass-prism.clap');
end;
