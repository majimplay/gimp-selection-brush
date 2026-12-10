# Integração total — Pincel de Seleção DENTRO do GIMP

## O problema

O plugin da outra IA funciona, e o print prova: janela
"Seleção avançada — pincel auxiliar", Modo Adicionar, Raio 10,
Zoom 400%, borda pontilhada e círculo do pincel. Mas ele só abre
**numa janela separada**: a pintura acontece numa prévia
(miniatura), não no canvas do GIMP.

Integração total é o pincel **dentro** do GIMP, como uma ferramenta
de verdade:

- [ ] Ícone na caixa de ferramentas, ao lado de Retângulo / Livre / Varinha
- [ ] Barra de opções própria: **Modo** (os 4 botões nativos:
      Substituir / Adicionar / Subtrair / Interseção) + **Raio**
- [ ] Mouse direto no canvas, com o zoom e o pan do próprio GIMP
      (inclusive 1000%, sem limite de 400% e sem miniatura borrada)
- [ ] Borda da seleção com "marching ants" animada, desenhada pelo
      próprio GIMP — sem precisar desenhar pontilhado na mão
- [x] Círculo do pincel seguindo o mouse no canvas — implementado
      na v4 (2026-12-07): o virtual `draw()` do `GimpDrawTool`
      desenha o círculo com o raio real (`gimp_draw_tool_add_arc`,
      como o fallback do Paint Tool); `oper_update` liga/desliga o
      draw tool conforme o mouse entra/sai do canvas e o `motion`
      redesenha durante a pincelada. Corrigido na v4.1 (2026-12-07):
      `pause()`/`resume()` agora andam em par nos dois lugares,
      como no Paint Tool — sem o `pause()`, o `resume()` da v4 não
      redesenhava e o círculo ficava parado. Só falta recompilar
      esse arquivo (`ninja` incremental) e testar no GIMP.
- [ ] Um traço = um passo de undo (Ctrl+Z desfaz o traço inteiro)
- [ ] Shift = Adicionar, Ctrl = Subtrair, como nas demais
      ferramentas de seleção

## Por que isso exige recompilar o GIMP

Ferramenta de canvas só existe no núcleo (`app/tools/`). Plugin
externo (libgimp) não registra ferramenta, não recebe mouse do
canvas e não aparece na caixa de ferramentas. Não há atalho:
integração total = compilar o GIMP com a ferramenta dentro.
É trabalhoso, mas é o único caminho — e os arquivos estão prontos
neste pacote.

## Arquivos da integração (Parte B)

| Arquivo | Papel |
|---|---|
| `gimpselectionbrushtool.h` / `.c` | A ferramenta: herda de `GimpSelectionTool`, `button_press` / `motion` / `button_release` no canvas, lê o Modo em `options->operation`, raio nas opções |
| `gimpselectionbrushtool-options.h` / `.c` | Opções: herda de `GimpSelectionOptions` (o Modo vem daqui), acrescenta só a propriedade `radius` (1–200, padrão 20) |
| `registro-tools.txt` | Trechos exatos a colar em `app/tools/gimp-tools.c`, `app/tools/meson.build` e `etc/toolrc` — verificados contra a tag `GIMP_3_2_8` |
| `selecao-avancada-v2.c` | Plugin-janela corrigido (auxiliar). Continua útil como plano B e para testar a lógica sem recompilar o GIMP |

## Passo a passo — Linux

```bash
# 1. Dependências (Debian/Ubuntu; ajuste para a sua distro)
sudo apt install git meson ninja-build gcc pkg-config \
  libgtk-3-dev libgegl-dev libbabl-dev libjson-glib-dev \
  libmypaint-dev libpoppler-glib-dev libwebkit2gtk-4.1-dev \
  libgirepository1.0-dev gettext appstream

# 2. Baixar o fonte do GIMP 3.2.8 (a MESMA versão do seu GIMP instalado)
git clone --depth 1 --branch GIMP_3_2_8 https://gitlab.gnome.org/GNOME/gimp.git gimp-3.2
cd gimp-3.2
git submodule update --init

# 3. Copiar os arquivos da Parte B
cp /caminho/do/pacote/gimpselectionbrushtool.h \
   /caminho/do/pacote/gimpselectionbrushtool.c \
   /caminho/do/pacote/gimpselectionbrushtool-options.h \
   /caminho/do/pacote/gimpselectionbrushtool-options.c \
   app/tools/

# 4. Aplicar o registro (veja registro-tools.txt)
#    - app/tools/gimp-tools.c: incluir o header e registrar o tipo
#    - app/tools/meson.build: adicionar os 2 arquivos .c
#    - etc/toolrc: incluir no grupo Retangulo/Elipse (perfis novos)

# 5. Compilar (demora: reserve 30–90 min na primeira vez)
meson setup build --prefix=/opt/gimp-3.2
ninja -C build

# 6. Rodar o GIMP compilado (sem instalar por cima do seu)
./build/app/gimp-3.2
```

## Passo a passo — Windows (MSYS2 CLANG64)

**O ambiente certo é o CLANG64, não o UCRT64.** O script oficial
de build do GIMP 3.2 (`build/windows/1_build-deps-msys2.ps1`, na
tag `GIMP_3_2_8`) define `MSYSTEM_PREFIX=clang64` em x86_64 e
instala os pacotes `mingw-w64-clang-x86_64-*`; o CI oficial
também compila o GIMP para Windows no CLANG64. É o mesmo ambiente
onde o `gimptool-3.2` já funcionou para o plugin-janela. Não use
o UCRT64 para compilar o fonte: os pacotes e os `.pc` seriam
outros e o meson acharia as dependências erradas.

Pastas usadas abaixo (tudo dentro de `D:\projetoplugingimp`,
que no terminal CLANG64 é `/d/projetoplugingimp`):
- fonte: `/d/projetoplugingimp/gimp-3.2-fonte`
- instalação do GIMP compilado: `/d/projetoplugingimp/gimp-3.2-build/_install`
  (separado do GIMP instalado em `D:\projetoplugingimp\GIMP 3` —
  não instale por cima dele).

```bash
# 1. No terminal MSYS2 CLANG64: atualiza o sistema (duas vezes, se pedir)
pacman -Syu

# 2. Dependências do build do GIMP 3.2.8, lista exata de
#    build/windows/all-deps-uni.txt (tag GIMP_3_2_8), com
#    ${MINGW_PACKAGE_PREFIX} = mingw-w64-clang-x86_64.
#    --needed pula o que voce ja tem (boa parte veio junto com o
#    pacote mingw-w64-clang-x86_64-gimp). Sao ~53 pacotes + git.
#    Vai baixar bastante coisa; deixa rodando.
pacman -S --needed git mingw-w64-clang-x86_64-gettext-tools mingw-w64-clang-x86_64-gi-docgen mingw-w64-clang-x86_64-gobject-introspection mingw-w64-clang-x86_64-libxslt mingw-w64-clang-x86_64-meson mingw-w64-clang-x86_64-perl mingw-w64-clang-x86_64-toolchain mingw-w64-clang-x86_64-vala mingw-w64-clang-x86_64-aalib mingw-w64-clang-x86_64-appstream mingw-w64-clang-x86_64-atk mingw-w64-clang-x86_64-bzip2 mingw-w64-clang-x86_64-cairo mingw-w64-clang-x86_64-cfitsio mingw-w64-clang-x86_64-drmingw mingw-w64-clang-x86_64-fontconfig mingw-w64-clang-x86_64-freetype mingw-w64-clang-x86_64-gdk-pixbuf2 mingw-w64-clang-x86_64-gexiv2 mingw-w64-clang-x86_64-ghostscript mingw-w64-clang-x86_64-glib2 mingw-w64-clang-x86_64-glib-networking mingw-w64-clang-x86_64-gobject-introspection-runtime mingw-w64-clang-x86_64-graphviz mingw-w64-clang-x86_64-gtk3 mingw-w64-clang-x86_64-harfbuzz mingw-w64-clang-x86_64-iso-codes mingw-w64-clang-x86_64-json-glib mingw-w64-clang-x86_64-lcms2 mingw-w64-clang-x86_64-libarchive mingw-w64-clang-x86_64-libheif mingw-w64-clang-x86_64-libjpeg-turbo mingw-w64-clang-x86_64-libjxl mingw-w64-clang-x86_64-libmng mingw-w64-clang-x86_64-libmypaint mingw-w64-clang-x86_64-libpng mingw-w64-clang-x86_64-librsvg mingw-w64-clang-x86_64-libtiff mingw-w64-clang-x86_64-libwebp mingw-w64-clang-x86_64-libwmf mingw-w64-clang-x86_64-maxflow mingw-w64-clang-x86_64-mypaint-brushes2 mingw-w64-clang-x86_64-openexr mingw-w64-clang-x86_64-openjpeg2 mingw-w64-clang-x86_64-pango mingw-w64-clang-x86_64-poppler mingw-w64-clang-x86_64-poppler-data mingw-w64-clang-x86_64-python mingw-w64-clang-x86_64-python-gobject mingw-w64-clang-x86_64-qoi mingw-w64-clang-x86_64-xz mingw-w64-clang-x86_64-zlib mingw-w64-clang-x86_64-cmake

# 3. Baixar o fonte do GIMP 3.2.8 (a MESMA versao do seu GIMP instalado)
cd /d/projetoplugingimp
git clone --depth 1 --branch GIMP_3_2_8 https://gitlab.gnome.org/GNOME/gimp.git gimp-3.2-fonte
cd gimp-3.2-fonte
git submodule update --init

# 4. Copiar os 4 arquivos da Parte B (baixar a versao corrigida do
#    pacote; a pasta selecao-avancada-gimp-3.2.8 ainda nao tem os
#    arquivos de opcoes nem o registro-tools.txt)
cp /d/projetoplugingimp/selecao-avancada-gimp-3.2.8/gimpselectionbrushtool.h \
   /d/projetoplugingimp/selecao-avancada-gimp-3.2.8/gimpselectionbrushtool.c \
   /d/projetoplugingimp/selecao-avancada-gimp-3.2.8/gimpselectionbrushtool-options.h \
   /d/projetoplugingimp/selecao-avancada-gimp-3.2.8/gimpselectionbrushtool-options.c \
   app/tools/

# 5. Aplicar o registro (veja registro-tools.txt)
#    - app/tools/gimp-tools.c: incluir o header e registrar o tipo
#    - app/tools/meson.build: adicionar os 2 arquivos .c
#    - etc/toolrc: incluir no grupo Retangulo/Elipse (perfis novos)

# 6. Configurar o build. Usa o babl 0.1.128 e o gegl 0.4.72 DO
#    SISTEMA (MSYS2) -- sao as mesmas versoes das tags BABL_0_1_128
#    e GEGL_0_4_72, entao nao precisa compilar babl/gegl do fonte.
#    Se o meson reclamar de versao de alguma dependencia, o caminho
#    oficial e compilar babl/gegl do fonte como faz
#    build/windows/1_build-deps-msys2.ps1 (funcao self_build).
meson setup _build-clang64 \
  --prefix=/d/projetoplugingimp/gimp-3.2-build/_install \
  -Drelocatable-bundle=no -Dpkgconfig.relocatable=true \
  -Denable-default-bin=enabled

# 7. Compilar (demora: reserve 30-90 min na primeira vez, e varios GB
#    de disco) e instalar no prefixo separado
ninja -C _build-clang64
ninja -C _build-clang64 install

# 8. Rodar o GIMP compilado PELO TERMINAL CLANG64 (as DLLs do
#    CLANG64 precisam estar no PATH; pelo Explorer pode faltar DLL)
/d/projetoplugingimp/gimp-3.2-build/_install/bin/gimp-3.2.exe
```

Se o build travar em dependência, me mande a mensagem de erro do
meson/ninja que eu corrijo — não troque de ambiente (UCRT64) no
meio do caminho.

## Distribuir (instalador)

O fluxo acima é o modo de **desenvolvimento**: serve para testar
o GIMP na sua máquina. Para gerar o instalador que outras pessoas
vão baixar, faltam duas coisas — e foi exatamente isso que quebrou
na primeira tentativa de instalador (ele compilou e instalou com
exit code 0, mas o GIMP instalado não abria).

### Por que o instalador quebrou

1. **Faltam as DLLs de runtime.** O `ninja install` instala só o
   que o GIMP compilou. As DLLs de runtime (glib, gtk, cairo,
   gegl, etc.) ficam em `C:\msys64\clang64\bin`, e o GIMP só
   abria antes porque o terminal CLANG64 põe essa pasta no PATH.
   Quem instala pelo `Setup.exe` não tem o MSYS2: o GIMP falha
   ao abrir com `libglib-2.0-0.dll não foi encontrado` — e depois
   `libgobject-2.0-0.dll`, `libintl-8.dll`, `libgio-2.0-0.dll`...
   uma por vez, porque faltam dezenas. Não adianta copiar uma DLL
   só. A solução é copiar as DLLs para dentro da árvore instalada
   (é o que faz o script oficial do GIMP,
   `build/windows/2_bundle-gimp-uni_base.py`; aqui usamos
   `instalador/empacotar-dlls.sh`, uma versão simples do mesmo
   trabalho, já no repositório).
2. **`-Drelocatable-bundle=no` é modo de desenvolvimento.** Nesse
   modo, os caminhos dos arquivos de dados são gravados no binário
   apontando para o prefixo do build
   (`D:\projetoplugingimp\gimp-3.2-build\_install`). No PC de
   outra pessoa esse caminho não existe, e o GIMP nem acharia os
   próprios arquivos de dados. Com `-Drelocatable-bundle=yes` os
   caminhos passam a ser calculados em relação ao executável, e o
   GIMP funciona em qualquer pasta de instalação. (A documentação
   oficial do GIMP diz que com `no` o GIMP deve ser rodado com um
   perfil `.ps1` que ajusta o PATH — é o modo dev, não o de
   distribuição.)

### Passo a passo (terminal CLANG64)

```bash
cd /d/projetoplugingimp/gimp-3.2-fonte

# (a) Confira a opção atual (é um combo yes/no/platform-default
#     no GIMP 3.2.x; para distribuir, o valor esperado é "yes")
meson configure _build-clang64 | grep -i relocatable

# (b) Se estiver "no", reconfigure para "yes" (sem refazer o setup)
meson setup --reconfigure _build-clang64 -Drelocatable-bundle=yes

# (c) Recompile e reinstale. É um rebuild parcial: só o que mudou
#     é recompilado, bem mais rápido que o primeiro build.
ninja -C _build-clang64
ninja -C _build-clang64 install

# (d) Junte as DLLs de runtime na árvore instalada.
#     Rode na pasta do repositório (onde está instalador/empacotar-dlls.sh):
bash instalador/empacotar-dlls.sh
# O script passa o ldd em todo .exe/.dll da árvore, copia as DLLs
# do CLANG64 para bin/, copia gdbus.exe/gspawn-helper.exe, schemas
# do GLib, loaders do gdk-pixbuf, ícones Adwaita/hicolor, typelibs
# e módulos GIO — e testa o gimp-console SEM o MSYS2 no PATH, que
# é a prova de que o pacote funciona num PC sem o MSYS2.

# (e) Apague os .pdb (símbolos de debug; o GIMP tenta executá-los
#     como plug-ins, "Exec format error")
find /d/projetoplugingimp/gimp-3.2-build/_install -name '*.pdb' -delete

# (f) Gere o instalador (na pasta instalador/, no cmd ou dois cliques)
empacotar.bat
```

Depois disso, desinstale o GIMP da instalação anterior (a que não
abria) e instale o novo `Setup.exe`. Teste numa máquina (ou VM)
limpa, sem o MSYS2: o GIMP tem que abrir e a ferramenta Selection
Brush tem que estar no grupo Retângulo/Elipse. O fluxo de
desenvolvimento (`-Drelocatable-bundle=no`, rodando o GIMP pelo
terminal CLANG64) continua válido para testar na sua máquina —
só não serve para distribuir.

## Como testar a ferramenta integrada

1. Abra a foto do gato (ou a da astronauta do print).
2. Escolha o Pincel de Seleção na caixa de ferramentas (ele nasce
   no grupo Retângulo/Elipse se o perfil for novo — o `toolrc`
   foi atualizado; em perfil antigo, arraste-o para o grupo no
   editor da caixa de ferramentas). Também está em
   Ferramentas > Selection Tools > Selection Brush.
3. Nas opções, deixe Modo = **Adicionar** e Raio = 20.
4. Dê zoom no canvas (ex.: 400%–1000%) e contorne a íris.
   A borda "marching ants" aparece sozinha, sem código extra.
5. Troque o Modo para **Subtrair** e apague o excesso na pálpebra.
6. Com a seleção ativa, pinte de vermelho dentro dela com o
   Pincel normal (ou o Balde de Tinta) e veja a cor ficar só
   dentro do olho. (O procedimento de coração foi removido
   do plugin v2 na v3, a pedido do Fabricio.)
7. `Ctrl+Z` desfaz um traço inteiro; `Ctrl+Shift+A` limpa a seleção.

## Se não quiser recompilar agora (plano B imediato)

- Use o `selecao-avancada-v2.c` (plugin-janela corrigido):
  `gimptool-3.2 --install selecao-avancada-v2.c`
- Ou use o recurso nativo do GIMP que já faz quase isso:
  **Select → Toggle Quick Mask (Shift+Q)** e pinte a seleção
  com o Pincel normal, em preto (adiciona) e branco (subtrai).
  Aperte Shift+Q de novo para voltar a ver a seleção.

## Riscos e coisas a conferir no build

- Versão: use a tag do source tree **igual** à do seu GIMP
  instalado (`GIMP_3_2_8`). Os 4 arquivos da Parte B foram
  verificados estaticamente contra essa tag em 2026-12-07
  (assinaturas, registro, opções, meson): os `TODO`s de conferência
  foram resolvidos e removidos. O que só o build real prova:
  - que o `gimp_channel_combine_mask()` aceita o canal salvo
    **fora da imagem** (cópia sem `add_channel`) no caminho de
    Interseção — se der erro, a correção é adicionar o canal
    temporário à imagem (como faz o invoker de `gimp-selection-save`)
    e removê-lo no fim do traço;
  - que nenhum outro símbolo mudou entre a tag e os headers do
    MSYS2 instalados aí.
- O build completo do GIMP baixa/compila muita coisa; a primeira
  compilação pode passar de 1 hora e de 5 GB de disco.
- Nada disto foi compilado aqui: nesta máquina não há SDK nem
  source tree do GIMP. Os arquivos foram revisados contra o fonte
  real da 3.2.8 (parênteses/chaves balanceados, APIs conferidas
  em `gimpselectiontool.h`, `gimpselectionoptions.h`,
  `gimprectangleselecttool.c` e `gimpregionselectoptions.c`), mas a
  compilação real é o teste que falta — faça-a na sua máquina e
  me mande o primeiro erro, que eu corrijo.
