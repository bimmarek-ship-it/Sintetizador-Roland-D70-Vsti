@echo off
REM Compila o D-70 Clone (VST3 + Standalone) no Windows.
REM Requisitos: Visual Studio 2022 (carga "Desenvolvimento para desktop com C++"), CMake 3.22+ e Git.
REM Uso: duplo clique, ou "build_windows.bat" num Prompt de Comando.
setlocal
cd /d "%~dp0"
cmake -B build -G "Visual Studio 17 2022" -A x64 -DD70_COPY_AFTER_BUILD=OFF
if errorlevel 1 goto :fail
cmake --build build --config Release --parallel
if errorlevel 1 goto :fail
echo.
echo Compilado com sucesso:
echo   VST3:       build\D70Clone_artefacts\Release\VST3\D-70 Clone.vst3
echo   Standalone: build\D70Clone_artefacts\Release\Standalone\D-70 Clone.exe
echo.
echo Para instalar o VST3 execute install_plugin.bat (como administrador).
pause
exit /b 0
:fail
echo.
echo A compilacao falhou. Copie a mensagem de erro acima e envie para correcao.
pause
exit /b 1
