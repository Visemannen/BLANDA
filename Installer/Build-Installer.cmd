@echo off
setlocal
if "%~1"=="" exit /b 1
set "build=%~f1"
if not defined ISCC set "ISCC=%ProgramFiles%\Inno Setup 7\ISCC.exe"
if not exist "%ISCC%" (
    echo Set ISCC to the full path of the Inno Setup 7 compiler.
    exit /b 1
)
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
set "compiler=%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
"%compiler%" /nologo /target:exe /platform:x64 /reference:System.Drawing.dll /out:..\PrepareInstaller.exe "%~dp0Prepare.cs"
if errorlevel 1 (popd & exit /b 1)
"..\PrepareInstaller.exe" "%~dp0setup.manifest"
if errorlevel 1 (popd & exit /b 1)
"%compiler%" /nologo /target:winexe /platform:x64 /debug- /optimize+ /win32manifest:..\setup.generated.manifest /resource:BLANDA.vst3,instrument /resource:..\plugin.sha256,digest /out:..\BlandaFiles.exe "%~dp0Setup.cs" ..\SetupVersion.cs
if errorlevel 1 (popd & exit /b 1)
"%ISCC%" /Qp "/DBuildRoot=%build%" "%~dp0BLANDA.iss"
set "result=%ERRORLEVEL%"
popd
exit /b %result%
