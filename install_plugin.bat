@echo off
REM Copia o VST3 compilado para a pasta de plugins do sistema. Execute como administrador.
setlocal
cd /d "%~dp0"
set SRC=build\D70Clone_artefacts\Release\VST3\D-70 Clone.vst3
set DST=%CommonProgramFiles%\VST3\D-70 Clone.vst3
if not exist "%SRC%" (
  echo VST3 nao encontrado. Rode build_windows.bat primeiro.
  pause
  exit /b 1
)
xcopy "%SRC%" "%DST%\" /E /I /Y
echo.
echo Instalado em %DST%
pause
