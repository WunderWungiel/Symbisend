@echo off
:: SPDX-FileCopyrightText: 2026 Wunder Wungiel
:: SPDX-License-Identifier: GPL-3.0-or-later
:: Builds Symbisend for MeeGo 1.2 Harmattan (Nokia N9/N950) with the Qt SDK's
:: MADDE and produces symbisend_<version>_armel.deb in the repo root.
:: The sources are copied to build-harmattan\ and built there: the Symbian
:: build works in the repo root, and the two would mix up each other's
:: Makefile and moc files. Only changed files are copied and compiled again.
:: Usage: build_harmattan.bat [clean]
setlocal
set PROJDIR=%~dp0
set BUILDDIR=%PROJDIR%build-harmattan
set MADDE=C:\QtSDK\Madde

if /i "%1"=="clean" if exist "%BUILDDIR%" rmdir /s /q "%BUILDDIR%"
if not exist "%BUILDDIR%" mkdir "%BUILDDIR%"

:: robocopy: exit codes below 8 are success.
for %%D in (src external qml i18n web fingerprint-icons qmlapplicationviewer qtc_packaging) do (
    robocopy "%PROJDIR%%%D" "%BUILDDIR%\%%D" /E /XD .git /NFL /NDL /NJH /NJS /NP >nul
    if errorlevel 8 goto :fail
)
robocopy "%PROJDIR%." "%BUILDDIR%" main.cpp Symbisend.pro *.qrc *.desktop Symbisend*.png Symbisend.svg /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 goto :fail

set MSYSTEM=MSYS
set SYMBISEND_BUILD=%BUILDDIR:\=/%
"%MADDE%\bin\bash.exe" --login "%PROJDIR:\=/%build_harmattan.sh" || goto :fail

del /q "%PROJDIR%symbisend_*_armel.deb" 2>nul
copy /y "%BUILDDIR%\out\symbisend_*_armel.deb" "%PROJDIR%" >nul || goto :fail
echo.
echo === Build OK ===
dir /b "%PROJDIR%*.deb"
exit /b 0

:fail
echo.
echo === Build FAILED ===
exit /b 1
