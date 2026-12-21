; SampleFocus for FL setup
; Built by GitHub Actions. By hand:
;   makensis /DSTAGE=<folder with the .vst3 bundles and the .exe> /DVERSION=1.0.0 installer\setup.nsi

Unicode true
ManifestDPIAware true
SetCompressor /SOLID lzma

!ifndef VERSION
  !define VERSION "1.0.0"
!endif
!ifndef STAGE
  !define STAGE "..\dist\SampleFocus for FL"
!endif
!ifndef OUTDIR
  !define OUTDIR "..\dist"
!endif

!define APPNAME   "SampleFocus for FL"
!define PUBLISHER "doesvic"
!define REGKEY    "Software\doesvic\SampleFocus for FL"
!define UNINSTKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\SampleFocusForFL"
!define GEN       "SampleFocus for FL.vst3"
!define FX        "SampleFocus for FL FX.vst3"

Name "${APPNAME}"
OutFile "${OUTDIR}\SampleFocus-for-FL-Setup-${VERSION}.exe"
InstallDir "$PROGRAMFILES64\SampleFocus for FL"
InstallDirRegKey HKLM "${REGKEY}" "InstallDir"
RequestExecutionLevel admin
BrandingText "${APPNAME} ${VERSION}"
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "${APPNAME}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "FileDescription" "${APPNAME} Setup"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "LegalCopyright" "${PUBLISHER}"

!include "MUI2.nsh"
!include "nsDialogs.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"

Var Vst3Dir
Var FLCount
Var FLName
Var FLDir

!include "FLScan.nsh"

; ---------------------------------------------------------------- pages

!define MUI_ABORTWARNING
!define MUI_ICON   "${NSISDIR}\Contrib\Graphics\Icons\modern-install.ico"
!define MUI_UNICON "${NSISDIR}\Contrib\Graphics\Icons\modern-uninstall.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP   "wizard.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "wizard.bmp"
!define MUI_COMPONENTSPAGE_SMALLDESC

!define MUI_WELCOMEPAGE_TEXT "This will install ${APPNAME} ${VERSION}.$\r$\n$\r$\nA plugin for FL Studio that searches Sample Focus, previews sounds and drops the ones you download straight into the Playlist or Channel Rack.$\r$\n$\r$\nClose FL Studio before you continue, so it isn't holding on to an older version.$\r$\n$\r$\nUnofficial tool, not made by Sample Focus.$\r$\n$\r$\n$_CLICK"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS

Page custom FLPageShow FLPageLeave

!define MUI_PAGE_HEADER_TEXT "VST3 Folder"
!define MUI_PAGE_HEADER_SUBTEXT "Where the plugins go."
!define MUI_DIRECTORYPAGE_TEXT_TOP "FL Studio looks in the standard VST3 folder by default, so keep this unless you use your own plugin folder."
!define MUI_DIRECTORYPAGE_TEXT_DESTINATION "VST3 folder"
!define MUI_DIRECTORYPAGE_VARIABLE $Vst3Dir
!insertmacro MUI_PAGE_DIRECTORY

!define MUI_PAGE_HEADER_TEXT "App Folder"
!define MUI_PAGE_HEADER_SUBTEXT "Where the standalone app and the uninstaller go."
!insertmacro MUI_PAGE_DIRECTORY

!insertmacro MUI_PAGE_INSTFILES

!define MUI_FINISHPAGE_TITLE "Done"
!define MUI_FINISHPAGE_TEXT_LARGE
!define MUI_FINISHPAGE_TEXT "In $FLName: Options > Manage plugins > Find plugins.$\r$\n$\r$\nThen add SampleFocus for FL from the Channel Rack (+), or SampleFocus for FL FX in a Mixer slot.$\r$\n$\r$\nFirst time: click the gear in the plugin and paste your Sample Focus cookie."
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "Open the standalone app"
!define MUI_FINISHPAGE_RUN_NOTCHECKED
!define MUI_FINISHPAGE_RUN_FUNCTION RunStandalone
!define MUI_FINISHPAGE_SHOWREADME
!define MUI_FINISHPAGE_SHOWREADME_TEXT "Show the README"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED
!define MUI_FINISHPAGE_SHOWREADME_FUNCTION ShowReadme
!define MUI_FINISHPAGE_NOREBOOTSUPPORT
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

; ---------------------------------------------------------------- helpers

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_OK|MB_ICONSTOP "${APPNAME} needs 64-bit Windows." /SD IDOK
    Abort
  ${EndIf}
  SetRegView 64
  InitPluginsDir
  ReadRegStr $Vst3Dir HKLM "${REGKEY}" "Vst3Dir"
  ${If} $Vst3Dir == ""
    StrCpy $Vst3Dir "$COMMONFILES64\VST3"
  ${EndIf}
  Call ScanFLStudio
  SetRegView 64   ; the scan leaves the default view behind
FunctionEnd

Function un.onInit
  SetRegView 64
FunctionEnd

Function RunStandalone
  ExecShell "" "$INSTDIR\SampleFocus for FL.exe"
FunctionEnd

Function ShowReadme
  Exec '"$WINDIR\notepad.exe" "$INSTDIR\README.md"'
FunctionEnd

!macro InstallBundle NAME
  ${If} ${FileExists} "$Vst3Dir\${NAME}\*.*"
    RMDir /r "$Vst3Dir\${NAME}"
  ${EndIf}
  SetOutPath "$Vst3Dir"
  File /r "${STAGE}\${NAME}"
  DetailPrint "Installed $Vst3Dir\${NAME}"
!macroend

; ---------------------------------------------------------------- sections

Section "Plugin for the Channel Rack" SecGen
  SectionIn RO
  ${If} $FLDir != ""
    DetailPrint "FL Studio: $FLName in $FLDir"
  ${EndIf}
  CreateDirectory "$Vst3Dir"
  !insertmacro InstallBundle "${GEN}"

  SetOutPath "$INSTDIR"
  File "${STAGE}\README.md"
  WriteUninstaller "$INSTDIR\uninstall.exe"

  WriteRegStr HKLM "${REGKEY}" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "${REGKEY}" "Vst3Dir" "$Vst3Dir"
  WriteRegStr HKCU "${REGKEY}" "FLDir" "$FLDir"

  WriteRegStr   HKLM "${UNINSTKEY}" "DisplayName" "${APPNAME}"
  WriteRegStr   HKLM "${UNINSTKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr   HKLM "${UNINSTKEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr   HKLM "${UNINSTKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr   HKLM "${UNINSTKEY}" "DisplayIcon" "$INSTDIR\uninstall.exe"
  WriteRegStr   HKLM "${UNINSTKEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr   HKLM "${UNINSTKEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
  WriteRegDWORD HKLM "${UNINSTKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINSTKEY}" "NoRepair" 1
  WriteRegDWORD HKLM "${UNINSTKEY}" "EstimatedSize" 12000
SectionEnd

Section "Effect for Mixer slots" SecFx
  !insertmacro InstallBundle "${FX}"
  WriteRegStr HKLM "${REGKEY}" "FxInstalled" "1"
SectionEnd

Section "Standalone app" SecApp
  SetOutPath "$INSTDIR"
  File "${STAGE}\SampleFocus for FL.exe"
SectionEnd

Section "Start menu shortcuts" SecMenu
  CreateDirectory "$SMPROGRAMS\${APPNAME}"
  ${If} ${FileExists} "$INSTDIR\SampleFocus for FL.exe"
    CreateShortcut "$SMPROGRAMS\${APPNAME}\${APPNAME}.lnk" "$INSTDIR\SampleFocus for FL.exe"
  ${EndIf}
  CreateShortcut "$SMPROGRAMS\${APPNAME}\README.lnk" "$WINDIR\notepad.exe" '"$INSTDIR\README.md"'
  CreateShortcut "$SMPROGRAMS\${APPNAME}\Uninstall.lnk" "$INSTDIR\uninstall.exe"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecGen}  "The generator: load it from the Channel Rack. Previews play through its channel."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecFx}   "Same plugin as an effect, for a Mixer insert slot."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecApp}  "Runs outside FL Studio, handy for browsing on its own."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecMenu} "Start menu entries for the app, README and uninstaller."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

; ---------------------------------------------------------------- uninstall

Section "Uninstall"
  ReadRegStr $0 HKLM "${REGKEY}" "Vst3Dir"
  ${If} $0 != ""
    RMDir /r "$0\${GEN}"
    RMDir /r "$0\${FX}"
  ${EndIf}
  RMDir /r "$SMPROGRAMS\${APPNAME}"
  Delete "$INSTDIR\SampleFocus for FL.exe"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKLM "${UNINSTKEY}"
  DeleteRegKey HKLM "${REGKEY}"
  DetailPrint "Your settings and downloaded samples were kept."
SectionEnd
