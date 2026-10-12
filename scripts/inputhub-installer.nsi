Unicode true
!include "MUI2.nsh"
Name "INPUT HUB — Seventh Moon Labs"
OutFile "${OUTPUT}"
InstallDir "$LOCALAPPDATA\Programs\Seventh Moon Labs\INPUT HUB"
RequestExecutionLevel user
SetCompressor /SOLID lzma
VIProductVersion "1.0.0.0"
VIAddVersionKey "ProductName" "INPUT HUB"
VIAddVersionKey "CompanyName" "Seventh Moon Labs"
VIAddVersionKey "FileDescription" "INPUT HUB Setup"
VIAddVersionKey "FileVersion" "1.0.0"
VIAddVersionKey "LegalCopyright" "Seventh Moon Labs"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "French"
!insertmacro MUI_LANGUAGE "English"
Section "INPUT HUB"
  SetOutPath "$INSTDIR"
  File /r /x uninstall-files.nsh "${STAGE}\*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateDirectory "$SMPROGRAMS\Seventh Moon Labs"
  CreateShortcut "$SMPROGRAMS\Seventh Moon Labs\INPUT HUB.lnk" "$INSTDIR\inputhub.exe" ""
  CreateShortcut "$SMPROGRAMS\Seventh Moon Labs\INPUT HUB guide.lnk" "$INSTDIR\docs\USER_GUIDE.md"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\InputHub" "DisplayName" "INPUT HUB"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\InputHub" "DisplayVersion" "1.0.0"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\InputHub" "Publisher" "Seventh Moon Labs"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\InputHub" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\InputHub" "InstallLocation" "$INSTDIR"
SectionEnd
Section "Uninstall"
  !include "${STAGE}\uninstall-files.nsh"
  Delete "$INSTDIR\Uninstall.exe"
  Delete "$SMPROGRAMS\Seventh Moon Labs\INPUT HUB.lnk"
  Delete "$SMPROGRAMS\Seventh Moon Labs\INPUT HUB guide.lnk"
  RMDir "$SMPROGRAMS\Seventh Moon Labs"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\InputHub"
  RMDir "$INSTDIR"
SectionEnd
