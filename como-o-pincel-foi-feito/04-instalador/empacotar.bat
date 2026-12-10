@echo off
REM empacotar.bat - compila o instalador do GIMP integrado
REM com o Inno Setup, a partir da arvore ja compilada e instalada.
REM
REM Como usar: dois cliques neste arquivo. Ele precisa estar na
REM mesma pasta que instalador-gimp.iss, que e esta pasta.
REM
REM Opcional: passe o caminho da arvore instalada como argumento:
REM   empacotar.bat D:\outro\caminho\_install
REM Sem argumento, usa o caminho padrao do instalador-gimp.iss,
REM que e D:\projetoplugingimp\gimp-3.2-build\_install.
REM
REM Requisitos:
REM - Inno Setup 6 ou 7 instalado
REM - A arvore do GIMP ja compilada, com ninja install feito,
REM   precisa existir bin\gimp-3.2.exe dentro dela.
REM
REM Sem acentos neste arquivo de proposito: o cmd.exe nao lida bem
REM com UTF-8 em arquivos .bat.
REM
REM Este arquivo nao usa blocos if com parenteses e nao escreve
REM Program Files com x86 no texto. As versoes anteriores quebravam
REM no cmd.exe com erro de parenteses inesperado, primeiro na busca
REM do ISCC.exe e depois no aviso do loaders.cache. Por isso a busca
REM do ISCC.exe aqui e por where e por registro do Windows, e os
REM testes usam goto em vez de blocos.
setlocal EnableDelayedExpansion
title Empacotar instalador - GIMP 3.2 Selection Brush
echo ============================================================
echo   Empacotar GIMP 3.2 Selection Brush - Inno Setup
echo ============================================================
echo.
cd /d "%~dp0"
set "INSTALL_TREE=D:\projetoplugingimp\gimp-3.2-build\_install"
if not "%~1"=="" set "INSTALL_TREE=%~1"
if exist "!INSTALL_TREE!\bin\gimp-3.2.exe" goto tree_ok
echo [ERRO] Nao achei bin\gimp-3.2.exe em:
echo        !INSTALL_TREE!
echo.
echo Compile e instale o GIMP antes de empacotar:
echo   cd /d/projetoplugingimp/gimp-3.2-fonte
echo   ninja -C _build-clang64
echo   ninja -C _build-clang64 install
echo.
echo Ou passe a arvore certa como argumento:
echo   empacotar.bat D:\outro\caminho\_install
echo.
pause
exit /b 1
:tree_ok
echo Arvore encontrada: !INSTALL_TREE!
if not exist "!INSTALL_TREE!\lib\gdk-pixbuf-2.0\2.10.0\loaders.cache" goto cache_ok
findstr /C:"_install" "!INSTALL_TREE!\lib\gdk-pixbuf-2.0\2.10.0\loaders.cache" >nul
if errorlevel 1 goto cache_ok
echo [ERRO] loaders.cache ainda tem caminho absoluto para a pasta do build.
echo        Rode o empacotar-dlls.sh novo e gere o instalador de novo.
echo.
pause
exit /b 1
:cache_ok
echo loaders.cache ok.
set "ISCC="
for /f "delims=" %%G in ('where ISCC 2^>nul') do if not defined ISCC set "ISCC=%%G"
if defined ISCC goto iscc_found
if exist "%LOCALAPPDATA%\Programs\Inno Setup 7\ISCC.exe" set "ISCC=%LOCALAPPDATA%\Programs\Inno Setup 7\ISCC.exe"
if defined ISCC goto iscc_found
if exist "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe" set "ISCC=%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe"
if defined ISCC goto iscc_found
for /f "tokens=2*" %%A in ('reg query "HKCU\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Inno Setup 7_is1" /v InstallLocation 2^>nul') do if not "%%B"=="" if not defined ISCC set "ISCC=%%BISCC.exe"
if defined ISCC goto iscc_found
for /f "tokens=2*" %%A in ('reg query "HKCU\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Inno Setup 6_is1" /v InstallLocation 2^>nul') do if not "%%B"=="" if not defined ISCC set "ISCC=%%BISCC.exe"
if defined ISCC goto iscc_found
for /f "tokens=2*" %%A in ('reg query "HKLM\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Inno Setup 7_is1" /v InstallLocation 2^>nul') do if not "%%B"=="" if not defined ISCC set "ISCC=%%BISCC.exe"
if defined ISCC goto iscc_found
for /f "tokens=2*" %%A in ('reg query "HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Inno Setup 7_is1" /v InstallLocation 2^>nul') do if not "%%B"=="" if not defined ISCC set "ISCC=%%BISCC.exe"
if defined ISCC goto iscc_found
for /f "tokens=2*" %%A in ('reg query "HKLM\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Inno Setup 6_is1" /v InstallLocation 2^>nul') do if not "%%B"=="" if not defined ISCC set "ISCC=%%BISCC.exe"
if defined ISCC goto iscc_found
for /f "tokens=2*" %%A in ('reg query "HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Inno Setup 6_is1" /v InstallLocation 2^>nul') do if not "%%B"=="" if not defined ISCC set "ISCC=%%BISCC.exe"
if defined ISCC goto iscc_found
echo [ERRO] ISCC.exe do Inno Setup nao encontrado.
echo.
echo Instale o Inno Setup 6 ou 7 e rode este .bat de novo.
echo Se ja instalou em outro lugar, coloque a pasta dele no PATH.
echo.
pause
exit /b 1
:iscc_found
echo Inno Setup encontrado: !ISCC!
echo.
echo Compilando instalador-gimp.iss ...
if "%~1"=="" goto compile_default
"!ISCC!" /DInstallTree="!INSTALL_TREE!" instalador-gimp.iss
goto compile_done
:compile_default
"!ISCC!" instalador-gimp.iss
:compile_done
if errorlevel 1 goto compile_erro
echo.
echo ============================================================
echo   PRONTO! Instalador gerado em:
echo   %~dp0Output\GIMP-3.2-Selection-Brush-Setup.exe
echo.
echo   Teste instalando numa pasta qualquer e abrindo o GIMP:
echo   a ferramenta Selection Brush tem que estar no grupo
echo   Retangulo/Elipse da caixa de ferramentas.
echo ============================================================
echo.
pause
exit /b 0
:compile_erro
echo.
echo [ERRO] A compilacao do instalador falhou. Veja a mensagem acima.
echo.
pause
exit /b 1
