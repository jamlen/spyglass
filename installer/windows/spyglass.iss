; The Windows installer (ADR 0016), for Inno Setup 7. ../build.sh puts it in a folder with what it packs:
;   build.iss      VERSION, AUTHOR, COPYRIGHT, and PANEL_DATE, the date layout.json gives its files
;   app\           the app                       licences\       the licences of the libraries in it
;   euroscope\     the EuroScope plugin          xplane\         the X-Plane plugin
;   panel\         the MSFS label panel's package
;   streamdeck\    the Stream Deck plugin, with its profiles
;   spyglass.ico, wizard.png, wizard-side.png    from ../../icon
;
; Per user, so it never asks for administrator rights. HKCU\Software\Spyglass records the folder of
; each part installed, which is how an update and the uninstaller find them.

#include "build.iss"
#define APP_KEY "Software\Spyglass"
#define ES_FILE "Spyglass.dll"
#define XP_SUBDIR "Resources\plugins\Spyglass"
#define PANEL_SUBDIR "spyglass-label"
#define PANEL_HTML "html_ui\InGamePanels\SpyglassLabel"
#define DECK_FILE "Spyglass.streamDeckPlugin"
#define DECK_SUBDIR "Elgato\StreamDeck\Plugins\app.simspyglass.spyglass.sdPlugin"

[Setup]
AppId=Spyglass
AppName=Spyglass
AppVersion={#VERSION}
AppVerName=Spyglass {#VERSION}
AppPublisher={#AUTHOR}
AppCopyright={#COPYRIGHT}
AppPublisherURL=https://github.com/jamlen/spyglass
VersionInfoVersion={#VERSION}.0
VersionInfoDescription=Spyglass installer
; 64-bit itself, as Spyglass is, so it only starts on a Windows that can run Spyglass.
SetupArchitecture=x64
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
; Not %LOCALAPPDATA%\Spyglass: that holds the user's saved views and logs.
DefaultDirName={reg:HKCU\{#APP_KEY},AppDir|{localappdata}\Programs\Spyglass}
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=no
; [Code] ticks the parts, from what is on the PC.
UsePreviousSetupType=no
; [Code] asks for the programs to be closed: Windows' way would close EuroScope during a session.
CloseApplications=no
; Has Windows read the icon again, rather than keep an older Spyglass's.
ChangesAssociations=yes
SetupIconFile=spyglass.ico
UninstallDisplayName=Spyglass
UninstallDisplayIcon={app}\spyglass.exe
WizardStyle=modern dynamic
WizardImageFile=wizard-side.png
WizardSmallImageFile=wizard.png
; Without these, dark mode shows Inno Setup's own pictures.
WizardImageFileDynamicDark=wizard-side.png
WizardSmallImageFileDynamicDark=wizard.png
Compression=lzma2
SolidCompression=yes
OutputDir=.
OutputBaseFilename=Spyglass-{#VERSION}-windows-setup

[Messages]
WelcomeLabel2=This installs [name/ver], which points the Microsoft Flight Simulator 2024 or X-Plane 12 camera at the aircraft you choose.%n%nNext you choose which parts to install. Close Spyglass, EuroScope and your sim first.%n%nTo update Spyglass or change its parts, run the installer again.
WizardSelectComponents=Choose parts
SelectComponentsDesc=Which parts of Spyglass do you want?
SelectComponentsLabel2=Tick the parts you want. Unticking one that is installed removes it.
ConfirmUninstall=Remove %1 and all its parts? Your saved views and logs are kept. A Stream Deck profile is kept too: delete it in the Stream Deck software.

[Types]
Name: custom; Description: "Choose parts"; Flags: iscustom

[Components]
Name: app; Description: "Spyglass. On its own, it works with MSFS 2024"; Types: custom; Flags: fixed
Name: startup; Description: "Start with Windows, minimised"
Name: euroscope; Description: "EuroScope plugin: Ctrl+click an aircraft to follow it"
Name: xplane; Description: "X-Plane 12 plugin: lets Spyglass move its camera"
Name: panel; Description: "MSFS 2024 label panel: draws labels in the sim's picture"
Name: streamdeck; Description: "Stream Deck plugin and profile: control Spyglass from its keys"

; ignoreversion: a test build has the same version as the last one, and must still replace it.
[Files]
Source: "app\*"; DestDir: "{app}"; Flags: ignoreversion
Source: "licences\*"; DestDir: "{app}\licences"; Flags: ignoreversion
Source: "euroscope\{#ES_FILE}"; DestDir: "{code:EuroScopeDir}"; Components: euroscope; Flags: ignoreversion
Source: "xplane\Spyglass.xpl"; DestDir: "{code:XPlaneDir}\{#XP_SUBDIR}\win_x64"; Components: xplane; Flags: ignoreversion
Source: "panel\*"; DestDir: "{code:CommunityDir}\{#PANEL_SUBDIR}"; Components: panel; Flags: ignoreversion recursesubdirs
Source: "streamdeck\{#DECK_FILE}"; DestDir: "{app}"; Components: streamdeck; Flags: ignoreversion

[InstallDelete]
Type: files; Name: "{userstartup}\Spyglass.lnk"
Type: files; Name: "{app}\{#DECK_FILE}"

[Icons]
Name: "{userprograms}\Spyglass"; Filename: "{app}\spyglass.exe"
Name: "{userstartup}\Spyglass"; Filename: "{app}\spyglass.exe"; Flags: runminimized; Components: startup

[Registry]
Root: HKCU; Subkey: "{#APP_KEY}"; ValueType: string; ValueName: "AppDir"; ValueData: "{app}"; Flags: uninsdeletekey
Root: HKCU; Subkey: "{#APP_KEY}"; ValueType: string; ValueName: "EuroScopeDir"; ValueData: "{code:EuroScopeDir}"; Components: euroscope
Root: HKCU; Subkey: "{#APP_KEY}"; ValueType: string; ValueName: "XPlaneDir"; ValueData: "{code:XPlaneDir}"; Components: xplane
Root: HKCU; Subkey: "{#APP_KEY}"; ValueType: string; ValueName: "MsfsCommunityDir"; ValueData: "{code:CommunityDir}"; Components: panel
Root: HKCU; Subkey: "{#APP_KEY}"; ValueType: string; ValueName: "StreamDeck"; ValueData: "{code:DeckChoice}"

[Code]
const
  AppKey = '{#APP_KEY}';
  NsisKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\Spyglass';
  TH32CS_SNAPPROCESS = 2;

type
  // PROCESSENTRY32W, as 64-bit Windows lays it out.
  TProcessEntry = record
    Size, Usage, ProcessId, Padding: DWORD;
    DefaultHeapId: Int64;
    ModuleId, Threads, ParentProcessId, Priority, Flags: DWORD;
    ExeFile: array [0..259] of Char;
    EndPadding: DWORD;
  end;

function CreateToolhelp32Snapshot(Flags, ProcessId: DWORD): THandle;
  external 'CreateToolhelp32Snapshot@kernel32.dll stdcall';
function Process32First(Snapshot: THandle; var Entry: TProcessEntry): Integer;
  external 'Process32FirstW@kernel32.dll stdcall';
function Process32Next(Snapshot: THandle; var Entry: TProcessEntry): Integer;
  external 'Process32NextW@kernel32.dll stdcall';
function CloseHandle(Handle: THandle): BOOL;
  external 'CloseHandle@kernel32.dll stdcall';

var
  EsDir, XpDir, MsDir: String;          // where the plugins and the label panel go
  OldEsDir, OldXpDir, OldMsDir: String; // where the last install put them, or empty
  OldDeck: String;                      // '1' if the last install had the Stream Deck plugin, '0' if it was left out, or empty
  FoldersPage: TWizardPage;
  EsLabel, XpLabel, MsLabel: TNewStaticText;
  EsEdit, MsEdit: TNewEdit;
  XpBox: TNewComboBox;                  // lists each X-Plane found
  EsBrowse, XpBrowse, MsBrowse: TNewButton;

function EuroScopeDir(Param: String): String;
begin
  Result := EsDir;
end;

function XPlaneDir(Param: String): String;
begin
  Result := XpDir;
end;

function CommunityDir(Param: String): String;
begin
  Result := MsDir;
end;

function DeckChoice(Param: String): String;
begin
  if WizardIsComponentSelected('streamdeck') then
    Result := '1'
  else
    Result := '0';
end;

function Recorded(const Name: String): String;
begin
  if not RegQueryStringValue(HKCU, AppKey, Name, Result) then
    Result := '';
end;

// What must be closed first. Windows locks a program or plugin that is running.

function IsInUse(const Path: String): Boolean;
var
  Stream: TFileStream;
begin
  Result := False;
  if not FileExists(Path) then
    exit;
  try
    Stream := TFileStream.Create(Path, fmOpenReadWrite or fmShareExclusive);
    Stream.Free;
  except
    Log('Can''t replace ' + Path + ': ' + GetExceptionMessage);
    Result := True;
  end;
end;

// Asks until `Path` can be written. False if the user gives up.
function WaitUntilFree(const ProgramName, Path: String): Boolean;
begin
  Result := True;
  while Result and IsInUse(Path) do
    Result := SuppressibleMsgBox(ProgramName + ' is using a file that has to be replaced or removed:' + #13#10 + Path + #13#10#13#10 +
                                 'Close ' + ProgramName + ', then choose Retry.', mbError, MB_RETRYCANCEL, IDCANCEL) = IDRETRY;
end;

function IsRunning(const ExeName: String): Boolean;
var
  Snapshot: THandle;
  Entry: TProcessEntry;
  Found: Integer;
  Name: String;
  I: Integer;
begin
  Result := False;
  Snapshot := CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  Entry.Size := SizeOf(Entry);
  Found := Process32First(Snapshot, Entry);
  while (Found <> 0) and not Result do
  begin
    Name := '';
    I := 0;
    while (I < 260) and (Entry.ExeFile[I] <> #0) do
    begin
      Name := Name + Entry.ExeFile[I];
      I := I + 1;
    end;
    Result := CompareText(Name, ExeName) = 0;
    Found := Process32Next(Snapshot, Entry);
  end;
  CloseHandle(Snapshot);
end;

// MSFS doesn't lock its add-ons, and only looks for them when it starts. False if the user gives up.
function WaitUntilMsfsCloses: Boolean;
begin
  Result := True;
  while Result and IsRunning('FlightSimulator2024.exe') do
    Result := SuppressibleMsgBox('Microsoft Flight Simulator 2024 is running, so its label panel can''t be changed.' + #13#10#13#10 +
                                 'Close it, then choose Retry.', mbError, MB_RETRYCANCEL, IDCANCEL) = IDRETRY;
end;

// Whether the parts installed now can all be replaced or removed.
function OldPartsAreFree: Boolean;
begin
  Result := WaitUntilFree('Spyglass', ExpandConstant('{app}\spyglass.exe')) and
            WaitUntilFree('Spyglass', ExpandConstant('{app}\spyglass-msfs.dll'));
  if Result and (OldEsDir <> '') then
    Result := WaitUntilFree('EuroScope', OldEsDir + '\{#ES_FILE}');
  if Result and (OldXpDir <> '') then
    Result := WaitUntilFree('X-Plane', OldXpDir + '\{#XP_SUBDIR}\win_x64\Spyglass.xpl');
  if Result and (OldMsDir <> '') then
    Result := WaitUntilMsfsCloses;
end;

// Taking a part out: only what Spyglass put there. No folder is removed unless it is left empty.

procedure RemoveLogos(const Community: String);
var
  Logos: String;
  Found: TFindRec;
begin
  Logos := Community + '\{#PANEL_SUBDIR}\{#PANEL_HTML}\logos';
  if FindFirst(Logos + '\*.png', Found) then
  begin
    repeat
      DeleteFile(Logos + '\' + Found.Name);
    until not FindNext(Found);
    FindClose(Found);
  end;
  RemoveDir(Logos);
end;

procedure RemovePanel(const Community: String);
var
  Panel: String;
begin
  Panel := Community + '\{#PANEL_SUBDIR}';
  RemoveLogos(Community);
  DeleteFile(Panel + '\{#PANEL_HTML}\SpyglassLabel.html');
  DeleteFile(Panel + '\{#PANEL_HTML}\SpyglassLabel.css');
  DeleteFile(Panel + '\{#PANEL_HTML}\SpyglassLabel.js');
  DeleteFile(Panel + '\{#PANEL_HTML}\SpyglassLabel.toolbar.js');
  RemoveDir(Panel + '\{#PANEL_HTML}');
  RemoveDir(Panel + '\html_ui\InGamePanels');
  DeleteFile(Panel + '\html_ui\icons\toolbar\ICON_TOOLBAR_SPYGLASS_LABEL.svg');
  RemoveDir(Panel + '\html_ui\icons\toolbar');
  RemoveDir(Panel + '\html_ui\icons');
  RemoveDir(Panel + '\html_ui');
  DeleteFile(Panel + '\InGamePanels\InGamePanel_SpyglassLabel.spb');
  RemoveDir(Panel + '\InGamePanels');
  DeleteFile(Panel + '\layout.json');
  DeleteFile(Panel + '\manifest.json');
  RemoveDir(Panel);
end;

procedure RemoveXPlanePlugin(const Folder: String);
begin
  DeleteFile(Folder + '\{#XP_SUBDIR}\win_x64\Spyglass.xpl');
  RemoveDir(Folder + '\{#XP_SUBDIR}\win_x64');
  RemoveDir(Folder + '\{#XP_SUBDIR}');
end;

// Where Stream Deck's installer says it put the software.
function DeckExe: String;
var
  Folder: String;
begin
  if not RegQueryStringValue(HKLM64, 'SOFTWARE\Elgato\StreamDeck\Setup', 'InstallLocation', Folder) and
     not RegQueryStringValue(HKCU, 'SOFTWARE\Elgato Systems GmbH\StreamDeck (Setup)', 'installDir', Folder) then
    Folder := ExpandConstant('{commonpf64}\Elgato\StreamDeck');
  Result := AddBackslash(Folder) + 'StreamDeck.exe';
end;

// Asks Stream Deck to quit, as its tray menu does, and waits for it. False if it is still running.
function CloseDeck: Boolean;
var
  Code, Tries: Integer;
begin
  if IsRunning('StreamDeck.exe') then
  begin
    Exec(DeckExe, '--quit', '', SW_SHOWNORMAL, ewNoWait, Code);
    Tries := 0;
    while (Tries < 30) and IsRunning('StreamDeck.exe') do
    begin
      Sleep(500);
      Tries := Tries + 1;
    end;
  end;
  Result := not IsRunning('StreamDeck.exe');
end;

// Stream Deck only lets go of a plugin's files once it is closed. The profile stays: the user may have changed it.
procedure RemoveDeckPlugin(const Reopen: Boolean);
var
  Plugin: String;
  WasRunning: Boolean;
  Code, Tries: Integer;
begin
  Plugin := ExpandConstant('{userappdata}\{#DECK_SUBDIR}');
  if not DirExists(Plugin) then
    exit;
  WasRunning := IsRunning('StreamDeck.exe');
  if CloseDeck then
  begin
    // The plugin's own process can outlive Stream Deck by a moment.
    Tries := 0;
    while (Tries < 10) and not DelTree(Plugin, True, True, True) do
    begin
      Sleep(500);
      Tries := Tries + 1;
    end;
  end;
  if DirExists(Plugin) then
    SuppressibleMsgBox('The Spyglass plugin couldn''t be removed from Stream Deck. Uninstall it in the Stream Deck software.', mbError, MB_OK, IDOK);
  if Reopen and WasRunning and not IsRunning('StreamDeck.exe') then
    Exec(DeckExe, '', '', SW_SHOWNORMAL, ewNoWait, Code);
end;

// A part unticked or moved since the last install is taken out: an old plugin can't talk to a new app.
procedure RemoveOldParts;
begin
  if (OldEsDir <> '') and (not WizardIsComponentSelected('euroscope') or (CompareText(OldEsDir, EsDir) <> 0)) then
  begin
    DeleteFile(OldEsDir + '\{#ES_FILE}');
    RegDeleteValue(HKCU, AppKey, 'EuroScopeDir');
  end;
  if (OldXpDir <> '') and (not WizardIsComponentSelected('xplane') or (CompareText(OldXpDir, XpDir) <> 0)) then
  begin
    RemoveXPlanePlugin(OldXpDir);
    RegDeleteValue(HKCU, AppKey, 'XPlaneDir');
  end;
  // Always, so that a logo or a file of an older panel isn't left in the new one.
  if OldMsDir <> '' then
  begin
    RemovePanel(OldMsDir);
    RegDeleteValue(HKCU, AppKey, 'MsfsCommunityDir');
  end;
  // Stream Deck won't replace a plugin with one of the same version, as a test build's is. A silent install
  // doesn't add the new one, so it leaves the old.
  if WizardIsComponentSelected('streamdeck') then
  begin
    if not WizardSilent then
      RemoveDeckPlugin(False);
  end
  else if OldDeck = '1' then
    RemoveDeckPlugin(True);
end;

// Removes a Spyglass put there by the NSIS installer used before this one. Returns what went wrong, if anything did.
function RemoveNsisInstall: String;
var
  Folder: String;
  Code: Integer;
begin
  Result := '';
  if not RegQueryStringValue(HKCU, NsisKey, 'InstallLocation', Folder) then
    exit;
  if FileExists(Folder + '\uninstall.exe') then
  begin
    // _?= has it run where it is, so that it can be waited for. It then can't delete itself.
    if not Exec(Folder + '\uninstall.exe', '/S _?=' + Folder, Folder, SW_HIDE, ewWaitUntilTerminated, Code) or (Code <> 0) then
    begin
      Result := 'The Spyglass already installed couldn''t be removed. Uninstall it in Windows'' Settings, then run this again.';
      exit;
    end;
    DeleteFile(Folder + '\uninstall.exe');
    RemoveDir(Folder);
  end;
  RegDeleteKeyIncludingSubkeys(HKCU, NsisKey);
end;

// Finding EuroScope and the sims.

procedure OfferXPlane(Folder: String);
begin
  Folder := Trim(Folder);
  StringChangeEx(Folder, '/', '\', True);
  Folder := RemoveBackslashUnlessRoot(Folder);
  if (Folder <> '') and DirExists(Folder + '\Resources\plugins') and (XpBox.Items.IndexOf(Folder) < 0) then
    XpBox.Items.Add(Folder);
end;

// X-Plane's own installer lists its folders in x-plane_install_12.txt, one per line. Steam doesn't, so
// its usual library is looked in too.
procedure FindXPlanes;
var
  Lines: TArrayOfString;
  Steam: String;
  I: Integer;
begin
  OfferXPlane(OldXpDir);
  if LoadStringsFromFile(ExpandConstant('{localappdata}\x-plane_install_12.txt'), Lines) then
    for I := 0 to GetArrayLength(Lines) - 1 do
      OfferXPlane(Lines[I]);
  if RegQueryStringValue(HKCU, 'Software\Valve\Steam', 'SteamPath', Steam) then
    OfferXPlane(Steam + '\steamapps\common\X-Plane 12');
end;

// MSFS's settings name the folder its packages are in: InstalledPackagesPath "D:\MSFS"
function CommunityIn(const Settings: String): String;
var
  Lines: TArrayOfString;
  Line: String;
  I: Integer;
begin
  Result := '';
  if not LoadStringsFromLockedFile(ExpandConstant(Settings), Lines) then
    exit;
  for I := 0 to GetArrayLength(Lines) - 1 do
  begin
    Line := Trim(Lines[I]);
    if Pos('InstalledPackagesPath', Line) = 1 then
    begin
      Delete(Line, 1, Pos('"', Line));
      Line := Copy(Line, 1, Pos('"', Line) - 1) + '\Community';
      if DirExists(Line) then
        Result := Line;
    end;
  end;
end;

procedure FindFolders;
begin
  OldEsDir := Recorded('EuroScopeDir');
  OldXpDir := Recorded('XPlaneDir');
  OldMsDir := Recorded('MsfsCommunityDir');

  OldDeck := Recorded('StreamDeck');

  EsDir := OldEsDir;
  if EsDir = '' then
    EsDir := ExpandConstant('{userappdata}\EuroScope\PlugIn');

  FindXPlanes;
  if XpBox.Items.Count > 0 then
    XpDir := XpBox.Items[0];

  if DirExists(OldMsDir) then
    MsDir := OldMsDir;
  // The Store's copy is looked for before Steam's.
  if MsDir = '' then
    MsDir := CommunityIn('{localappdata}\Packages\Microsoft.Limitless_8wekyb3d8bbwe\LocalCache\UserCfg.opt');
  if MsDir = '' then
    MsDir := CommunityIn('{userappdata}\Microsoft Flight Simulator 2024\UserCfg.opt');
  // One put there by panel\install.cmd counts as installed.
  if (OldMsDir = '') and (MsDir <> '') and FileExists(MsDir + '\{#PANEL_SUBDIR}\manifest.json') then
    OldMsDir := MsDir;
end;

procedure Tick(const Component: String; const Ticked: Boolean);
begin
  if Ticked then
    WizardSelectComponents(Component)
  else
    WizardSelectComponents('!' + Component);
end;

// The first time, ticks what this PC has the program for. After that, ticks what was installed.
procedure TickParts;
var
  First: Boolean;
begin
  if ExpandConstant('{param:COMPONENTS|}') <> '' then
    exit;
  First := Recorded('AppDir') = '';
  Tick('startup', FileExists(ExpandConstant('{userstartup}\Spyglass.lnk')));
  Tick('euroscope', (OldEsDir <> '') or (First and DirExists(ExpandConstant('{userappdata}\EuroScope'))));
  Tick('xplane', (XpDir <> '') and (First or (OldXpDir <> '')));
  Tick('panel', (MsDir <> '') and (First or (OldMsDir <> '')));
  // Also on an update from a Spyglass that had no such part to choose.
  Tick('streamdeck', (OldDeck <> '0') and RegKeyExists(HKCR, '.streamDeckPlugin'));
end;

// The page that asks for the folders.

procedure BrowseEs(Sender: TObject);
var
  Folder: String;
begin
  Folder := EsEdit.Text;
  if BrowseForFolder('Choose EuroScope''s plugin folder', Folder, True) then
    EsEdit.Text := Folder;
end;

procedure BrowseXp(Sender: TObject);
var
  Folder: String;
begin
  Folder := XpBox.Text;
  if BrowseForFolder('Choose the X-Plane 12 folder', Folder, False) then
    XpBox.Text := Folder;
end;

procedure BrowseMs(Sender: TObject);
var
  Folder: String;
begin
  Folder := MsEdit.Text;
  if BrowseForFolder('Choose MSFS 2024''s Community folder', Folder, False) then
    MsEdit.Text := Folder;
end;

// Lays out one row of the page: its label, field and Browse button.
procedure PlaceRow(const Row: Integer; const Caption: String; TheLabel: TNewStaticText; Field: TWinControl; Button: TNewButton);
begin
  TheLabel.Parent := FoldersPage.Surface;
  TheLabel.Caption := Caption;
  TheLabel.Top := ScaleY(72) * Row;
  Field.Parent := FoldersPage.Surface;
  Button.Parent := FoldersPage.Surface;
  Button.Caption := SetupMessage(msgButtonWizardBrowse);
  Button.Width := WizardForm.CalculateButtonWidth([Button.Caption]);
  Button.Height := WizardForm.NextButton.Height;
  Button.Left := FoldersPage.SurfaceWidth - Button.Width;
  Field.Top := TheLabel.Top + TheLabel.Height + ScaleY(6);
  Field.Width := Button.Left - ScaleX(10);
  Button.Top := Field.Top + (Field.Height - Button.Height) div 2;
end;

procedure CreateFoldersPage;
begin
  FoldersPage := CreateCustomPage(wpSelectComponents, 'Choose folders', 'Where the parts for EuroScope and the sims go.');
  EsLabel := TNewStaticText.Create(FoldersPage);
  EsEdit := TNewEdit.Create(FoldersPage);
  EsBrowse := TNewButton.Create(FoldersPage);
  EsBrowse.OnClick := @BrowseEs;
  PlaceRow(0, 'EuroScope plugin folder:', EsLabel, EsEdit, EsBrowse);
  XpLabel := TNewStaticText.Create(FoldersPage);
  XpBox := TNewComboBox.Create(FoldersPage);
  XpBrowse := TNewButton.Create(FoldersPage);
  XpBrowse.OnClick := @BrowseXp;
  PlaceRow(1, 'X-Plane 12 folder, the one with X-Plane.exe in it:', XpLabel, XpBox, XpBrowse);
  MsLabel := TNewStaticText.Create(FoldersPage);
  MsEdit := TNewEdit.Create(FoldersPage);
  MsBrowse := TNewButton.Create(FoldersPage);
  MsBrowse.OnClick := @BrowseMs;
  PlaceRow(2, 'MSFS 2024''s Community folder:', MsLabel, MsEdit, MsBrowse);
end;

procedure EnableRow(const Component: String; TheLabel: TNewStaticText; Field: TWinControl; Button: TNewButton);
begin
  TheLabel.Enabled := WizardIsComponentSelected(Component);
  Field.Enabled := TheLabel.Enabled;
  Button.Enabled := TheLabel.Enabled;
end;

function IsFullPath(const Folder: String): Boolean;
begin
  Result := (Copy(Folder, 2, 1) = ':') or (Copy(Folder, 1, 2) = '\\');
end;

function Refuse(const Why: String): Boolean;
begin
  SuppressibleMsgBox(Why, mbError, MB_OK, IDOK);
  Result := False;
end;

function CheckFolders: Boolean;
begin
  Result := True;
  if WizardIsComponentSelected('euroscope') and not IsFullPath(EsDir) then
    Result := Refuse('Enter the EuroScope plugin folder''s full path, such as ' + ExpandConstant('{userappdata}\EuroScope\PlugIn') + '.')
  else if WizardIsComponentSelected('xplane') and not (IsFullPath(XpDir) and DirExists(XpDir + '\Resources\plugins')) then
    Result := Refuse('X-Plane isn''t in that folder: it has no Resources\plugins.' + #13#10#13#10 +
                     'Choose the folder with X-Plane.exe in it, or go back and untick the X-Plane plugin.')
  else if WizardIsComponentSelected('panel') and not (IsFullPath(MsDir) and DirExists(MsDir)) then
    Result := Refuse('That folder doesn''t exist. Choose MSFS 2024''s Community folder, or go back and untick the MSFS label panel.');
end;

// Copies the user's own airline logos into the panel, which can't read files outside its package, and
// adds them to layout.json, as MSFS ignores a file that isn't listed there. None are shipped (ADR 0015 rule 6).
procedure AddLogos;
var
  From, Panel, Entries: String;
  Lines, NewLines: TArrayOfString;
  Found: TFindRec;
  Size: Int64;
  I, Count: Integer;
begin
  From := ExpandConstant('{localappdata}\Spyglass\logos');
  Panel := MsDir + '\{#PANEL_SUBDIR}';
  if not FindFirst(From + '\???.png', Found) then
    exit;
  Entries := '';
  ForceDirectories(Panel + '\{#PANEL_HTML}\logos');
  repeat
    if CopyFile(From + '\' + Found.Name, Panel + '\{#PANEL_HTML}\logos\' + Found.Name, False) and
       FileSize64(Panel + '\{#PANEL_HTML}\logos\' + Found.Name, Size) then
    begin
      if Entries <> '' then
        Entries := Entries + #13#10;
      // Lower case, as in the SDK's own layout.json.
      Entries := Entries + '    {"path": "html_ui/ingamepanels/spyglasslabel/logos/' + Lowercase(Found.Name) + '", "size": ' +
                 IntToStr(Size) + ', "date": {#PANEL_DATE}},';
    end;
  until not FindNext(Found);
  FindClose(Found);
  if (Entries = '') or not LoadStringsFromFile(Panel + '\layout.json', Lines) then
    exit;
  Count := 0;
  SetArrayLength(NewLines, GetArrayLength(Lines) + 1);
  for I := 0 to GetArrayLength(Lines) - 1 do
  begin
    NewLines[Count] := Lines[I];
    Count := Count + 1;
    if Lines[I] = '  "content": [' then
    begin
      NewLines[Count] := Entries;
      Count := Count + 1;
    end;
  end;
  SetArrayLength(NewLines, Count);
  SaveStringsToUTF8FileWithoutBOM(Panel + '\layout.json', NewLines, False);
end;

// What Setup and the uninstaller call.

procedure InitializeWizard;
begin
  CreateFoldersPage;
  FindFolders;
  EsEdit.Text := EsDir;
  XpBox.Text := XpDir;
  MsEdit.Text := MsDir;
  TickParts;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (PageID = FoldersPage.ID) and not (WizardIsComponentSelected('euroscope') or WizardIsComponentSelected('xplane') or
                                              WizardIsComponentSelected('panel'));
end;

procedure ShowNextSteps;
var
  Text: String;
begin
  Text := 'Spyglass {#VERSION} is installed. It''s in the Start menu.';
  if WizardIsComponentSelected('euroscope') then
    Text := Text + #13#10#13#10 + 'The first time, load the plugin in EuroScope: Other SET, Plug-ins, Load, then choose {#ES_FILE} in' + #13#10 +
            EsDir + #13#10#13#10 + 'Select it there, and add your radar display to "Allowed to draw on types".';
  if WizardIsComponentSelected('xplane') then
    Text := Text + #13#10#13#10 + 'X-Plane loads its plugin the next time it starts.';
  if WizardIsComponentSelected('panel') then
    Text := Text + #13#10#13#10 + 'In MSFS, the label panel opens by itself once you type "labels on" in Spyglass. If it doesn''t, open ' +
            '"Spyglass label" from the toolbar.';
  if WizardIsComponentSelected('streamdeck') then
    Text := Text + #13#10#13#10 + 'When you choose Finish, Stream Deck opens to add the plugin and its profile.'
  else if OldDeck = '1' then
    Text := Text + #13#10#13#10 + 'The Spyglass profile is still in the Stream Deck software. Delete it there if you don''t want it.';
  WizardForm.FinishedLabel.Caption := Text;
  WizardForm.FinishedLabel.Height := WizardForm.FinishedPage.ClientHeight - WizardForm.FinishedLabel.Top;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = FoldersPage.ID then
  begin
    EnableRow('euroscope', EsLabel, EsEdit, EsBrowse);
    EnableRow('xplane', XpLabel, XpBox, XpBrowse);
    EnableRow('panel', MsLabel, MsEdit, MsBrowse);
  end
  else if CurPageID = wpFinished then
    ShowNextSteps;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if CurPageID = FoldersPage.ID then
  begin
    EsDir := RemoveBackslashUnlessRoot(Trim(EsEdit.Text));
    XpDir := RemoveBackslashUnlessRoot(Trim(XpBox.Text));
    MsDir := RemoveBackslashUnlessRoot(Trim(MsEdit.Text));
    Result := CheckFolders;
  end;
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo, MemoComponentsInfo, MemoGroupInfo,
                         MemoTasksInfo: String): String;
begin
  Result := 'Spyglass:' + NewLine + Space + ExpandConstant('{app}');
  if WizardIsComponentSelected('startup') then
    Result := Result + NewLine + Space + 'Starts with Windows';
  if WizardIsComponentSelected('euroscope') then
    Result := Result + NewLine + NewLine + 'EuroScope plugin:' + NewLine + Space + EsDir;
  if WizardIsComponentSelected('xplane') then
    Result := Result + NewLine + NewLine + 'X-Plane 12 plugin:' + NewLine + Space + XpDir + '\{#XP_SUBDIR}';
  if WizardIsComponentSelected('panel') then
    Result := Result + NewLine + NewLine + 'MSFS 2024 label panel:' + NewLine + Space + MsDir + '\{#PANEL_SUBDIR}';
  if WizardIsComponentSelected('streamdeck') then
    Result := Result + NewLine + NewLine + 'Stream Deck plugin:' + NewLine + Space + 'Added by the Stream Deck software, which closes now and opens at the end';
end;

// Nothing is changed before all of it can be.
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  AllFree: Boolean;
begin
  AllFree := OldPartsAreFree;
  if AllFree and WizardIsComponentSelected('euroscope') then
    AllFree := WaitUntilFree('EuroScope', EsDir + '\{#ES_FILE}');
  if AllFree and WizardIsComponentSelected('xplane') then
    AllFree := WaitUntilFree('X-Plane', XpDir + '\{#XP_SUBDIR}\win_x64\Spyglass.xpl');
  if AllFree and WizardIsComponentSelected('panel') then
    AllFree := WaitUntilMsfsCloses;
  if AllFree then
    Result := RemoveNsisInstall
  else
    Result := 'Nothing was changed, as a program that uses Spyglass''s files is running. Close Spyglass, EuroScope and your sim, ' +
              'then run this again.';
end;

// Stream Deck's own software has to add a plugin: it asks the user, then adds the profile for their model.
procedure OpenDeckPlugin;
var
  Code: Integer;
begin
  if not ShellExec('open', ExpandConstant('{app}\{#DECK_FILE}'), '', '', SW_SHOWNORMAL, ewNoWait, Code) then
    SuppressibleMsgBox('Stream Deck''s software didn''t open. Install Stream Deck 7.1 or later, then double-click this file:' + #13#10 +
                       ExpandConstant('{app}\{#DECK_FILE}'), mbError, MB_OK, IDOK);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssInstall then
    RemoveOldParts
  else if (CurStep = ssPostInstall) and WizardIsComponentSelected('panel') then
    AddLogos
  else if (CurStep = ssDone) and WizardIsComponentSelected('streamdeck') and not WizardSilent then
    OpenDeckPlugin;
end;

function InitializeUninstall: Boolean;
begin
  OldEsDir := Recorded('EuroScopeDir');
  OldXpDir := Recorded('XPlaneDir');
  OldMsDir := Recorded('MsfsCommunityDir');
  OldDeck := Recorded('StreamDeck');
  Result := OldPartsAreFree;
end;

// The rest is in the uninstaller's own list.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep <> usUninstall then
    exit;
  if OldMsDir <> '' then
    RemoveLogos(OldMsDir);
  if OldDeck = '1' then
    RemoveDeckPlugin(True);
end;
