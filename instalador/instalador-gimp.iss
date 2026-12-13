; ============================================================
;  instalador-gimp.iss -- Inno Setup 6 ou 7
;  Empacota o GIMP 3.2.8 ja compilado COM a ferramenta
;  Pincel de Selecao dentro, num instalador para Windows.
;
;  Como compilar: dois cliques em empacotar.bat (nesta pasta),
;  ou, no prompt de comando, com o ISCC.exe do Inno Setup
;  instalado na maquina, por exemplo:
;    ISCC.exe instalador-gimp.iss
;
;  O QUE ESTE INSTALADOR EMPACOTA:
;  A arvore inteira de um GIMP ja compilado e instalado com
;  "ninja install" (bin, lib, share, etc.), que ja contem a
;  ferramenta Selection Brush no nucleo. Ele NAO inclui o
;  plugin-janela (plugin-janela/): o GIMP integrado ja tem a
;  ferramenta, o plugin-janela seria redundante.
;
;  Antes de compilar, o loaders.cache em
;  lib\gdk-pixbuf-2.0\2.10.0\loaders.cache tem que ter caminhos
;  RELATIVOS (o empacotar-dlls.sh, passo 4, ja faz isso). Com
;  caminhos absolutos para a pasta do build, o GIMP instalado
;  depende da pasta _install e para de abrir sem ela. O
;  empacotar.bat aborta se o cache ainda for absoluto. Nao apague
;  o loaders.cache: sem ele nenhum loader de imagem carrega.
;
;  ONDE AJUSTAR:
;  - InstallTree abaixo: caminho da arvore compilada. O padrao e
;    o caminho usado na maquina do autor. Para usar outro caminho,
;    edite aqui OU passe na linha de comando do ISCC:
;      ISCC.exe /DInstallTree="D:\outro\caminho\_install" instalador-gimp.iss
;    (a opcao /D tem prioridade sobre o padrao abaixo)
;  - AppVersion: versao deste pacote (nao e a versao do GIMP).
;  - DefaultDirName: pasta de instalacao final.
;
;  Sem acentos neste arquivo de proposito: evita problema de
;  encoding entre editores e o compilador do Inno Setup.
; ============================================================

#ifndef InstallTree
#define InstallTree "D:\projetoplugingimp\gimp-3.2-build\_install"
#endif

; Falha a compilacao com mensagem clara se a arvore nao existir.
#if !DirExists(InstallTree)
  #error "Pasta da arvore compilada nao encontrada. Ajuste InstallTree no inicio deste .iss ou passe /DInstallTree=... para o ISCC.exe. Caminho atual: " + InstallTree
#endif
#if !FileExists(InstallTree + "\\bin\\gimp-3.2.exe")
  #error "Nao achei bin\\gimp-3.2.exe dentro da arvore. Rode o 'ninja install' do GIMP antes de empacotar. Caminho atual: " + InstallTree
#endif

#define AppName "GIMP 3.2 Selection Brush"
#define AppVersion "1.0.1"
#define AppPublisher "Fabricio"
#define AppExe "bin\\gimp-3.2.exe"

[Setup]
AppId={{8F3A2C1D-4E5B-4A7C-9D2F-1A2B3C4D5E6F}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={commonpf}\GIMP 3.2 Selection Brush
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
ArchitecturesInstallIn64BitMode=x64compatible
; GIMP 3.2.8 oficial exige Windows 10 versao 1903 (build 18362)
; ou mais novo. Sem esta linha o instalador instala ate no
; Windows 7 e o GIMP so falha ao abrir, com o erro criptico de
; falta do api-ms-win-crt-runtime-l1-1-0.dll (Universal C Runtime,
; que no Windows 7/8.1 nao vem no sistema; testado em 2026-12-13
; numa VM Windows 7 em hungaro). Com MinVersion o Inno Setup
; avisa na hora e nao instala.
MinVersion=10.0.18362
PrivilegesRequired=admin
OutputDir=Output
OutputBaseFilename=GIMP-3.2-Selection-Brush-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
; O instalador e so o GIMP 3.2.8 compilado com a ferramenta dentro.
; (O GIMP em si e GPLv3+; este pacote so empacota o binario.)

[Files]
; A arvore inteira do GIMP instalado. Excludes tira os .pdb
; (simbolos de debug): o script de instalacao do GIMP copia um
; .pdb para junto de cada plug-in, e o GIMP tenta executa-los como
; plug-ins ("Exec format error"). Sem os .pdb, o GIMP abre limpo.
Source: "{#InstallTree}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs; Excludes: "*.pdb"

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\Desinstalar {#AppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Criar atalho na area de trabalho"; GroupDescription: "Atalhos:"

[Run]
Filename: "{app}\{#AppExe}"; Description: "Abrir o GIMP agora"; Flags: postinstall skipifsilent nowait
