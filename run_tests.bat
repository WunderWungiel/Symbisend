@echo off
:: SPDX-FileCopyrightText: 2026 Wunder Wungiel
:: SPDX-License-Identifier: GPL-3.0-or-later
:: Builds the tests (tests\) for the PC with the Qt SDK's desktop Qt 4.7.4 and
:: runs them. Returns 0 if all pass.
:: Usage: run_tests.bat [clean]
:: clean is needed after changing external\mbedtls\symbisend_config.h: make does
:: not see that the mbedTLS sources depend on it.
setlocal
set BUILDDIR=%~dp0build-tests
:: Only these: mingw32-make behaves differently when it finds an sh.exe in PATH.
set PATH=C:\QtSDK\mingw\bin;C:\QtSDK\Desktop\Qt\4.7.4\mingw\bin;%SystemRoot%\system32;%SystemRoot%
set QMAKESPEC=

if /i "%1"=="clean" if exist "%BUILDDIR%" rmdir /s /q "%BUILDDIR%"
if not exist "%BUILDDIR%" mkdir "%BUILDDIR%"
pushd "%BUILDDIR%"
qmake.exe ..\tests\tests.pro || goto :fail
mingw32-make.exe -j4 release || goto :fail
release\tests.exe || goto :fail

echo.
echo === Tests OK ===
popd
exit /b 0

:fail
echo.
echo === Tests FAILED ===
popd
exit /b 1
