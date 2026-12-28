rem @echo off
chcp 65001 > nul

set QT_MAJOR_VERSION=6
set PLATFORM=x86_64

if [%BUILD_TYPE%]==[] set BUILD_TYPE=Debug
set BUILD_DIR=%~dp0build\Qt%QT_MAJOR_VERSION%-%PLATFORM%\%BUILD_TYPE%
