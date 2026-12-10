@echo off
REM ============================================================
REM  Instalar o Pincel de Selecao (plugin-janela) - GIMP 3.2.8
REM  Compila e instala selecao-avancada-v2.c com o gimptool-3.2.
REM
REM  Como usar: dois cliques neste arquivo. Ele precisa estar na
REM  mesma pasta que selecao-avancada-v2.c (esta pasta).
REM
REM  Requisitos: MSYS2 instalado, com o pacote do GIMP no CLANG64:
REM    pacman -S mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-pkg-config mingw-w64-clang-x86_64-gimp
REM
REM  Sem acentos neste arquivo de proposito: o cmd.exe nao lida bem
REM  com UTF-8 em arquivos .bat.
REM ============================================================
setlocal EnableDelayedExpansion
title Instalar Pincel de Selecao (plugin-janela) - GIMP 3.2

echo ============================================================
echo   Pincel de Selecao - plugin-janela (GIMP 3.2.8)
echo ============================================================
echo.

REM --- 1. O arquivo .c precisa estar ao lado deste .bat ---
if not exist "%~dp0selecao-avancada-v2.c" (
  echo [ERRO] Nao achei o arquivo selecao-avancada-v2.c.
  echo        Ele precisa estar na mesma pasta que este .bat:
  echo        %~dp0
  echo.
  pause
  exit /b 1
)
cd /d "%~dp0"

REM --- 2. Localizar o gimptool-3.2 ---
REM Tenta primeiro o PATH, depois o local padrao do MSYS2.
set "GIMPTOOL="
if exist "C:\msys64\clang64\bin\gimptool-3.2.exe" set "GIMPTOOL=C:\msys64\clang64\bin\gimptool-3.2.exe"
if not defined GIMPTOOL for /f "delims=" %%G in ('where gimptool-3.2 2^>nul') do if not defined GIMPTOOL set "GIMPTOOL=%%G"
if not defined GIMPTOOL (
  echo [ERRO] gimptool-3.2 nao encontrado.
  echo.
  echo O gimptool vem com o pacote do GIMP no MSYS2 CLANG64.
  echo Abra o terminal MSYS2 CLANG64 e rode:
  echo.
  echo   pacman -S mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-pkg-config mingw-w64-clang-x86_64-gimp
  echo.
  echo Depois rode este .bat de novo. Se o MSYS2 estiver em outro
  echo lugar que nao C:\msys64, coloque a pasta
  echo clang64\bin dele no PATH e tente de novo.
  echo.
  pause
  exit /b 1
)
echo gimptool encontrado: !GIMPTOOL!

REM --- 3. Colocar a pasta do gimptool no PATH (clang e pkg-config) ---
for %%G in ("!GIMPTOOL!") do set "GIMPTOOL_DIR=%%~dpG"
set "PATH=%GIMPTOOL_DIR%;%PATH%"

where clang >nul 2>&1
if errorlevel 1 (
  echo [ERRO] clang nao encontrado na pasta do gimptool:
  echo        %GIMPTOOL_DIR%
  echo        Instale com: pacman -S mingw-w64-clang-x86_64-clang
  echo.
  pause
  exit /b 1
)
where pkg-config >nul 2>&1
if errorlevel 1 (
  echo [ERRO] pkg-config nao encontrado na pasta do gimptool:
  echo        %GIMPTOOL_DIR%
  echo        Instale com: pacman -S mingw-w64-clang-x86_64-pkg-config
  echo.
  pause
  exit /b 1
)
echo clang e pkg-config OK.
echo.

REM --- 4. Compilar (sem instalar ainda) ---
echo Compilando selecao-avancada-v2.c ...
"!GIMPTOOL!" --build selecao-avancada-v2.c
if errorlevel 1 (
  echo.
  echo [ERRO] A compilacao falhou. Copie a mensagem de erro acima
  echo e veja o README.md (secao "Solucao de problemas").
  echo.
  pause
  exit /b 1
)
echo Compilacao OK.
echo.

REM --- 5. Instalar no GIMP ---
echo Instalando no GIMP ...
"!GIMPTOOL!" --install selecao-avancada-v2.c
if errorlevel 1 (
  echo.
  echo [ERRO] A instalacao falhou. Copie a mensagem de erro acima
  echo e veja o README.md (secao "Solucao de problemas").
  echo.
  pause
  exit /b 1
)
echo.
echo ============================================================
echo   PRONTO! Plugin instalado.
echo.
echo   1. Feche o GIMP completamente e abra de novo.
echo   2. O pincel esta em:
echo      Ferramentas ^> Selection Tools ^> Pincel de selecao (janela auxiliar)
echo.
echo   Dica de teste: abra uma foto, escolha o pincel, deixe o
echo   Modo em Adicionar e contorne o olho de um gato. Em
echo   Subtrair voce apaga o excesso.
echo ============================================================
echo.
pause
exit /b 0
