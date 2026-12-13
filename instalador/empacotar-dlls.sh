#!/bin/bash
# ============================================================
#  empacotar-dlls.sh -- junta as DLLs de runtime do MSYS2 na
#  arvore do GIMP ja instalada, para o instalador funcionar em
#  qualquer PC, sem o MSYS2.
#
#  Rodar no terminal MSYS2 CLANG64, depois do "ninja install":
#    cd /d/projetoplugingimp/selecao-avancada-gimp-3.2.8
#    bash instalador/empacotar-dlls.sh
#  (ou copie este arquivo para a pasta do projeto e rode de la)
#
#  Por que precisa disso:
#  o "ninja install" instala so o que o GIMP compilou. As DLLs
#  de runtime (glib, gtk, cairo, gegl, etc.) ficam em
#  C:\msys64\clang64\bin e o GIMP so abria antes porque o
#  terminal CLANG64 poe essa pasta no PATH. Quem instala pelo
#  Setup.exe nao tem o MSYS2, entao o GIMP falha ao abrir com
#  "libglib-2.0-0.dll nao foi encontrado" (e depois libgobject,
#  libintl, libgio, ... uma por vez).
#
#  O que o script faz (mesmo trabalho do script oficial do GIMP,
#  build/windows/2_bundle-gimp-uni_base.py, numa versao simples):
#  1. Passa o ldd em todo .exe/.dll da arvore e copia para bin/
#     cada DLL do CLANG64 que eles precisam.
#  2. Copia os helpers do GLib (gdbus.exe, gspawn-helper.exe).
#  3. Copia e compila os schemas do GLib.
#  4. Copia os loaders do gdk-pixbuf e gera o loaders.cache com
#     caminhos RELATIVOS (absoluto aponta para a pasta do build e
#     quebra o GIMP instalado em outro PC).
#  5. Copia os icones Adwaita e hicolor (sem eles a UI quebra).
#  6. Copia os .typelib (plug-ins em Python).
#  7. Modulos do GIO (rede, etc.).
#  8. Extensoes do BABL e operacoes do GEGL (sem elas o GIMP
#     morre no inicio com babl_fatal: babl_format("CIE Lab float")
#     not found).
#  9. Segundo passe do ldd so nos modulos carregados por dlopen
#     (babl/gegl/pixbuf/gio): as DLLs que eles precisam nao foram
#     pegas no passo 1, porque naquela hora eles ainda nao estavam
#     na arvore. Sem isso o GEGL nao carrega operacoes como o
#     "gegl:seamless-clone" e o GIMP para com "GEGL operation
#     missing!".
# 9b. Fechamento transitivo: repete o ldd na arvore inteira
#     (incluindo as DLLs recem-copiadas para bin/) ate nao aparecer
#     DLL nova. Sem isso faltam as dependencias DAS dependencias:
#     o file-ps.exe precisa do libgs-10.dll (Ghostscript), que por
#     sua vez precisa de libidn-12.dll e libjbig2dec-0.dll, e o
#     passo 1 so copiou o libgs. Resultado no Windows 10 limpo
#     (teste em VM, 2026-12-13): duas telas de erro do file-ps.exe
#     ao abrir o GIMP, que so abria depois de clicar OK nas duas.
# 10. Testa o gimp-console SEM o MSYS2 no PATH.
#
#  Depois daqui: apague os .pdb e rode o empacotar.bat.
# ============================================================
set -e

INSTALL_TREE=/d/projetoplugingimp/gimp-3.2-build/_install
MSYS_PREFIX=/clang64

if [ ! -x "$INSTALL_TREE/bin/gimp-3.2.exe" ]; then
  echo "[ERRO] Nao achei $INSTALL_TREE/bin/gimp-3.2.exe"
  echo "Rode o 'ninja install' do GIMP antes de empacotar as DLLs."
  exit 1
fi

echo "== 1. DLLs que os binarios precisam (ldd, pode demorar 1-2 min) =="
cd "$INSTALL_TREE"
find . -type f \( -name '*.exe' -o -name '*.dll' \) -print0 |
while IFS= read -r -d '' f; do
  ldd "$f" 2>/dev/null | awk '/=> \/clang64\// {print $3}'
done | sort -u > /tmp/dlls-necessarias.txt
echo "DLLs encontradas: $(wc -l < /tmp/dlls-necessarias.txt)"
while IFS= read -r dll; do cp -n "$dll" bin/; done < /tmp/dlls-necessarias.txt
echo "DLLs copiadas para bin/: $(ls bin/*.dll | wc -l)"

echo "== 2. Helpers do GLib =="
cp -n "$MSYS_PREFIX/bin/gdbus.exe" "$MSYS_PREFIX/bin/gspawn-helper.exe" bin/ 2>/dev/null || true

echo "== 3. Schemas do GLib =="
mkdir -p share/glib-2.0/schemas
cp -n "$MSYS_PREFIX/share/glib-2.0/schemas/"*.gschema.xml share/glib-2.0/schemas/ 2>/dev/null || true
# Os enums (ex.: org.gnome.desktop.GDesktopProxyMode, usado por
# org.gnome.system.proxy.gschema.xml) vivem em *.enums.xml no
# mesmo diretorio. Sem eles o glib-compile-schemas ignora o
# arquivo do proxy com erro e o gschemas.compiled sai incompleto.
cp -n "$MSYS_PREFIX/share/glib-2.0/schemas/"*.enums.xml share/glib-2.0/schemas/ 2>/dev/null || true
"$MSYS_PREFIX/bin/glib-compile-schemas" share/glib-2.0/schemas
echo "gschemas.compiled gerado."

echo "== 4. Loaders do gdk-pixbuf =="
mkdir -p lib/gdk-pixbuf-2.0/2.10.0/loaders
cp -n "$MSYS_PREFIX/lib/gdk-pixbuf-2.0/2.10.0/loaders/"*.dll lib/gdk-pixbuf-2.0/2.10.0/loaders/ 2>/dev/null || true
cd lib/gdk-pixbuf-2.0/2.10.0
# Passar os arquivos .dll explicitamente: passar so o diretorio
# "loaders" faz o query-loaders tentar abrir "loaders.dll"
# (g_module_open failed) e o loaders.cache sai vazio.
"$MSYS_PREFIX/bin/gdk-pixbuf-query-loaders.exe" loaders/*.dll > loaders.cache
if grep -q "libpixbufloader-" loaders.cache; then
  echo "loaders.cache gerado com $(grep -c 'libpixbufloader-' loaders.cache) loaders."
else
  echo "[AVISO] loaders.cache parece vazio, confira com: cat loaders.cache"
fi
# Caminhos ABSOLUTOS no cache quebram o instalador em outro PC:
# o cache gerado aqui traz "D:/projetoplugingimp/.../_install/lib/...",
# que nao existe na maquina de quem instalar. O gdk-pixbuf
# relocatable usa caminho absoluto como esta, mas caminho RELATIVO
# ele resolve a partir do prefixo instalado (gdk-pixbuf-io.c,
# build_module_path: relativo -> toplevel + caminho). Por isso
# reescreve para relativo ("lib/gdk-pixbuf-2.0/2.10.0/loaders/...").
# NAO apague o loaders.cache: sem ele o gdk-pixbuf nao carrega
# nenhum loader (so avisa "Cannot open pixbuf loader module file")
# e os icones/imagens somem. Testado em 2026-12-09: o GIMP instalado
# parou de abrir com _install renomeado para _install.bak, com o
# cache apontando para D:/projetoplugingimp/.../_install.
sed -i 's|"[^"]*_install/|"|g' loaders.cache
if grep -q "_install" loaders.cache; then
  echo "[AVISO] loaders.cache ainda tem caminho absoluto, confira com: cat loaders.cache"
else
  echo "loaders.cache com caminhos relativos (ok para distribuir)."
fi
cd "$INSTALL_TREE"

echo "== 5. Icones Adwaita e hicolor =="
mkdir -p share/icons
cp -rn "$MSYS_PREFIX/share/icons/Adwaita" "$MSYS_PREFIX/share/icons/hicolor" share/icons/ 2>/dev/null || true

echo "== 6. Typelibs (plug-ins em Python) =="
mkdir -p lib/girepository-1.0
cp -n "$MSYS_PREFIX/lib/girepository-1.0/"*.typelib lib/girepository-1.0/ 2>/dev/null || true

echo "== 7. Modulos do GIO (rede, etc.) =="
mkdir -p lib/gio/modules
cp -n "$MSYS_PREFIX/lib/gio/modules/"*.dll lib/gio/modules/ 2>/dev/null || true

echo "== 8. Extensoes do BABL e operacoes do GEGL =="
# O ninja install nao instala o BABL nem o GEGL, eles sao deps do
# MSYS2 e ficam em /clang64/lib/babl-0.1 e /clang64/lib/gegl-0.4.
# Pelo CLANG64 o GIMP achava eles la. Com relocatable-bundle=yes
# ele procura dentro do proprio prefixo (_install/lib/...), onde
# nao tinha nada, e morre no inicio com:
#   babl_fatal: babl_format("CIE Lab float"): not found
# O ldd nao pega essas DLLs porque elas sao carregadas em tempo
# de execucao (dlopen), nao linkadas, por isso precisa copiar a
# pasta inteira, igual ao script oficial do GIMP.
mkdir -p lib/babl-0.1 lib/gegl-0.4
cp -n "$MSYS_PREFIX/lib/babl-0.1/"*.dll lib/babl-0.1/ 2>/dev/null || true
cp -rn "$MSYS_PREFIX/lib/gegl-0.4/"* lib/gegl-0.4/ 2>/dev/null || true
cp -rn "$MSYS_PREFIX/share/babl-0.1" share/ 2>/dev/null || true
cp -rn "$MSYS_PREFIX/share/gegl-0.4" share/ 2>/dev/null || true
echo "babl: $(ls lib/babl-0.1/*.dll 2>/dev/null | wc -l) extensoes, gegl: $(find lib/gegl-0.4 -type f | wc -l) arquivos"

echo "== 9. Segundo passe do ldd nos modulos (dlopen) =="
# As operacoes do GEGL e as extensoes do BABL sao carregadas por
# dlopen, entao o passo 1 nao viu as DLLs que ELAS precisam.
# Ex.: o seamless-clone nao carrega se faltar uma DLL dele, e o
# GIMP para com "GEGL operation missing! gegl:seamless-clone".
find lib/babl-0.1 lib/gegl-0.4 lib/gdk-pixbuf-2.0 lib/gio/modules -type f -name '*.dll' -print0 2>/dev/null |
while IFS= read -r -d '' f; do
  ldd "$f" 2>/dev/null | awk '/=> \/clang64\// {print $3}'
done | sort -u > /tmp/dlls-modulos.txt
echo "DLLs dos modulos: $(wc -l < /tmp/dlls-modulos.txt)"
while IFS= read -r dll; do cp -n "$dll" bin/; done < /tmp/dlls-modulos.txt
echo "DLLs em bin/ agora: $(ls bin/*.dll | wc -l)"

echo "== 9b. Fechamento transitivo das DLLs =="
# O passo 1 copia as DLLs que os binarios da arvore pedem, mas nao
# as DLLs que ESSAS DLLs pedem. Ex.: file-ps.exe -> libgs-10.dll
# (Ghostscript) -> libidn-12.dll, libjbig2dec-0.dll. Na maquina de
# build o MSYS2 no PATH esconde a falta; no PC de quem instala,
# o GIMP abre com telas de erro do file-ps.exe (VM Windows 10
# limpa, 2026-12-13). Por isso repete o ldd na arvore inteira,
# agora incluindo bin/, ate nao entrar DLL nova.
for passe in 1 2 3 4 5; do
  find . -type f \( -name '*.exe' -o -name '*.dll' \) -print0 |
  while IFS= read -r -d '' f; do
    ldd "$f" 2>/dev/null | awk '/=> \/clang64\// {print $3}'
  done | sort -u > /tmp/dlls-fechamento.txt
  novas=0
  while IFS= read -r dll; do
    base=$(basename "$dll")
    if [ ! -e "bin/$base" ]; then
      cp "$dll" bin/
      novas=$((novas + 1))
      echo "  + $base"
    fi
  done < /tmp/dlls-fechamento.txt
  echo "passe $passe: $novas DLLs novas (bin/ com $(ls bin/*.dll | wc -l) DLLs)"
  if [ "$novas" -eq 0 ]; then
    break
  fi
done

# Guarda especifica do caso que quebrou: se o plug-in PostScript
# esta na arvore, as DLLs do Ghostscript tem que estar em bin/.
# Se um dia os nomes mudarem de versao, atualize esta lista.
if find . -name 'file-ps.exe' | grep -q .; then
  for dll in libgs-10.dll libidn-12.dll libjbig2dec-0.dll; do
    if [ ! -e "bin/$dll" ]; then
      echo "[ERRO] file-ps.exe presente mas bin/$dll faltando."
      echo "O GIMP abriria com tela de erro no PC de quem instalar."
      exit 1
    fi
  done
  echo "file-ps: libgs, libidn e libjbig2dec presentes em bin/."
fi

echo "== 10. Teste: gimp-console SEM o MSYS2 no PATH =="
PATH=/usr/bin:/bin "$INSTALL_TREE/bin/gimp-console-3.2.exe" --version

echo ""
echo "============================================================"
echo "  PRONTO! Arvore com as DLLs em:"
echo "  $INSTALL_TREE"
echo ""
echo "  Proximos passos:"
echo "    find $INSTALL_TREE -name '*.pdb' -delete"
echo "    cd <pasta do instalador> && empacotar.bat"
echo "  Depois desinstale o GIMP anterior e instale o novo Setup.exe."
echo "============================================================"
