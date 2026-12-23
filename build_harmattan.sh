#!/bin/sh
# SPDX-FileCopyrightText: 2026 Wunder Wungiel
# SPDX-License-Identifier: GPL-3.0-or-later
# The part of build_harmattan.bat that runs in MADDE's shell.
set -e
TARGET=harmattan_10.2011.34-1_rt1.2

cd "$SYMBISEND_BUILD"
mad -t $TARGET qmake Symbisend.pro
mad -t $TARGET make -j4

# dpkg-buildpackage leaves the package in the parent folder (the repo root).
rm -rf debian out ../symbisend_*_armel.deb ../symbisend_*_armel.changes
cp -r qtc_packaging/debian_harmattan debian
mad -t $TARGET dpkg-buildpackage -nc -uc -us -b
mkdir -p out
mv ../symbisend_*_armel.deb out/
rm -f ../symbisend_*_armel.changes
