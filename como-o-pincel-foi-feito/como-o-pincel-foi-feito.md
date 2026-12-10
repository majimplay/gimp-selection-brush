# Como o Pincel de Seleção foi feito

Guia completo para recriar o trabalho do zero, num PC limpo, depois de
apagar tudo. Foi escrito em 2026-12-10, a partir do trabalho real feito
entre 2026-12-06 e 2026-12-10 por Fabricio (Bragança Paulista, Brasil),
com ajuda de Muse (assistente de IA da Meta) e de outra IA, que escreveu
a primeira versão funcional do plugin-janela.

**Resultado final:** Pincel de Seleção para GIMP 3.2.8 — um pincel que
pinta a **máscara de seleção** do GIMP, com o Modo nativo do GIMP
(Substituir / Adicionar / Subtrair / Interseção), raio de 1 a 200 px,
círculo do pincel no canvas e um traço = um `Ctrl+Z`.

**Prova de que funciona:** repo público
https://github.com/majimplay/gimp-selection-brush — release v1.0,
tag `v1.0`, commit `763ad55`, publicada 10/12/2026 às 03:20.
Instalador `GIMP-3.2-Selection-Brush-Setup.exe`, 83 MB,
SHA-256 `1a9ba0958351341d62327cdb65037e0c52dee4f3d84ebc0c221efb697fc96f86`.
CI run #8 (10m59s, Success) compilou o GIMP do fonte e anexou o
instalador na release.

**Antes de apagar o PC:** copie esta pasta inteira para um pen drive,
HD externo ou nuvem, e confirme que o repo no GitHub está no ar.
Esta pasta é o backup offline do trabalho. O GIMP compilado, o
MSYS2 e a pasta `D:\projetoplugingimp\` **não** precisam ser salvos:
tudo aqui é recriável a partir desta pasta + downloads oficiais.

---

## O que tem nesta pasta

```
como-o-pincel-foi-feito.md   <- este arquivo
01-prototipo-python/
  prototipoplugin.py          <- o protótipo em Python (Tkinter) que começou tudo
                                (nome original: prototipoplugin_-_Copia.py)
02-plugin-janela/
  selecao-avancada.c          <- Parte A, primeira versão (Muse, GIMP 3.2.6)
  selecao-avancada-v2.c       <- plugin-janela FINAL (v3 no conteúdo, apesar do
                                nome v2) — é este que compila e funciona
  selecao-avancada-gimp-3.2.8-com-zoom-pontilhado.c
                              <- versão original da outra IA, com zoom e pontilhado
  instalar-plugin.bat         <- compila e instala o plugin-janela com gimptool
  compilar-v2-clang64.sh      <- mesmo build, em shell, no terminal CLANG64
  meson.build                 <- build alternativo da Parte A com Meson
  README-plugin-janela.md     <- detalhes do plugin-janela
03-integracao-total/
  gimpselectionbrushtool.c / .h
  gimpselectionbrushtool-options.c / .h
                              <- a ferramenta DENTRO do GIMP, versão final v4
  aplicar-registro.py         <- copia os 4 arquivos para app/tools/ e aplica
                                o registro (meson.build, gimp-tools.c, toolrc)
  registro-tools.txt          <- os trechos exatos do registro
  INTEGRACAO_TOTAL.md         <- passo a passo completo da integração (versão
                                do GitHub, já com a parte de distribuição)
04-instalador/
  instalador-gimp.iss         <- script do Inno Setup (6 ou 7)
  empacotar.bat               <- gera o Setup.exe (CRLF, sem blocos com parênteses)
  empacotar-dlls.sh           <- junta as DLLs de runtime na árvore instalada
  README-instalador.md        <- detalhes do instalador
05-github-ci/
  build-windows.yml           <- workflow da CI (versão final, com babl+gegl,
                                Inno idempotente e sem o ISCC /?)
  README-do-repo.md           <- README do repo, com status v1.0
  LICENSE                     <- MIT
  .gitignore                  <- ignora fonte do GIMP, build, .pdb, .exe, etc.
docs/
  prompt-para-outra-ia.txt    <- prompt em texto para outra IA reproduzir o trabalho
```

### A confusão dos nomes, resolvida

- `selecao-avancada.c` = Parte A, primeira versão. É um plugin libgimp
  legítimo, mas **não** é a versão final da janela.
- `selecao-avancada-v2.c` = o plugin-janela **final**. O nome do arquivo
  ficou "v2", mas o conteúdo é a v3: sem o coração vermelho, com
  pontilhado animado, zoom até 1000%, `gimp_ui_init` com 1 argumento.
  **Use este arquivo.**
- `selecao-avancada-gimp-3.2.8-com-zoom-pontilhado.c` = a versão original
  da outra IA, antes da revisão. Está aqui só para referência/história.
  Não compile este arquivo como final.

---

## A história, em ordem (para entender por que cada parte existe)

### 1. O protótipo em Python (2026-12-06)

Tudo começou com um editor de imagens em Python/Tkinter
(`01-prototipo-python/prototipoplugin.py`). Ele abria uma foto,
tinha ferramentas de seleção e um pincel, e serviu para testar a
ideia na prática, sem compilar nada.

O teste decisivo foi o **olho do gato**: a Varinha Mágica, clicando
na íris verde, selecionou só **4.305 px de um olho de ~16.493 px**.
Faltaram a pupila preta e o brilho branco, porque são três cores
distantes demais para seleção por cor. O pincel de seleção, pintando
a máscara onde o mouse passa, contornou o olho inteiro. Um excesso
na pálpebra foi corrigido no modo Subtrair. Depois, pintar de
vermelho dentro da seleção (um coração, no teste) só pintou dentro
do olho.

Dois detalhes do protótipo que importam para a recriação:

- O editor redimensionava a imagem aberta para 900x620, perdendo
  resolução e proporção (a foto original era 1536x864). Existe uma
  correção de tamanho nativo testada numa cópia separada, mas ela
  **não** foi aplicada ao arquivo original. Se for recriar o
  protótipo, saiba disso: abra a imagem no tamanho nativo.
- Na primeira vez que o protótipo foi testado fora da máquina
  original, ele travou na abertura por falta de 6 métodos
  (`_apply_theme`, `toggle_dark_mode`, `change_selection_opacity`,
  `reset_settings`, `show_about`, `ask_grok`) e por usar a cor
  `"SystemButtonFace"`, que só existe no Windows. Os métodos foram
  adicionados e a cor trocada por `"#f0f0f0"`. Se o protótipo não
  abrir, é por aí que se começa a procurar.

### 2. A correção importante: não existe botão global de Modo

A primeira ideia era criar um botão global Adicionar/Subtrair.
**Está errada, e foi corrigida em 2026-12-07:** o GIMP já tem, em
cada ferramenta de seleção, o botão **Modo** (Substituir /
Adicionar / Subtrair / Interseção). O pincel usa esse Modo nativo.
Na ferramenta integrada, lendo `options->operation`; no
plugin-janela, com um seletor de Modo na janela que vale só para
ela. Não invente um toggle global.

### 3. O plugin-janela (2026-12-07)

A outra IA escreveu a primeira versão funcional do plugin-janela
em C, e o Muse revisou e corrigiu. O plugin abre uma janela
auxiliar com prévia da imagem, e o pincel desenha a máscara de
seleção por chamadas PDB. Ele **não** é uma ferramenta do canvas:
um plugin libgimp não herda de `GimpSelectionTool`, não registra
ferramenta na caixa de ferramentas e não recebe o mouse do canvas.

Correções aplicadas na revisão (todas já estão no
`selecao-avancada-v2.c` final):

- Substituir e Interseção **por traço**, não por pincelada: antes,
  cada dab fazia REPLACE/INTERSECT sozinho — em Substituir, só a
  última pincelada ficava; em Interseção, o traço encolhia a cada
  dab. Agora Substituir limpa a seleção no início do traço e soma
  os dabs; Interseção salva a seleção no início do traço e, a cada
  dab, soma o dab e faz INTERSECT com a seleção salva.
- `gimp_ui_init()` no GIMP 3.2 recebe **UM** argumento só
  (`prog_name`), conforme o header instalado
  (`libgimp/gimpui.h:61`). A versão original com 1 argumento estava
  certa; uma "correção" para 2 argumentos estava errada e foi
  desfeita. Se o build falhar em `gimp_ui_init`, confira o header
  instalado antes de "corrigir" qualquer coisa.
- Zoom até 1000% (antes, 400%).
- Procedimentos com `image_types "*"` e sensibilidade DRAWABLE.
- Undo group da sessão inteira do diálogo (um `Ctrl+Z` desfaz tudo).
- `selecao_run` respeita `run_mode` (não abre diálogo em batch).
- **v3, a pedido do Fabricio:** removido o procedimento "Pintar
  coração vermelho na seleção" (`plug-in-selecao-coracao`) e o
  contorno pontilhado passou a ser **animado** ("marching ants"):
  um timer de 120 ms avança a fase do pontilhado e redesenha a
  prévia. Confirmação do Fabricio: "agora sim ta perfeito".

### 4. A integração total (2026-12-07)

O plugin-janela não basta para ter a ferramenta no canvas. Uma
ferramenta nova do GIMP só existe dentro do código-fonte do GIMP,
em `app/tools/`, porque `GimpSelectionTool` vive lá
(`app/tools/gimpselectiontool.c`). Por isso existe a Parte B:
`gimpselectionbrushtool.c/h` + `gimpselectionbrushtool-options.c/h`.

O Muse verificou esses arquivos contra o fonte real do GIMP 3.2.8
(tag `GIMP_3_2_8`) e corrigiu 10 erros reais (assinaturas de
`start/end_change`, `gimp_image_select_ellipse` não existe no
núcleo, constante de cursor errada, propriedade de raio sem
`set/get_property`, assinatura de registro errada, etc.). O arquivo
de registro é `app/tools/gimp-tools.c`, **não** `tools.c`. O ambiente
oficial de build no Windows é **MSYS2 CLANG64, não UCRT64**.

Resultado: Selection Brush dentro do GIMP, no grupo
Retângulo/Elipse, com Modo nativo, antialiasing, feather e raio do
pincel. Testado no olho da astronauta a 1000% de zoom, pintando em
Adicionar e corrigindo em Subtrair. O círculo de prévia do pincel
não aparecia no início; foi implementado na v4 com
`GimpDrawTool::draw` + `gimp_draw_tool_add_arc` no raio real,
ligado/desligado em `oper_update` como o Paint Tool, com
`pause()`/`resume()` equilibrados. Confirmação: "perfeito funciono!!!"

Risco que ficou registrado e nunca foi um problema na prática:
`gimp_channel_combine_mask` com um canal fora da imagem no caminho
de Interseção — só o build real prova, e o build real passou.

### 5. O instalador e a distribuição (2026-12-09)

O primeiro instalador compilou com sucesso (Inno Setup 7.1.1, exit
code 0), mas o GIMP instalado não abria: faltavam as DLLs de
runtime do MSYS2 (`libglib-2.0-0.dll`, `libgobject`, `libintl`,
`libgio`...). Duas causas, as duas corrigidas no fluxo desta pasta:

1. O `ninja install` não copia as DLLs de runtime — elas ficam em
   `C:\msys64\clang64\bin`, e o GIMP só abria antes porque o
   terminal CLANG64 põe essa pasta no PATH. Não adianta copiar uma
   DLL só: faltam dezenas. A solução é `04-instalador/empacotar-dlls.sh`.
2. O build usava `-Drelocatable-bundle=no` (modo desenvolvimento:
   caminhos dos dados gravados apontando para o prefixo do build).
   Para distribuir, tem que ser `-Drelocatable-bundle=yes`.

Depois disso vieram, em ordem: `babl_fatal: babl_format("CIE Lab
float"): not found` (as extensões BABL `lib/babl-0.1` e as operações
GEGL `lib/gegl-0.4` ficam no MSYS2 e o `ldd` não as pega, porque
são carregadas por `dlopen` — o script passou a copiá-las inteiras,
mais `share/babl-0.1` e `share/gegl-0.4`); "GEGL operation missing!
`gegl:seamless-clone`" (o primeiro passe de `ldd` rodou antes de
copiar BABL/GEGL, então as DLLs que essas operações precisam não
estavam em `bin/` — o script ganhou um segundo passe de `ldd` só
sobre os módulos `dlopen`); e o `loaders.cache` com caminhos
absolutos `D:/projetoplugingimp/.../_install` (o GIMP instalado
fechava quando a pasta `_install` era renomeada — a correção é
reescrever o cache para caminhos relativos com `sed`, **não**
apagar o cache: sem ele o gdk-pixbuf falha com "Cannot open pixbuf
loader module file" e nenhum loader carrega).

Prova final da distribuição: com o cache relativo, o GIMP instalado
abriu com `_install` renomeado para `_install.bak`. O instalador
novo foi testado: "testado ta tudo ok".

### 6. GitHub e CI (2026-12-09/10)

Repo criado, pacote enviado, CI do GitHub Actions configurada.
As runs #1 e #2 falharam no meson (`Dependency "babl-0.1" not
found`, `meson.build:444:20`) porque a lista de pacotes não tinha
`babl` nem `gegl`. As runs #3 a #5 já passaram do meson e do ninja,
mas falharam no passo "Instalar o Inno Setup": o Chocolatey retorna
exit code 1 quando o Inno 6.7.1 já está pré-instalado na imagem
`windows-latest` ("already installed", "Chocolatey installed 0/1
packages"). A run #6 falhou no mesmo passo por outro motivo: o
comando de teste `ISCC.exe /?` mostra a ajuda e sai com código 1.
Correção final (já no `build-windows.yml` desta pasta): o passo só
instala pelo choco se o `ISCC.exe` não existir, e o `/?` foi
removido — o passo só confere se o `ISCC.exe` existe.

Run #7 (10/12/2026, 11m5s) foi a primeira com sucesso end-to-end.
Run #8 (10m59s) publicou a release v1.0. A tag `v1.0` foi criada
pela interface web do GitHub, porque o `git push` com senha não
funciona mais: o GitHub não aceita autenticação por senha em
operações Git ("Password authentication is not supported for Git
operations") — use a interface web ou um token (PAT).

---

## Recriação passo a passo, do zero

Use os caminhos originais quando puder (`D:\projetoplugingimp\`),
porque vários scripts esperam esses caminhos. Se usar outra pasta,
troque os caminhos em todos os comandos — e lembre que o
`empacotar-dlls.sh` espera a árvore em
`/d/projetoplugingimp/gimp-3.2-build/_install`.

### Pré-requisitos

- Windows 10/11 64 bits, com pelo menos 10 GB livres (o clone do
  GIMP tem ~1 GB, o build completo passa de 10 GB).
- Internet.
- Conta no GitHub (só para publicar; para só recriar localmente,
  não precisa).

### Passo 0 — Instalar as ferramentas base

1. **Git:** baixe em https://git-scm.com/download/win e instale
   com as opções padrão. Confirme no terminal:
   `git --version`.
2. **GIMP 3.2.8 oficial:** baixe em https://www.gimp.org/downloads/
   e instale. Anote onde instalou (o caminho com espaço, tipo
   `D:\projetoplugingimp\GIMP 3`, pode quebrar o `pkg-config` —
   prefira um caminho sem espaço, ou use aspas nos dois lados do
   caminho sempre).
3. **Inno Setup 6 ou 7:** baixe em https://jrsoftware.org/isdl.php
   e instale. O `empacotar.bat` procura o `ISCC.exe` sozinho,
   inclusive na instalação por usuário
   (`%LOCALAPPDATA%\Programs\Inno Setup 7\`).
4. **Python 3** (só para o protótipo): baixe em
   https://www.python.org/downloads/ e marque "Add Python to PATH"
   na instalação. Confirme: `python --version`.
5. **MSYS2:** baixe em https://www.msys2.org/ e instale em
   `C:\msys64` (padrão). **Não instale em pasta com espaço.**

### Passo 1 — Instalar o MSYS2 CLANG64 e o GIMP nele

Abra o terminal **MSYS2 CLANG64** (no Menu Iniciar, "MSYS2 CLANG64"
— não use o UCRT64 nem o MINGW64) e rode, um de cada vez:

```bash
pacman -Syu
```

Se ele pedir para fechar o terminal no meio da atualização, feche,
abra o CLANG64 de novo e rode `pacman -Syu` mais uma vez, até não
haver mais nada para atualizar.

Depois, instale o toolchain e o pacote do GIMP (é ele que traz o
`gimptool-3.2` que funciona — o `gimptool` que vem dentro da pasta
`bin` do GIMP **não** encontra o `pkg-config`):

```bash
pacman -S mingw-w64-clang-x86_64-toolchain mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-pkg-config mingw-w64-clang-x86_64-gimp
```

Confirme:

```bash
which gimptool-3.2
gimptool-3.2 --version
clang --version
pkg-config --version
```

Se aparecer `gimptool-3.2: command not found`, o pacote
`mingw-w64-clang-x86_64-gimp` não foi instalado. Foi exatamente o
primeiro erro do trabalho original: o `pacman` ofereceu 175 pacotes
(272 MB de download, 1,8 GB instalados), incluindo o `gimp 3.2.8-1`.
Aceite com `Y`.

### Passo 2 — Rodar o protótipo em Python (a origem)

```bash
cd "D:\projetoplugingimp"
python 01-prototipo-python/prototipoplugin.py
```

Abra uma foto (a do gato, se tiver uma) e teste:

1. Varinha Mágica na íris verde: ela seleciona só parte do olho.
2. Pincel de seleção contornando o olho: ele seleciona o olho todo.
3. Subtrair para apagar o excesso na pálpebra.

Se o protótipo não abrir, confira os 6 métodos do passo 1 da
história e a cor `"#f0f0f0"` (não `"SystemButtonFace"`). Se a imagem
abrir redimensionada para 900x620, é o bug de tamanho conhecido:
abra no tamanho nativo.

**Checkpoint:** você entendeu o problema que o pincel resolve.
Sem isso, o resto é só compilar código sem saber por quê.

### Passo 3 — Compilar e instalar o plugin-janela

No terminal **CLANG64**, na pasta `02-plugin-janela/`:

```bash
gimptool-3.2 --build selecao-avancada-v2.c
gimptool-3.2 --install selecao-avancada-v2.c
```

Ou, no Windows, dê dois cliques em `instalar-plugin.bat` (ele
verifica `gimptool-3.2`, `clang` e `pkg-config`, compila e instala,
e diz o que falta em vez de falhar em silêncio). O `.bat` precisa
rodar na mesma pasta que o `.c`.

Feche o GIMP e abra de novo. O pincel está em
**Ferramentas → Selection Tools → Pincel de seleção (janela auxiliar)**.

Teste: abra a foto do gato, escolha o pincel, Modo **Adicionar**,
Raio 20, zoom 400%–1000%, contorne a íris. O contorno pontilhado
deve estar **animado** (marching ants). Troque para **Subtrair** e
apague o excesso. Com a seleção ativa, pinte de vermelho dentro
dela com o Pincel normal: a cor fica só dentro do olho.

**Se falhar em `gimp_ui_init`:** no GIMP 3.2 ele recebe **1**
argumento. Não "corrija" para 2. Confira o header instalado:
`libgimp/gimpui.h`, linha 61.

**Checkpoint:** plugin-janela funcionando, com pontilhado animado.
É a versão que o Fabricio confirmou com "agora sim ta perfeito".

### Passo 4 — Integração total: compilar o GIMP com a ferramenta dentro

Este é o passo longo. Reserve 1 a 3 horas para o primeiro build.

#### 4.1 Instalar as dependências de build do GIMP

No terminal **CLANG64**, instale a lista exata de
`build/windows/all-deps-uni.txt` da tag `GIMP_3_2_8`. A lista
completa está no `05-github-ci/build-windows.yml`, no passo
"Instalar MSYS2 CLANG64 + dependências do GIMP" — são os pacotes
`mingw-w64-clang-x86_64-*` (meson, toolchain, vala, gtk3, gegl,
**babl**, cairo, etc.). Não pule o `babl` e o `gegl`: a CI falhou
duas vezes por falta deles. O comando base é:

```bash
pacman -S git mingw-w64-clang-x86_64-meson mingw-w64-clang-x86_64-toolchain mingw-w64-clang-x86_64-vala mingw-w64-clang-x86_64-babl mingw-w64-clang-x86_64-gegl
```

...e o restante da lista do workflow. Se o `meson setup` reclamar
de uma dependência que falta, instale o pacote
`mingw-w64-clang-x86_64-<nome>` correspondente e rode o `meson`
de novo.

#### 4.2 Clonar o fonte do GIMP 3.2.8

```bash
cd /d/projetoplugingimp
git clone --depth 1 --branch GIMP_3_2_8 https://gitlab.gnome.org/GNOME/gimp.git gimp-3.2-fonte
cd gimp-3.2-fonte
git submodule update --init
```

#### 4.3 Registrar a ferramenta no fonte

Copie os 4 arquivos da ferramenta para `app/tools/` e aplique o
registro com o script desta pasta:

```bash
python 03-integracao-total/aplicar-registro.py /d/projetoplugingimp/gimp-3.2-fonte
```

Ele copia `gimpselectionbrushtool.c/h` e
`gimpselectionbrushtool-options.c/h` e edita `meson.build`,
`app/tools/gimp-tools.c` e `etc/toolrc`. Os trechos exatos estão em
`03-integracao-total/registro-tools.txt`.

**Armadilha:** depois de corrigir um arquivo da ferramenta, confira
com `grep` se a correção está mesmo dentro de
`gimp-3.2-fonte/app/tools/` antes de recompilar. No trabalho
original, a correção do `help_id` pareceu não funcionar porque o
arquivo corrigido tinha sido baixado para a pasta do projeto, mas
**não** copiado para o fonte — o `ninja` recompilou o arquivo velho.

#### 4.4 Configurar e compilar

```bash
cd /d/projetoplugingimp/gimp-3.2-fonte
meson setup _build-clang64 --prefix="/d/projetoplugingimp/gimp-3.2-build/_install" -Drelocatable-bundle=yes -Dpkgconfig.relocatable=true -Denable-default-bin=enabled
ninja -C _build-clang64
ninja -C _build-clang64 install
```

Detalhes:

- O `meson setup` deve terminar com 1176 targets e todas as
  dependências obrigatórias encontradas (só opcionais como
  xcursor/alsa/gjs/pandoc podem faltar).
- Se o `ninja` falhar com `cannot open file
  '../libgimp/gimpcontext_pdb.h': Permission denied`, é uma corrida
  de trava de arquivo do Windows com a geração de headers do
  pdbgen, **não** é erro do pincel. Rode o `ninja` de novo (ele
  continua de onde parou); se repetir, use `ninja -C _build-clang64 -j1`.
- O build completo deve terminar `2751/2751`, sem erros (só avisos
  inofensivos de variável não usada no código do próprio GIMP).
- **Use `-Drelocatable-bundle=yes` desde o início.** Com `no`, o
  build serve para testar na sua máquina, mas o instalador feito
  dele não abre em outro PC. Foi o erro da primeira tentativa.
- Apague os `*.pdb` da árvore instalada depois de cada install:
  o script de instalação do GIMP copia os símbolos de debug para
  junto de cada plug-in, e o GIMP tenta executá-los como plug-ins
  ("Exec format error"):

```bash
find /d/projetoplugingimp/gimp-3.2-build/_install -name '*.pdb' -delete
```

#### 4.5 Testar a ferramenta integrada

```bash
/d/projetoplugingimp/gimp-3.2-build/_install/bin/gimp-3.2.exe
```

A ferramenta está no grupo Retângulo/Elipse da caixa de
ferramentas, com Modo nativo, antialiasing, feather e raio do
pincel. Teste no olho da astronauta a 1000% de zoom: pinte em
**Adicionar**, corrija em **Subtrair**. O círculo do pincel deve
aparecer no canvas, no raio real.

O aviso `missing tools in toolrc file` no terminal é benigno: o
GIMP rejeita um `toolrc` de usuário sem a ferramenta registrada e
usa o padrão do sistema; some sozinho quando o GIMP reescrever o
`toolrc` ao fechar.

Se o GIMP abrir mas a ferramenta não aparecer, e o terminal mostrar
`gimp_tool_info_new: assertion 'help_id != NULL' failed`, a causa é
o registro passar `NULL` como `help_data` — o arquivo final desta
pasta já passa `"gimp-tool-selection-brush"`. Confira com:

```bash
grep "gimp-tool-selection-brush" /d/projetoplugingimp/gimp-3.2-fonte/app/tools/gimpselectionbrushtool.c
```

**Checkpoint:** Selection Brush dentro do GIMP, testado no olho a
1000% de zoom, com círculo do pincel.

### Passo 5 — Distribuição: DLLs, cache e teste de verdade

```bash
bash 04-instalador/empacotar-dlls.sh
```

O script faz, em ordem: `ldd` das DLLs de runtime para `bin/`,
helpers do GLib, schemas (incluindo `*.enums.xml`), loaders do
gdk-pixbuf com cache **relativo**, ícones Adwaita/hicolor,
typelibs, módulos GIO, cópia das pastas BABL/GEGL
(`lib/babl-0.1`, `lib/gegl-0.4`, `share/babl-0.1`,
`share/gegl-0.4`), segundo passe de `ldd` só sobre os módulos
`dlopen`, e teste com `gimp-console` sem o MSYS2 no PATH.

Depois, apague os `.pdb` de novo (o passo 4.4) e confira o cache:

```bash
INSTALL=/d/projetoplugingimp/gimp-3.2-build/_install
grep _install "$INSTALL/lib/gdk-pixbuf-2.0/2.10.0/loaders.cache" || echo "sem caminho absoluto"
```

Tem que imprimir `sem caminho absoluto`. Se ainda houver
`_install` no cache, o `empacotar-dlls.sh` reescreve com `sed`
(`s|"[^"]*_install/|"|g`); rode o script de novo.

**Teste de verdade, o mais importante:** feche tudo, dê dois
cliques em `_install/bin/gimp-3.2.exe` **fora** do terminal CLANG64
(sem o MSYS2 no PATH). Tem que abrir. Depois, renomeie `_install`
para `_install.bak` e abra o GIMP **instalado** (passo 6): ele tem
que abrir também. Se fechar na splash, o cache ainda tem caminho
absoluto, ou o `pluginrc` do seu perfil
(`%APPDATA%\GIMP\3.2\pluginrc`) tem caminhos absolutos dos plug-ins
— esse segundo só existe na sua máquina, não no PC de quem instalar.

**Não** teste sem o `loaders.cache`: sem ele o gdk-pixbuf falha e
nenhum loader carrega.

### Passo 6 — Gerar o instalador

```bash
cd /d/projetoplugingimp/instalador
empacotar.bat
```

O `.bat` precisa estar na mesma pasta que o
`instalador-gimp.iss`, e precisa estar com quebras de linha **CRLF**
(Unix LF faz o `cmd.exe` fechar a janela preta na hora). Ele
confere a árvore e o cache, procura o `ISCC.exe` (Inno 7 antes do
6, incluindo a instalação por usuário e o registro HKCU) e compila.
A saída é
`instalador\Output\GIMP-3.2-Selection-Brush-Setup.exe`.

Dois avisos do Inno 7 são inofensivos e já estão corrigidos no
`.iss` desta pasta: `x64` deprecated (use `x64compatible`) e a
constante `pf` renomeada (use `commonpf`).

Desinstale a versão antiga, instale o novo Setup.exe, abra o GIMP
instalado e teste o pincel. Depois renomeie `_install` para
`_install.bak`, abra o instalado de novo, e renomeie de volta para
`_install` antes de rodar o `empacotar.bat` outra vez (ele procura
a árvore em `D:\projetoplugingimp\gimp-3.2-build\_install`).

### Passo 7 — GitHub e CI (opcional, mas é o que publica o projeto)

1. Crie o repo em https://github.com/new — nome sugerido
   `gimp-selection-brush`, público, **sem** inicializar README,
   licença ou `.gitignore`.
2. Suba o conteúdo desta pasta (a estrutura do repo está em
   `05-github-ci/README-do-repo.md`).
3. Cada push para `main` dispara a CI (`build-windows.yml`): ela
   instala o MSYS2, clona o GIMP 3.2.8, registra a ferramenta,
   compila, empacota as DLLs, testa, apaga os `.pdb`, compila o
   instalador e publica o artefato. Dura ~11 minutos.
4. Para a release: crie a release pela interface web do GitHub
   (Releases → Draft a new release), tag `v1.0`, título
   `v1.0 - GIMP 3.2 Selection Brush`. Isso cria a tag e dispara a
   CI, que anexa o Setup.exe na release sozinha.
   **Não** use `git push` com senha: o GitHub não aceita mais
   senha em operações Git. Se for usar o terminal, use um token
   (PAT) no lugar da senha.

---

## Tabela de armadilhas (tudo que já quebrou, para não quebrar de novo)

| Sintoma | Causa | Correção |
|---|---|---|
| `gimptool-3.2: command not found` | Falta o pacote `mingw-w64-clang-x86_64-gimp` no MSYS2 | `pacman -S mingw-w64-clang-x86_64-gimp` |
| `gimp_ui_init: too many arguments` | "Correção" errada para 2 args | No GIMP 3.2 é **1** argumento (`libgimp/gimpui.h:61`) |
| `.bat` pisca e fecha | Arquivo salvo com LF (Unix) | Converter para CRLF |
| `") não foi esperado neste momento"` no `.bat` | `%ProgramFiles(x86)%` dentro de bloco `if (...)` — o `)` de `(x86)` quebra o parser do `cmd` | O `empacotar.bat` desta pasta não usa blocos `if (...)`, usa `goto`, e não tem `(x86)` literal no código |
| `ISCC.exe não encontrado` no `.bat` | Inno 7 instalado por usuário, fora do PATH e fora do HKLM | O `.bat` procura `%LOCALAPPDATA%\Programs\Inno Setup 7\` e o registro HKCU |
| Build `ninja` falha em `gimpcontext_pdb.h: Permission denied` | Corrida de trava de arquivo do Windows com o pdbgen | Rodar o `ninja` de novo; se repetir, `-j1` |
| Ferramenta não aparece + `help_id != NULL` | Registro passou `NULL` como `help_data` | Passar `"gimp-tool-selection-brush"` (já está no arquivo final) |
| Correção "não funciona" após rebuild | Arquivo corrigido não foi copiado para `gimp-3.2-fonte/app/tools/` | `grep` no fonte antes de recompilar |
| `*.pdb / Exec format error` no GIMP | O install do GIMP copia `.pdb` junto dos plug-ins | Apagar `*.pdb` da árvore instalada após cada install |
| GIMP instalado falha `libglib-2.0-0.dll` etc. | Faltam as DLLs de runtime do MSYS2; build com `relocatable-bundle=no` | `relocatable-bundle=yes` + `empacotar-dlls.sh` |
| GIMP abre pelo CLANG64 mas não por duplo clique | Mesmo motivo acima, ou BABL/GEGL não copiados | `empacotar-dlls.sh` (passos 8 e 9) |
| `babl_fatal: babl_format("CIE Lab float"): not found` | Extensões BABL e operações GEGL ficaram no MSYS2; `ldd` não pega `dlopen` | Copiar `lib/babl-0.1`, `lib/gegl-0.4`, `share/babl-0.1`, `share/gegl-0.4` |
| `GEGL operation missing! gegl:seamless-clone` | Primeiro `ldd` rodou antes de copiar BABL/GEGL | Segundo passe de `ldd` só sobre os módulos `dlopen` |
| GIMP instalado fecha na splash ao renomear `_install` | `loaders.cache` com caminhos absolutos | Reescrever o cache para relativo com `sed`; **não** apagar o cache |
| `empacotar.bat` falha com `_install` renomeado | Ele procura a árvore em `...\_install` | Renomear de volta para `_install` antes de rodar o `.bat` |
| CI falha no meson: `babl-0.1 not found` | Lista de pacotes sem `babl` e `gegl` | Adicionar `mingw-w64-clang-x86_64-babl` e `...-gegl` |
| CI falha em "Instalar o Inno Setup" | Chocolatey dá exit 1 com Inno já instalado | Só instalar pelo choco se o `ISCC.exe` não existir |
| CI falha no mesmo passo, com a ajuda do ISCC no log | `ISCC.exe /?` sai com código 1 | Remover o `/?`; só conferir se o `ISCC.exe` existe |
| `git push` pede senha e falha | GitHub não aceita mais senha em Git | Criar tag/release pela interface web, ou usar token (PAT) |
| Aviso `missing tools in toolrc file` | `toolrc` do perfil é anterior à ferramenta | Benigno; some quando o GIMP reescrever o `toolrc` |

---

## Checklist final (antes de apagar o PC)

- [ ] Esta pasta copiada para pen drive / HD externo / nuvem.
- [ ] Repo no GitHub no ar: https://github.com/majimplay/gimp-selection-brush
- [ ] Release v1.0 com o Setup.exe anexado (83 MB).
- [ ] Arquivo final do plugin-janela é o `selecao-avancada-v2.c` (v3 no conteúdo).
- [ ] Arquivos da integração total são os 4 de `03-integracao-total/`.
- [ ] `empacotar-dlls.sh` e `empacotar.bat` são as versões finais (cache relativo, segundo `ldd`, busca do ISCC por usuário).
- [ ] `build-windows.yml` é a versão final (babl+gegl, Inno idempotente, sem `ISCC /?`).

Depois de apagar e reinstalar o Windows, a ordem é: Passo 0 →
Passo 1 → Passo 2 → Passo 3 → Passo 4 → Passo 5 → Passo 6 → Passo 7.
