@echo off
REM Copia a pasta de samples (d70_extract, com d70_map.json e a pasta wavs) para o local padrao do plugin.
REM Uso: install_library.bat "C:\caminho\para\d70_extract"
setlocal
if "%~1"=="" (
  echo Uso: install_library.bat "C:\caminho\para\d70_extract"
  pause
  exit /b 1
)
if not exist "%~1\d70_map.json" (
  echo Nao encontrei d70_map.json em "%~1".
  pause
  exit /b 1
)
set DST=%APPDATA%\D70Clone\library
xcopy "%~1" "%DST%\" /E /I /Y
echo.
echo Biblioteca instalada em %DST%
pause
