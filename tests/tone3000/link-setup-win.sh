#!/bin/sh
# Builds build/link-setup-win.exe in MSYS2 (after "make"); then run link-setup-win.ps1 in PowerShell.
set -e
cd "$(dirname "$0")/../.."
${CXX:-g++} -std=c++17 -O1 -Wall -static -DT3K_TESTING '-DT3K_SITE="http://127.0.0.1:8791"' \
    tests/tone3000/link-setup-win.cpp plugins/bass-prism/T3KLink.cpp -o build/link-setup-win.exe -lshell32 -ladvapi32
