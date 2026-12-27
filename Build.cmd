@echo off
setlocal
cd /d "%~dp0" || exit /b 1
"%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /noconfig /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 /out:Start.exe /r:System.dll /r:System.Core.dll /r:System.Windows.Forms.dll /r:System.Drawing.dll src\Kit.cs src\Setup.cs
if errorlevel 1 exit /b 1
echo Built Start.exe. Run it to choose your own files.
