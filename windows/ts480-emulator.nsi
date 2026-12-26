; SPDX-License-Identifier: MIT
; Windows installer of the TS-480 emulator (the one-file web page, opened in an Edge app window). Built by windows/build.sh:
;   makensis -DVERSION=x.y.z -DPAGE=ts480-emulator.html -DICON=ts480.ico -DOUTFILE=Setup.exe ts480-emulator.nsi
; Per-user install, no administrator rights: %LOCALAPPDATA%\Programs\TS-480 Emulator.
; Silent: Setup.exe /S [/NODESKTOP]     uninstall: Uninstall.exe /S
; Your imported firmware and the radio's settings live in the browser's own storage for this page, not in this folder.
Unicode true
ManifestDPIAware true
SetCompressor /SOLID lzma
RequestExecutionLevel user
!include "MUI2.nsh"
!include "FileFunc.nsh"
!include "LogicLib.nsh"
!define NAME "TS-480 Emulator"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\TS480Emulator"
Name "${NAME}"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\${NAME}"
InstallDirRegKey HKCU "${UNINST_KEY}" "InstallLocation"
Icon "${ICON}"
UninstallIcon "${ICON}"
BrandingText "${NAME} ${VERSION}"
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "${NAME}"
VIAddVersionKey "FileDescription" "${NAME} installer"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "TS-480 emulator contributors; MIT"
VIAddVersionKey "Comments" "Not affiliated with JVCKENWOOD Corporation"
!define MUI_ICON "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "TS-480 emulator ${VERSION}"
!define MUI_WELCOMEPAGE_TEXT "This installs an emulator of the TS-480 HF/50 MHz transceiver (TS-480SAT and TS-480HX) for your Windows user account (no administrator rights needed). It runs in a Microsoft Edge app window, entirely on this computer, without network access.$\r$\n$\r$\nIt contains nothing from Kenwood. When it first starts it asks for your own copy of Kenwood's TS-480 firmware updater (V1.02, V1.03, V1.06 or V1.07; the .zip or .exe as downloaded is fine).$\r$\n$\r$\nNot affiliated with JVCKENWOOD Corporation."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${LICENSE}"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "Start the TS-480 emulator"
!define MUI_FINISHPAGE_RUN_FUNCTION RunIt
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Var Edge
Var Url
; Edge (every Windows 10/11 has it); without Edge the shortcuts open the page in the default browser
Function FindEdge
    StrCpy $Edge ""
    ${If} ${FileExists} "$PROGRAMFILES32\Microsoft\Edge\Application\msedge.exe"
        StrCpy $Edge "$PROGRAMFILES32\Microsoft\Edge\Application\msedge.exe"
    ${ElseIf} ${FileExists} "$PROGRAMFILES64\Microsoft\Edge\Application\msedge.exe"
        StrCpy $Edge "$PROGRAMFILES64\Microsoft\Edge\Application\msedge.exe"
    ${ElseIf} ${FileExists} "$LOCALAPPDATA\Microsoft\Edge\Application\msedge.exe"
        StrCpy $Edge "$LOCALAPPDATA\Microsoft\Edge\Application\msedge.exe"
    ${EndIf}
    ; file:/// URL of the page: backslashes become slashes, spaces %20
    StrCpy $Url "$INSTDIR\ts480-emulator.html"
    Push $Url
    Call ToUrl
    Pop $Url
FunctionEnd
Function ToUrl
    Exch $0
    Push $1
    Push $2
    Push $3
    StrCpy $1 ""
    StrCpy $2 0
    loop:
        StrCpy $3 $0 1 $2
        StrCmp $3 "" done
        StrCmp $3 "\" 0 +3
            StrCpy $1 "$1/"
            Goto next
        StrCmp $3 " " 0 +3
            StrCpy $1 "$1%20"
            Goto next
        StrCpy $1 "$1$3"
        next:
        IntOp $2 $2 + 1
        Goto loop
    done:
    StrCpy $0 "file:///$1"
    Pop $3
    Pop $2
    Pop $1
    Exch $0
FunctionEnd
!macro Shortcut LNK
    ${If} $Edge != ""
        CreateShortcut "${LNK}" "$Edge" '--app="$Url"' "$INSTDIR\ts480.ico" 0 SW_SHOWNORMAL "" "TS-480 emulator"
    ${Else}
        CreateShortcut "${LNK}" "$INSTDIR\ts480-emulator.html" "" "$INSTDIR\ts480.ico" 0 SW_SHOWNORMAL "" "TS-480 emulator"
    ${EndIf}
!macroend

Section "Emulator" SecMain
    SectionIn RO
    SetShellVarContext current
    SetOutPath "$INSTDIR"
    File "/oname=ts480-emulator.html" "${PAGE}"
    File "/oname=ts480.ico" "${ICON}"
    File "/oname=LICENSE.txt" "${LICENSE}"
    File "/oname=NOTICE.txt" "${NOTICE}"
    File "/oname=README.txt" "${README}"
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    Call FindEdge
    CreateDirectory "$SMPROGRAMS\${NAME}"
    !insertmacro Shortcut "$SMPROGRAMS\${NAME}\TS-480 Emulator.lnk"
    CreateShortcut "$SMPROGRAMS\${NAME}\Uninstall TS-480 Emulator.lnk" "$INSTDIR\Uninstall.exe"
    ${GetParameters} $0
    ClearErrors
    ${GetOptions} $0 "/NODESKTOP" $1
    ${If} ${Errors}
        !insertmacro Shortcut "$DESKTOP\TS-480 Emulator.lnk"
    ${EndIf}
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${NAME}"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "TS-480 emulator contributors"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\ts480.ico"
    WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
    WriteRegDWORD HKCU "${UNINST_KEY}" "EstimatedSize" ${SIZE_KB}
SectionEnd

Function RunIt
    ExecShell "open" "$SMPROGRAMS\${NAME}\TS-480 Emulator.lnk"
FunctionEnd

Section "Uninstall"
    SetShellVarContext current
    Delete "$DESKTOP\TS-480 Emulator.lnk"
    RMDir /r "$SMPROGRAMS\${NAME}"
    Delete "$INSTDIR\ts480-emulator.html"
    Delete "$INSTDIR\ts480.ico"
    Delete "$INSTDIR\LICENSE.txt"
    Delete "$INSTDIR\NOTICE.txt"
    Delete "$INSTDIR\README.txt"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
    DeleteRegKey HKCU "${UNINST_KEY}"
SectionEnd
