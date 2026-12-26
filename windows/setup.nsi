Unicode True
!include "MUI2.nsh"
!include "x64.nsh"
Name "cqdslight"
OutFile "dist/cqdslight-1.0.0-windows-x64-setup.exe"
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\cqdslight"
SetCompressor /SOLID lzma
VIProductVersion "1.0.0.0"
VIAddVersionKey "ProductName" "cqdslight"
VIAddVersionKey "ProductVersion" "1.0.0"
VIAddVersionKey "FileVersion" "1.0.0"
VIAddVersionKey "FileDescription" "cqdslight Windows x64 Setup"
VIAddVersionKey "LegalCopyright" "cqdslight"
!define MUI_ICON "icon.ico"
!define MUI_UNICON "icon.ico"
!define MUI_FINISHPAGE_RUN "$INSTDIR\cqdslight.exe"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "SimpChinese"
!insertmacro MUI_LANGUAGE "English"
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\cqdslight"
Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "Windows x64 is required."
    Abort
  ${EndIf}
FunctionEnd
Section
  SetShellVarContext current
  SetOutPath "$INSTDIR"
  !include "build/install.nsh"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortcut "$SMPROGRAMS\cqdslight.lnk" "$INSTDIR\cqdslight.exe"
  WriteRegStr HKCU "${KEY}" "DisplayName" "cqdslight"
  WriteRegStr HKCU "${KEY}" "DisplayVersion" "1.0.0"
  WriteRegStr HKCU "${KEY}" "DisplayIcon" "$INSTDIR\cqdslight.exe"
  WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKCU "${KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${KEY}" "NoRepair" 1
SectionEnd
Section "Uninstall"
  SetShellVarContext current
  Delete "$SMPROGRAMS\cqdslight.lnk"
  DeleteRegKey HKCU "${KEY}"
  !include "build/uninstall.nsh"
  DeleteRegKey HKCU "Software\cqdslight"
  RMDir "$INSTDIR\Licenses"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
SectionEnd
