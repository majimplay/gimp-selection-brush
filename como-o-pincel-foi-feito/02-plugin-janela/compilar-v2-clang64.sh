#!/bin/bash
# ==========================================================================
# compilar-v2-clang64.sh -- compila e instala selecao-avancada-v2.c
# --------------------------------------------------------------------------
# USO (no terminal "MSYS2 CLANG64", nao no UCRT64 nem no MSYS):
#   1. Copie este arquivo e o selecao-avancada-v2.c para a mesma pasta,
#      ex.: D:\projetoplugingimp\selecao-avancada-gimp-3.2.8
#   2. No terminal CLANG64:
#        cd /d/projetoplugingimp/selecao-avancada-gimp-3.2.8
#        bash compilar-v2-clang64.sh
#
# PRE-REQUISITO (uma vez so, no CLANG64):
#   pacman -S mingw-w64-clang-x86_64-clang \
#             mingw-w64-clang-x86_64-pkg-config \
#             mingw-w64-clang-x86_64-gimp
#   (o pacote -gimp traz o gimptool-3.2 do MSYS2, que e o que funciona;
#    o gimptool que vem dentro de "C:\Program Files\GIMP 3\bin" nao
#    funciona sozinho, porque nao acha o pkg-config.)
# ==========================================================================

# Vai para a pasta onde este script esta (a pasta do .c).
cd "$(cd "$(dirname "$0")" && pwd)" || exit 1

echo "== Pasta: $(pwd)"
echo ""

# --- 1. Checa o arquivo-fonte -------------------------------------------
if [ ! -f selecao-avancada-v2.c ]; then
  echo "ERRO: selecao-avancada-v2.c nao esta nesta pasta."
  echo "Baixe o arquivo e copie para: $(pwd)"
  exit 1
fi

# --- 2. Checa as ferramentas ---------------------------------------------
for cmd in clang pkg-config gimptool-3.2; do
  if ! command -v "$cmd" >/dev/null 2>&1; then
    echo "ERRO: '$cmd' nao encontrado no CLANG64."
    echo "Instale com:"
    echo "  pacman -S mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-pkg-config mingw-w64-clang-x86_64-gimp"
    exit 1
  fi
done
echo "OK: clang, pkg-config e gimptool-3.2 encontrados."
gimptool-3.2 --version
echo ""

# --- 3. Compila sem instalar (so para ver os erros, se houver) ----------
echo "== Compilando (teste, sem instalar)..."
gimptool-3.2 --build selecao-avancada-v2.c || {
  echo ""
  echo "ERRO na compilacao. Copie a mensagem de erro acima e me mande."
  exit 1
}
echo "OK: compilou."
echo ""

# --- 4. Instala no GIMP do usuario ---------------------------------------
echo "== Instalando no GIMP..."
gimptool-3.2 --install selecao-avancada-v2.c || {
  echo ""
  echo "ERRO na instalacao. Copie a mensagem de erro acima e me mande."
  exit 1
}

# --- 5. Confere onde foi parar -------------------------------------------
echo ""
echo "== Procurando o .exe instalado..."
find "${APPDATA}/GIMP" -name "selecao-avancada-v2.exe" 2>/dev/null
echo ""
echo "PRONTO. Feche o GIMP por completo e abra de novo."
echo "Menu: Ferramentas > Selection Tools > Pincel de seleção (janela auxiliar)"
echo "      Ferramentas > Selection Tools > Pintar coração vermelho na seleção"
