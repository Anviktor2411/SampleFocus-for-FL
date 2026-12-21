; FL Studio detection shared by the setup scripts.
; Needs: Var FLCount, FLName, FLDir and !define REGKEY before including.

; ---------------------------------------------------------------- FL Studio scan
; Found installs go into $PLUGINSDIR\fl.ini as [fl1], [fl2]... with name, ver, dir.

Function AddFL
  Pop $R0 ; dir
  Pop $R1 ; name
  Pop $R2 ; version
  ${If} $R0 == ""
    Return
  ${EndIf}
  StrCpy $R3 $R0 1 -1
  ${If} $R3 == "\"
    StrCpy $R0 $R0 -1
  ${EndIf}
  ${IfNot} ${FileExists} "$R0\FL64.exe"
  ${AndIfNot} ${FileExists} "$R0\FL.exe"
    Return
  ${EndIf}
  StrCpy $R3 1
  ${DoWhile} $R3 <= $FLCount
    ReadINIStr $R4 "$PLUGINSDIR\fl.ini" "fl$R3" "dir"
    ${If} $R4 == $R0
      Return
    ${EndIf}
    IntOp $R3 $R3 + 1
  ${Loop}
  IntOp $FLCount $FLCount + 1
  WriteINIStr "$PLUGINSDIR\fl.ini" "fl$FLCount" "name" $R1
  WriteINIStr "$PLUGINSDIR\fl.ini" "fl$FLCount" "ver" $R2
  WriteINIStr "$PLUGINSDIR\fl.ini" "fl$FLCount" "dir" $R0
FunctionEnd

!macro ScanUninstall ROOT
  StrCpy $R5 0
  ${Do}
    EnumRegKey $R6 ${ROOT} "Software\Microsoft\Windows\CurrentVersion\Uninstall" $R5
    ${If} $R6 == ""
      ${ExitDo}
    ${EndIf}
    IntOp $R5 $R5 + 1
    ReadRegStr $R7 ${ROOT} "Software\Microsoft\Windows\CurrentVersion\Uninstall\$R6" "DisplayName"
    StrCpy $R8 $R7 10
    ${If} $R8 == "FL Studio "
      StrCpy $R8 $R7 14
      ${If} $R8 != "FL Studio ASIO"
        ReadRegStr $R9 ${ROOT} "Software\Microsoft\Windows\CurrentVersion\Uninstall\$R6" "DisplayVersion"
        Push $R9
        Push $R7
        ReadRegStr $R9 ${ROOT} "Software\Microsoft\Windows\CurrentVersion\Uninstall\$R6" "InstallLocation"
        Push $R9
        Call AddFL
      ${EndIf}
    ${EndIf}
  ${Loop}
!macroend

!macro ScanFolder BASE
  FindFirst $R5 $R6 "${BASE}\Image-Line\FL Studio*"
  ${DoWhile} $R6 != ""
    Push ""
    Push $R6
    Push "${BASE}\Image-Line\$R6"
    Call AddFL
    FindNext $R5 $R6
  ${Loop}
  FindClose $R5
!macroend

Function ScanFLStudio
  StrCpy $FLCount 0
  SetRegView 64
  !insertmacro ScanUninstall HKLM
  SetRegView 32
  !insertmacro ScanUninstall HKLM
  SetRegView default
  !insertmacro ScanUninstall HKCU
  !insertmacro ScanFolder "$PROGRAMFILES64"
  !insertmacro ScanFolder "$PROGRAMFILES32"

  StrCpy $FLName "FL Studio"
  StrCpy $FLDir ""
  ${If} $FLCount > 0
    ; use the one picked last time if it's still there, else the first
    ReadRegStr $R0 HKCU "${REGKEY}" "FLDir"
    StrCpy $R1 1
    StrCpy $R2 1
    ${DoWhile} $R1 <= $FLCount
      ReadINIStr $R3 "$PLUGINSDIR\fl.ini" "fl$R1" "dir"
      ${If} $R3 == $R0
        StrCpy $R2 $R1
      ${EndIf}
      IntOp $R1 $R1 + 1
    ${Loop}
    ReadINIStr $FLName "$PLUGINSDIR\fl.ini" "fl$R2" "name"
    ReadINIStr $FLDir "$PLUGINSDIR\fl.ini" "fl$R2" "dir"
  ${EndIf}
FunctionEnd

Function FLPageShow
  ${If} $FLCount == 1
    Abort ; nothing to choose
  ${EndIf}
  !insertmacro MUI_HEADER_TEXT "FL Studio" "Which FL Studio do you use?"
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}

  ${If} $FLCount == 0
    ${NSD_CreateLabel} 0 0 100% 40u "FL Studio wasn't found on this computer.$\r$\n$\r$\nYou can still install. The plugins go into the standard VST3 folder, so FL Studio finds them whenever you install it."
    Pop $0
  ${Else}
    ${NSD_CreateLabel} 0 0 100% 20u "More than one FL Studio is installed. Pick the one you make music in, the last page shows how to find the plugin in it."
    Pop $0
    StrCpy $1 1
    StrCpy $2 24
    StrCpy $9 $FLCount
    ${If} $9 > 5
      StrCpy $9 5
    ${EndIf}
    ${DoWhile} $1 <= $9
      ReadINIStr $3 "$PLUGINSDIR\fl.ini" "fl$1" "name"
      ReadINIStr $4 "$PLUGINSDIR\fl.ini" "fl$1" "ver"
      ReadINIStr $5 "$PLUGINSDIR\fl.ini" "fl$1" "dir"
      ${If} $4 != ""
        StrCpy $3 "$3  ($4)"
      ${EndIf}
      ${If} $1 == 1
        ${NSD_CreateFirstRadioButton} 0 $2u 100% 20u "$3$\r$\n$5"
      ${Else}
        ${NSD_CreateAdditionalRadioButton} 0 $2u 100% 20u "$3$\r$\n$5"
      ${EndIf}
      Pop $6
      WriteINIStr "$PLUGINSDIR\fl.ini" "fl$1" "hwnd" $6
      ${If} $5 == $FLDir
        ${NSD_Check} $6
      ${EndIf}
      IntOp $1 $1 + 1
      IntOp $2 $2 + 22
    ${Loop}
  ${EndIf}
  nsDialogs::Show
FunctionEnd

Function FLPageLeave
  StrCpy $1 1
  StrCpy $9 $FLCount
  ${If} $9 > 5
    StrCpy $9 5
  ${EndIf}
  ${DoWhile} $1 <= $9
    ReadINIStr $6 "$PLUGINSDIR\fl.ini" "fl$1" "hwnd"
    ${NSD_GetState} $6 $7
    ${If} $7 == ${BST_CHECKED}
      ReadINIStr $FLName "$PLUGINSDIR\fl.ini" "fl$1" "name"
      ReadINIStr $FLDir "$PLUGINSDIR\fl.ini" "fl$1" "dir"
    ${EndIf}
    IntOp $1 $1 + 1
  ${Loop}
FunctionEnd
