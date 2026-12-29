@echo off
setlocal
if "%~1"=="" exit /b 1
set "build=%~f1"
set "src=%build%\BLANDA_artefacts\Release\VST3\BLANDA.vst3\Contents\x86_64-win\BLANDA.vst3"
if not exist "%src%" exit /b 1
if not exist "%build%\BLANDAnotices.txt" exit /b 1
if exist "%build%\Downloads" (
    echo Use a fresh build output or move the existing Downloads folder first.
    exit /b 1
)
mkdir "%build%\Downloads" || exit /b 1
copy /b "%src%" "%build%\Downloads\BLANDA.vst3" >nul || exit /b 1
pushd "%build%\Downloads" || exit /b 1
powershell.exe -NoProfile -NonInteractive -Command "[BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash([IO.File]::ReadAllBytes('BLANDA.vst3'))).Replace('-','')" > "..\plugin.sha256"
if errorlevel 1 (popd & exit /b 1)
"%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /platform:x64 /debug- /optimize+ /win32manifest:"%~dp0setup.manifest" /reference:System.Drawing.dll /reference:System.Windows.Forms.dll /resource:BLANDA.vst3,instrument /resource:..\BLANDAnotices.txt,notices /resource:..\plugin.sha256,digest /out:"Install BLANDA.exe" "%~dp0Setup.cs"
set "result=%ERRORLEVEL%"
popd
exit /b %result%
