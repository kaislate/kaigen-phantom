@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0build"
"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\amd64\MSBuild.exe" KaigenPhantom.sln /p:Configuration=Release /p:Platform=x64 /m /nologo /v:minimal
