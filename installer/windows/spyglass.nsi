; The Windows installer (ADR 0016). Built by ../build.sh, which defines:
;   VERSION, AUTHOR, COPYRIGHT (without the copyright sign)
;   X64, X86: the two CMake build folders        THIRD_PARTY: the vendored libraries' folder
;   XPLANE_SDK: the X-Plane SDK's folder         PANEL: the MSFS label panel's package
;   ICON: Spyglass's .ico
;   PANEL_DATE: the date layout.json gives its files   OUT: the installer to write
;
; Per user, so it never asks for administrator rights. HKCU\Software\Spyglass records the folder of
; each part installed, which is how an update and the uninstaller find them.

Unicode true
ManifestDPIAware true
ManifestSupportedOS all
RequestExecutionLevel user
SetCompressor /SOLID lzma
; A part that can't be written stops the install, rather than being skipped and left out of step.
AllowSkipFiles off

!include MUI2.nsh
!include LogicLib.nsh
!include Sections.nsh
!include FileFunc.nsh
!include TextFunc.nsh
!include WordFunc.nsh
!include nsDialogs.nsh
!include x64.nsh

!define APP_KEY "Software\Spyglass"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Spyglass"
!define ES_FILE "Spyglass.dll"
!define XP_SUBDIR "Resources\plugins\Spyglass"
!define XP_FILE "${XP_SUBDIR}\win_x64\Spyglass.xpl"
!define PANEL_SUBDIR "spyglass-label" ; in MSFS's Community folder
!define PANEL_HTML "html_ui\InGamePanels\SpyglassLabel"

Name "Spyglass"
OutFile "${OUT}"
; Not %LOCALAPPDATA%\Spyglass: that holds the user's saved views and logs.
InstallDir "$LOCALAPPDATA\Programs\Spyglass"
InstallDirRegKey HKCU "${APP_KEY}" "AppDir"
BrandingText "Spyglass ${VERSION}"

VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "Spyglass"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "FileDescription" "Spyglass installer"
VIAddVersionKey "CompanyName" "${AUTHOR}"
VIAddVersionKey "LegalCopyright" "${U+00A9} ${COPYRIGHT}"

Var EsDir       ; where the EuroScope plugin goes
Var XpDir       ; the X-Plane folder its plugin goes in
Var MsDir       ; MSFS's Community folder, which its label panel goes in
Var OldEsDir    ; where the last install put them, or empty
Var OldXpDir
Var OldMsDir
Var EsField
Var XpField
Var MsField
Var FinishText

!define MUI_ICON "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "This installs Spyglass ${VERSION}, which points the Microsoft Flight Simulator 2024 or X-Plane 12 camera at the aircraft you choose.$\r$\n$\r$\nNext you choose which parts to install. Close Spyglass, EuroScope and your sim first.$\r$\n$\r$\nTo update Spyglass or change its parts, run the installer again."
!insertmacro MUI_PAGE_WELCOME
!define MUI_COMPONENTSPAGE_SMALLDESC
!insertmacro MUI_PAGE_COMPONENTS
Page custom FoldersPage FoldersLeave
!insertmacro MUI_PAGE_INSTFILES
!define MUI_PAGE_CUSTOMFUNCTION_PRE FinishPre
!define MUI_FINISHPAGE_TEXT "$FinishText"
; No "Start Spyglass" tick box: it would leave too little room for the EuroScope steps.
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

; Stops the install while `file` can't be written: Windows locks a program or plugin that is running.
!macro WaitUntilFree un
Function ${un}WaitUntilFree
  Exch $0 ; file
  Exch
  Exch $1 ; the program that uses it
  Push $2
  retry:
  ${If} ${FileExists} "$0"
    ClearErrors
    FileOpen $2 "$0" a
    ${If} ${Errors}
      DetailPrint "Can't replace $0"
      MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$1 is using a file that has to be replaced or removed:$\r$\n$0$\r$\n$\r$\nClose $1, then choose Retry." /SD IDCANCEL IDRETRY retry
      Abort "Stopped before changing anything: $1 is using $0"
    ${EndIf}
    FileClose $2
  ${EndIf}
  Pop $2
  Pop $1
  Pop $0
FunctionEnd
!macroend
!insertmacro WaitUntilFree ""
!insertmacro WaitUntilFree "un."

!macro RequireFree un program file
  Push "${program}"
  Push "${file}"
  Call ${un}WaitUntilFree
!macroend

; Stops the install while MSFS runs: it doesn't lock its add-ons, and only looks for them when it starts.
!macro WaitUntilMsfsCloses un
Function ${un}WaitUntilMsfsCloses
  Push $0 ; the snapshot of what is running
  Push $1 ; one program in it, a PROCESSENTRY32W of 556 bytes
  Push $2
  Push $3 ; its file name
  retry:
  StrCpy $3 ""
  System::Call 'kernel32::CreateToolhelp32Snapshot(i 2, i 0) p .r0' ; 2: TH32CS_SNAPPROCESS
  System::Call '*(i 556, &v552) p .r1'
  System::Call 'kernel32::Process32FirstW(p r0, p r1) i .r2'
  ${DoWhile} $2 <> 0
    System::Call '*$1(&v36, &w260 .r3)'
    ${If} $3 == "FlightSimulator2024.exe"
      ${ExitDo}
    ${EndIf}
    System::Call 'kernel32::Process32NextW(p r0, p r1) i .r2'
  ${Loop}
  System::Free $1
  System::Call 'kernel32::CloseHandle(p r0)'
  ${If} $3 == "FlightSimulator2024.exe"
    MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "Microsoft Flight Simulator 2024 is running, so its label panel can't be changed.$\r$\n$\r$\nClose it, then choose Retry." /SD IDCANCEL IDRETRY retry
    Abort "Stopped before changing anything: MSFS is running"
  ${EndIf}
  Pop $3
  Pop $2
  Pop $1
  Pop $0
FunctionEnd
!macroend
!insertmacro WaitUntilMsfsCloses ""
!insertmacro WaitUntilMsfsCloses "un."

; Only what Spyglass put there: no folder is removed unless it is left empty.
!macro RemoveEuroScopePlugin dir
  Delete "${dir}\${ES_FILE}"
!macroend
!macro RemoveXPlanePlugin dir
  Delete "${dir}\${XP_FILE}"
  RMDir "${dir}\${XP_SUBDIR}\win_x64"
  RMDir "${dir}\${XP_SUBDIR}"
!macroend
!macro RemovePanel dir
  Delete "${dir}\${PANEL_SUBDIR}\${PANEL_HTML}\logos\*.png"
  RMDir "${dir}\${PANEL_SUBDIR}\${PANEL_HTML}\logos"
  Delete "${dir}\${PANEL_SUBDIR}\${PANEL_HTML}\SpyglassLabel.*"
  RMDir "${dir}\${PANEL_SUBDIR}\${PANEL_HTML}"
  RMDir "${dir}\${PANEL_SUBDIR}\html_ui\InGamePanels"
  Delete "${dir}\${PANEL_SUBDIR}\html_ui\icons\toolbar\ICON_TOOLBAR_SPYGLASS_LABEL.svg"
  RMDir "${dir}\${PANEL_SUBDIR}\html_ui\icons\toolbar"
  RMDir "${dir}\${PANEL_SUBDIR}\html_ui\icons"
  RMDir "${dir}\${PANEL_SUBDIR}\html_ui"
  Delete "${dir}\${PANEL_SUBDIR}\InGamePanels\InGamePanel_SpyglassLabel.spb"
  RMDir "${dir}\${PANEL_SUBDIR}\InGamePanels"
  Delete "${dir}\${PANEL_SUBDIR}\layout.json"
  Delete "${dir}\${PANEL_SUBDIR}\manifest.json"
  RMDir "${dir}\${PANEL_SUBDIR}"
!macroend

; The sections' order: check and tidy up, then each part.
Section "-prepare"
  !insertmacro RequireFree "" "Spyglass" "$INSTDIR\spyglass.exe"
  !insertmacro RequireFree "" "Spyglass" "$INSTDIR\spyglass-msfs.dll"
  ${If} $OldEsDir != ""
    !insertmacro RequireFree "" "EuroScope" "$OldEsDir\${ES_FILE}"
  ${EndIf}
  ${If} $OldXpDir != ""
    !insertmacro RequireFree "" "X-Plane" "$OldXpDir\${XP_FILE}"
  ${EndIf}
  Call EsSelected
  Pop $0
  ${If} $0 = 1
    !insertmacro RequireFree "" "EuroScope" "$EsDir\${ES_FILE}"
  ${EndIf}
  Call XpSelected
  Pop $1
  ${If} $1 = 1
    !insertmacro RequireFree "" "X-Plane" "$XpDir\${XP_FILE}"
  ${EndIf}
  Call MsSelected
  Pop $2
  ${If} $2 = 1
  ${OrIf} $OldMsDir != ""
    Call WaitUntilMsfsCloses
  ${EndIf}

  ; A part unticked or moved since the last install is taken out: an old plugin can't talk to a new app.
  ${If} $OldEsDir != ""
    ${If} $0 = 0
    ${OrIf} $OldEsDir != $EsDir
      !insertmacro RemoveEuroScopePlugin "$OldEsDir"
      DeleteRegValue HKCU "${APP_KEY}" "EuroScopeDir"
    ${EndIf}
  ${EndIf}
  ${If} $OldXpDir != ""
    ${If} $1 = 0
    ${OrIf} $OldXpDir != $XpDir
      !insertmacro RemoveXPlanePlugin "$OldXpDir"
      DeleteRegValue HKCU "${APP_KEY}" "XPlaneDir"
    ${EndIf}
  ${EndIf}
  ; Always, so that a logo or a file of an older panel isn't left in the new one.
  ${If} $OldMsDir != ""
    !insertmacro RemovePanel "$OldMsDir"
    DeleteRegValue HKCU "${APP_KEY}" "MsfsCommunityDir"
  ${EndIf}
  Delete "$SMSTARTUP\Spyglass.lnk"
SectionEnd

Section "Spyglass" SecApp
  SectionIn RO
  SetOutPath "$INSTDIR"
  File "${X64}/app/spyglass.exe"
  File "${X64}/app/spyglass-msfs.dll"
  ; What versions before ADR 0018 used in its place.
  Delete "$INSTDIR\SimConnect.dll"
  SetOutPath "$INSTDIR\licences"
  File "/oname=json-schema-validator.txt" "${THIRD_PARTY}/json-schema-validator/LICENSE"
  File "/oname=nlohmann-json.txt" "${THIRD_PARTY}/nlohmann/LICENSE.MIT"
  File "/oname=spdlog.txt" "${THIRD_PARTY}/spdlog/LICENSE"
  File "/oname=spyglass-msfs.txt" "${MSFS_CLIENT}/README.md"
  File "/oname=spyglass-msfs-LGPL-3.0.txt" "${MSFS_CLIENT}/LICENSE.LGPL-3.0.txt"
  File "/oname=spyglass-msfs-GPL-3.0.txt" "${MSFS_CLIENT}/LICENSE.GPL-3.0.txt"
  File "/oname=x-plane-sdk.txt" "${XPLANE_SDK}/license.txt"
  SetOutPath "$INSTDIR" ; the shortcuts' working folder
  WriteUninstaller "$INSTDIR\uninstall.exe"
  CreateShortcut "$SMPROGRAMS\Spyglass.lnk" "$INSTDIR\spyglass.exe"
  ; SHCNE_ASSOCCHANGED: Windows reads the icon again, rather than keep an older Spyglass's.
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'

  WriteRegStr HKCU "${APP_KEY}" "AppDir" "$INSTDIR"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayName" "Spyglass"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "Publisher" "${AUTHOR}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\spyglass.exe"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKCU "${UNINSTALL_KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoRepair" 1
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "EstimatedSize" $0
SectionEnd

Section /o "Start with Windows" SecStartup
  SetOutPath "$INSTDIR"
  CreateShortcut "$SMSTARTUP\Spyglass.lnk" "$INSTDIR\spyglass.exe" "" "" "" SW_SHOWMINIMIZED
SectionEnd

Section /o "EuroScope plugin" SecEuroScope
  SetOutPath "$EsDir"
  File "${X86}/euroscope/plugin/${ES_FILE}"
  WriteRegStr HKCU "${APP_KEY}" "EuroScopeDir" "$EsDir"
SectionEnd

Section /o "X-Plane 12 plugin" SecXPlane
  SetOutPath "$XpDir\${XP_SUBDIR}\win_x64"
  File "${X64}/xplane/plugin/Spyglass.xpl"
  WriteRegStr HKCU "${APP_KEY}" "XPlaneDir" "$XpDir"
SectionEnd

Section /o "MSFS 2024 label panel" SecPanel
  SetOutPath "$MsDir\${PANEL_SUBDIR}"
  File /r "${PANEL}/*"
  WriteRegStr HKCU "${APP_KEY}" "MsfsCommunityDir" "$MsDir"
  Call AddLogos
  SetOutPath "$INSTDIR" ; so that the panel's folder isn't held open
SectionEnd

; Copies the user's own airline logos into the panel, which can't read files outside its package, and
; adds them to layout.json, as MSFS ignores a file that isn't listed there. None are shipped (ADR 0015 rule 6).
Function AddLogos
  StrCpy $R0 "$LOCALAPPDATA\Spyglass\logos"
  StrCpy $R1 "$MsDir\${PANEL_SUBDIR}"
  ${IfNot} ${FileExists} "$R0\*.png"
    Return
  ${EndIf}
  CreateDirectory "$R1\${PANEL_HTML}\logos"
  Rename "$R1\layout.json" "$R1\layout.json.old"
  FileOpen $R2 "$R1\layout.json.old" r
  FileOpen $R3 "$R1\layout.json" w
  ${Do}
    ClearErrors
    FileRead $R2 $R4
    ${If} ${Errors}
      ${ExitDo}
    ${EndIf}
    FileWrite $R3 $R4
    ${TrimNewLines} "$R4" $R4
    ${If} $R4 == '  "content": ['
      FindFirst $R5 $R6 "$R0\???.png"
      ${DoWhile} $R6 != ""
        CopyFiles /SILENT "$R0\$R6" "$R1\${PANEL_HTML}\logos"
        FileOpen $R7 "$R1\${PANEL_HTML}\logos\$R6" r
        FileSeek $R7 0 END $R8
        FileClose $R7
        System::Call 'user32::CharLowerW(w R6R7)' ; as in the SDK's own layout.json
        FileWrite $R3 '    {"path": "html_ui/ingamepanels/spyglasslabel/logos/$R7", "size": $R8, "date": ${PANEL_DATE}},$\n'
        FindNext $R5 $R6
      ${Loop}
      FindClose $R5
    ${EndIf}
  ${Loop}
  FileClose $R3
  FileClose $R2
  Delete "$R1\layout.json.old"
FunctionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecApp} "The Spyglass app. On its own, it works with MSFS 2024."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecStartup} "Starts Spyglass, minimised, when you sign in to Windows."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecEuroScope} "Ctrl+click an aircraft in EuroScope to follow it. Starts Spyglass with EuroScope. Untick to remove it."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecXPlane} "Lets Spyglass move X-Plane 12's camera. Untick to remove it."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecPanel} "Draws the aircraft labels in MSFS's own picture. Untick to remove it."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

; Each pushes 1 when its part is ticked, 0 when not.
!macro SelectedFunction name section
Function ${name}
  Push $0
  SectionGetFlags ${section} $0
  IntOp $0 $0 & ${SF_SELECTED}
  Exch $0
FunctionEnd
!macroend
!insertmacro SelectedFunction EsSelected ${SecEuroScope}
!insertmacro SelectedFunction XpSelected ${SecXPlane}
!insertmacro SelectedFunction MsSelected ${SecPanel}

; Offers the folder on the stack if X-Plane is there: to the folders page's list once that is open,
; and before then as the folder to install in, if there is none yet.
Function OfferXPlane
  Exch $0
  Push $1
  ${WordReplace} "$0" "/" "\" "+" $0
  ${TrimNewLines} "$0" $0
  StrCpy $1 $0 1 -1
  ${If} $1 == "\"
    StrCpy $0 $0 -1
  ${EndIf}
  ${If} $0 != ""
  ${AndIf} ${FileExists} "$0\Resources\plugins\*.*"
    ${If} $XpField = 0
      ${If} $XpDir == ""
        StrCpy $XpDir $0
      ${EndIf}
    ${Else}
      SendMessage $XpField ${CB_FINDSTRINGEXACT} -1 "STR:$0" $1
      ${If} $1 = -1
        ${NSD_CB_AddString} $XpField $0
      ${EndIf}
    ${EndIf}
  ${EndIf}
  Pop $1
  Pop $0
FunctionEnd

; X-Plane's own installer lists its folders in x-plane_install_12.txt, one per line. Steam doesn't, so
; its usual library is looked in too.
Function FindXPlanes
  Push $0
  Push $1
  Push $OldXpDir
  Call OfferXPlane
  ClearErrors
  FileOpen $0 "$LOCALAPPDATA\x-plane_install_12.txt" r
  ${IfNot} ${Errors}
    ${Do}
      ClearErrors
      FileRead $0 $1
      ${If} ${Errors}
        ${ExitDo}
      ${EndIf}
      Push $1
      Call OfferXPlane
    ${Loop}
    FileClose $0
  ${EndIf}
  ReadRegStr $1 HKCU "Software\Valve\Steam" "SteamPath"
  ${If} $1 != ""
    Push "$1\steamapps\common\X-Plane 12"
    Call OfferXPlane
  ${EndIf}
  ClearErrors
  Pop $1
  Pop $0
FunctionEnd

; MSFS's settings name the folder its packages are in. The Store's copy is looked for before Steam's.
!macro FindCommunity config
  ${If} $MsDir == ""
    ClearErrors
    FileOpen $0 "${config}" r
    ${IfNot} ${Errors}
      ${Do}
        ClearErrors
        FileRead $0 $1
        ${If} ${Errors}
          ${ExitDo}
        ${EndIf}
        ; InstalledPackagesPath "D:\MSFS"
        ${WordFind} "$1" "InstalledPackagesPath" "E+1{" $2
        ${IfNot} ${Errors}
          ${WordFind} "$1" '"' "+2" $2
          ${If} ${FileExists} "$2\Community\*.*"
            StrCpy $MsDir "$2\Community"
          ${EndIf}
        ${EndIf}
      ${Loop}
      FileClose $0
    ${EndIf}
  ${EndIf}
!macroend

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "Spyglass needs 64-bit Windows." /SD IDOK
    SetErrorLevel 2
    Quit
  ${EndIf}
  StrCpy $XpField 0
  ReadRegStr $OldEsDir HKCU "${APP_KEY}" "EuroScopeDir"
  ReadRegStr $OldXpDir HKCU "${APP_KEY}" "XPlaneDir"
  ReadRegStr $OldMsDir HKCU "${APP_KEY}" "MsfsCommunityDir"
  StrCpy $MsDir ""
  ${If} $OldMsDir != ""
  ${AndIf} ${FileExists} "$OldMsDir\*.*"
    StrCpy $MsDir $OldMsDir
  ${EndIf}
  !insertmacro FindCommunity "$LOCALAPPDATA\Packages\Microsoft.Limitless_8wekyb3d8bbwe\LocalCache\UserCfg.opt"
  !insertmacro FindCommunity "$APPDATA\Microsoft Flight Simulator 2024\UserCfg.opt"
  ; One put there by panel\install.cmd counts as installed.
  ${If} $OldMsDir == ""
  ${AndIf} $MsDir != ""
  ${AndIf} ${FileExists} "$MsDir\${PANEL_SUBDIR}\manifest.json"
    StrCpy $OldMsDir $MsDir
  ${EndIf}
  ClearErrors
  ReadRegStr $0 HKCU "${APP_KEY}" "AppDir"

  StrCpy $EsDir $OldEsDir
  ${If} $EsDir == ""
    StrCpy $EsDir "$APPDATA\EuroScope\PlugIn"
  ${EndIf}
  Call FindXPlanes

  ; The first time, tick what this PC has the program for. After that, tick what was installed.
  ${If} $OldEsDir != ""
    !insertmacro SelectSection ${SecEuroScope}
  ${ElseIf} $0 == ""
  ${AndIf} ${FileExists} "$APPDATA\EuroScope\*.*"
    !insertmacro SelectSection ${SecEuroScope}
  ${EndIf}
  ${If} $XpDir != ""
    ${If} $OldXpDir != ""
    ${OrIf} $0 == ""
      !insertmacro SelectSection ${SecXPlane}
    ${EndIf}
  ${EndIf}
  ${If} $MsDir != ""
    ${If} $OldMsDir != ""
    ${OrIf} $0 == ""
      !insertmacro SelectSection ${SecPanel}
    ${EndIf}
  ${EndIf}
  ${If} ${FileExists} "$SMSTARTUP\Spyglass.lnk"
    !insertmacro SelectSection ${SecStartup}
  ${EndIf}
FunctionEnd

Function FoldersPage
  Call EsSelected
  Pop $1
  Call XpSelected
  Pop $2
  Call MsSelected
  Pop $5
  ${If} $1 = 0
  ${AndIf} $2 = 0
  ${AndIf} $5 = 0
    Abort ; nothing to ask
  ${EndIf}
  !insertmacro MUI_HEADER_TEXT "Choose folders" "Where the parts for EuroScope and the sims go."
  nsDialogs::Create 1018
  Pop $0

  ${NSD_CreateLabel} 0 0 100% 10u "EuroScope plugin folder:"
  Pop $3
  ${NSD_CreateDirRequest} 0 12u 78% 13u "$EsDir"
  Pop $EsField
  ${NSD_CreateBrowseButton} 80% 11u 20% 15u "Browse..."
  Pop $4
  ${NSD_OnClick} $4 BrowseEs
  EnableWindow $3 $1
  EnableWindow $EsField $1
  EnableWindow $4 $1

  ${NSD_CreateLabel} 0 42u 100% 10u "X-Plane 12 folder, the one with X-Plane.exe in it:"
  Pop $3
  ${NSD_CreateComboBox} 0 54u 78% 80u ""
  Pop $XpField
  ${NSD_CreateBrowseButton} 80% 53u 20% 15u "Browse..."
  Pop $4
  ${NSD_OnClick} $4 BrowseXp
  EnableWindow $3 $2
  EnableWindow $XpField $2
  EnableWindow $4 $2
  Call FindXPlanes
  ${NSD_SetText} $XpField "$XpDir"

  ${NSD_CreateLabel} 0 84u 100% 10u "MSFS 2024's Community folder:"
  Pop $3
  ${NSD_CreateDirRequest} 0 96u 78% 13u "$MsDir"
  Pop $MsField
  ${NSD_CreateBrowseButton} 80% 95u 20% 15u "Browse..."
  Pop $4
  ${NSD_OnClick} $4 BrowseMs
  EnableWindow $3 $5
  EnableWindow $MsField $5
  EnableWindow $4 $5

  nsDialogs::Show
FunctionEnd

!macro BrowseFunction name field title
Function ${name}
  Pop $0 ; the button
  ${NSD_GetText} ${field} $0
  nsDialogs::SelectFolderDialog "${title}" "$0"
  Pop $0
  ${If} $0 != error
    ${NSD_SetText} ${field} "$0"
  ${EndIf}
FunctionEnd
!macroend
!insertmacro BrowseFunction BrowseEs $EsField "Choose EuroScope's plugin folder"
!insertmacro BrowseFunction BrowseXp $XpField "Choose the X-Plane 12 folder"
!insertmacro BrowseFunction BrowseMs $MsField "Choose MSFS 2024's Community folder"

; Also run on Back, so that what was typed is kept.
Function FoldersLeave
  ${NSD_GetText} $EsField $EsDir
  ${NSD_GetText} $XpField $XpDir
  ${NSD_GetText} $MsField $MsDir
  Call EsSelected
  Pop $0
  StrCpy $1 $EsDir 1 1
  ${If} $0 = 1
  ${AndIf} $1 != ":"
  ${AndIf} $1 != "\"
    MessageBox MB_ICONEXCLAMATION "Enter the EuroScope plugin folder's full path, such as $APPDATA\EuroScope\PlugIn."
    Abort
  ${EndIf}
  Call XpSelected
  Pop $0
  ${If} $0 = 1
  ${AndIfNot} ${FileExists} "$XpDir\Resources\plugins\*.*"
    MessageBox MB_ICONEXCLAMATION "X-Plane isn't in that folder: it has no Resources\plugins.$\r$\n$\r$\nChoose the folder with X-Plane.exe in it, or go back and untick the X-Plane plugin."
    Abort
  ${EndIf}
  Call MsSelected
  Pop $0
  StrCpy $1 $MsDir 1 1
  ${If} $0 = 1
    ${If} $1 != ":"
    ${AndIf} $1 != "\"
    ${OrIfNot} ${FileExists} "$MsDir\*.*"
      MessageBox MB_ICONEXCLAMATION "That folder doesn't exist. Choose MSFS 2024's Community folder, or go back and untick the MSFS label panel."
      Abort
    ${EndIf}
  ${EndIf}
FunctionEnd

Function FinishPre
  StrCpy $FinishText "Spyglass ${VERSION} is installed. It's in the Start menu."
  Call EsSelected
  Pop $0
  ${If} $0 = 1
    StrCpy $FinishText "$FinishText$\r$\n$\r$\nThe first time, load the plugin in EuroScope: Other SET, Plug-ins, Load, then choose ${ES_FILE} in$\r$\n$EsDir$\r$\n$\r$\nSelect it there, and add your radar display to $\"Allowed to draw on types$\"."
  ${EndIf}
  Call XpSelected
  Pop $0
  ${If} $0 = 1
    StrCpy $FinishText "$FinishText$\r$\n$\r$\nX-Plane loads its plugin the next time it starts."
  ${EndIf}
  Call MsSelected
  Pop $0
  ${If} $0 = 1
    StrCpy $FinishText "$FinishText$\r$\n$\r$\nIn MSFS, the label panel opens by itself once you type $\"labels on$\" in Spyglass. If it doesn't, open $\"Spyglass label$\" from the toolbar."
  ${EndIf}
FunctionEnd

Section "Uninstall"
  ReadRegStr $OldEsDir HKCU "${APP_KEY}" "EuroScopeDir"
  ReadRegStr $OldXpDir HKCU "${APP_KEY}" "XPlaneDir"
  ReadRegStr $OldMsDir HKCU "${APP_KEY}" "MsfsCommunityDir"
  !insertmacro RequireFree "un." "Spyglass" "$INSTDIR\spyglass.exe"
  !insertmacro RequireFree "un." "Spyglass" "$INSTDIR\spyglass-msfs.dll"
  ${If} $OldEsDir != ""
    !insertmacro RequireFree "un." "EuroScope" "$OldEsDir\${ES_FILE}"
  ${EndIf}
  ${If} $OldXpDir != ""
    !insertmacro RequireFree "un." "X-Plane" "$OldXpDir\${XP_FILE}"
  ${EndIf}
  ${If} $OldMsDir != ""
    Call un.WaitUntilMsfsCloses
  ${EndIf}

  ${If} $OldEsDir != ""
    !insertmacro RemoveEuroScopePlugin "$OldEsDir"
  ${EndIf}
  ${If} $OldXpDir != ""
    !insertmacro RemoveXPlanePlugin "$OldXpDir"
  ${EndIf}
  ${If} $OldMsDir != ""
    !insertmacro RemovePanel "$OldMsDir"
  ${EndIf}
  Delete "$SMSTARTUP\Spyglass.lnk"
  Delete "$SMPROGRAMS\Spyglass.lnk"
  Delete "$INSTDIR\licences\json-schema-validator.txt"
  Delete "$INSTDIR\licences\nlohmann-json.txt"
  Delete "$INSTDIR\licences\spdlog.txt"
  Delete "$INSTDIR\licences\spyglass-msfs.txt"
  Delete "$INSTDIR\licences\spyglass-msfs-LGPL-3.0.txt"
  Delete "$INSTDIR\licences\spyglass-msfs-GPL-3.0.txt"
  Delete "$INSTDIR\licences\x-plane-sdk.txt"
  RMDir "$INSTDIR\licences"
  Delete "$INSTDIR\spyglass.exe"
  Delete "$INSTDIR\spyglass-msfs.dll"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "${UNINSTALL_KEY}"
  DeleteRegKey HKCU "${APP_KEY}"
  DetailPrint "Kept your saved views and logs in $LOCALAPPDATA\Spyglass"
SectionEnd
