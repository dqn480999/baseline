!include "MUI2.nsh"

Name "Baseline"
OutFile "..\dist\baseline-setup.exe"
InstallDir "$PROGRAMFILES64\Baseline"
InstallDirRegKey HKLM "Software\Baseline" "InstallDir"
RequestExecutionLevel admin
Unicode true

!define MUI_ABORTWARNING
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Section "Baseline" SEC01
    SetOutPath "$INSTDIR"
    File "..\dist\baseline.exe"
    WriteUninstaller "$INSTDIR\uninstall.exe"
    CreateDirectory "$SMPROGRAMS\Baseline"
    CreateShortcut "$SMPROGRAMS\Baseline\Baseline.lnk" "$INSTDIR\baseline.exe"
    CreateShortcut "$DESKTOP\Baseline.lnk" "$INSTDIR\baseline.exe"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Baseline" "DisplayName" "Baseline"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Baseline" "DisplayVersion" "1.10.1"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Baseline" "Publisher" "daqn4809"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Baseline" "UninstallString" "$INSTDIR\uninstall.exe"
    WriteRegStr HKLM "Software\Baseline" "InstallDir" "$INSTDIR"
SectionEnd

Section "Uninstall"
    Delete "$INSTDIR\baseline.exe"
    Delete "$INSTDIR\uninstall.exe"
    RMDir "$INSTDIR"
    Delete "$SMPROGRAMS\Baseline\Baseline.lnk"
    RMDir "$SMPROGRAMS\Baseline"
    Delete "$DESKTOP\Baseline.lnk"
    DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Baseline"
    DeleteRegKey HKLM "Software\Baseline"
SectionEnd
