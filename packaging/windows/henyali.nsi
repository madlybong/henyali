; Henyali Windows Desktop NSIS Installer Script
; Build with: makensis packaging\windows\henyali.nsi

!define APP_NAME "Henyali Vault"
!define APP_VERSION "0.1.0"
!define APP_EXE "henyali-desktop.exe"
!define DIST_DIR "..\..\build\windows-msvc-release\apps\desktop-win"

Name "${APP_NAME} ${APP_VERSION}"
OutFile "henyali-${APP_VERSION}-setup-x64.exe"
InstallDir "$LOCALAPPDATA\Programs\Henyali"
RequestExecutionLevel user
SetCompressor /SOLID lzma

Page directory
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles

Section "Install"
    SetOutPath "$INSTDIR"
    File "${DIST_DIR}\henyali-desktop.exe"
    File "${DIST_DIR}\*.dll"
    SetOutPath "$INSTDIR\assets"
    File /r "${DIST_DIR}\assets\*.*"

    CreateShortCut "$DESKTOP\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}"
    CreateDirectory "$SMPROGRAMS\${APP_NAME}"
    CreateShortCut "$SMPROGRAMS\${APP_NAME}\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}"
    WriteUninstaller "$INSTDIR\Uninstall.exe"
SectionEnd

Section "Uninstall"
    Delete "$DESKTOP\${APP_NAME}.lnk"
    RMDir /r "$SMPROGRAMS\${APP_NAME}"
    RMDir /r "$INSTDIR"
SectionEnd
