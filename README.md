![Demonstração do projeto](assets/selectlabio1.gif)

![Demonstração do projeto](assets/selectlabio2.gif)
# Pincel de Seleção — GIMP 3.2.8

Um pincel que pinta a **máscara de seleção** do GIMP, com o **Modo nativo**
do GIMP (Substituir / Adicionar / Subtrair / Interseção). Nasceu da
necessidade de contornar o olho de um gato — coisa que a Varinha Mágica
não consegue, porque a íris é verde, a pupila é preta e o brilho é
branco, três cores distantes demais para uma seleção por cor.

> **Status (2026-12-13): v1.0.1 validada em VM limpa.** A ferramenta
> integrada foi compilada do código-fonte (tag `GIMP_3_2_8`, MSYS2
> CLANG64, build `2751/2751` sem erros) e testada no canvas — inclusive
> no olho da astronauta a 1000% de zoom. O instalador Windows está na
> [release v1.0.1](https://github.com/majimplay/gimp-selection-brush/releases/tag/v1.0.1)
> (`GIMP-3.2-Selection-Brush-Setup.exe`), para **Windows 10 1903+ ou
> Windows 11, 64 bits**. A v1.0.1 corrige as duas telas de erro do
> plug-in PostScript na primeira abertura (DLLs do Ghostscript que
> faltavam) e faz o instalador recusar Windows 7/8.1 com aviso claro,
> em vez de instalar e falhar ao abrir. Validado em VM Windows 10
> limpa, sem MSYS2: instala e abre sem erro, com o pincel funcionando.
> A CI compila o GIMP do fonte e publica o instalador. O fluxo de
> distribuição usa `-Drelocatable-bundle=yes` +
> `instalador/empacotar-dlls.sh` (veja abaixo).

## As duas formas de usar

| | **Plugin-janela** (`plugin-janela/`) | **GIMP integrado** (`integracao-total/` + `instalador/`) |
|---|---|---|
| O que é | Um plugin libgimp instalável, que abre o pincel numa janela auxiliar com prévia da imagem | A ferramenta **dentro** do GIMP: ícone na caixa de ferramentas, no grupo Retângulo/Elipse |
| Instala em | GIMP 3.2.8 oficial, com `gimptool-3.2` | Requer compilar o GIMP 3.2.8 do fonte, ou usar o instalador pronto (Windows) |
| Mouse | Na prévia da janela auxiliar | Direto no canvas, com o zoom e o pan do próprio GIMP |
| Borda da seleção | Pontilhado animado ("marching ants") desenhado na prévia | "Marching ants" nativa do GIMP |
| Círculo do pincel | Sim, na prévia | Sim, no canvas (v4) |
| Dificuldade | Fácil: um `.bat` | Trabalhosa: build completo do GIMP (1–3 h na primeira vez) |

**Em comum:** Modo nativo do GIMP (os 4 botões), raio de 1 a 200 px,
Substituir e Interseção tratados **por traço** (não por pincelada:
sem isso, em Substituir só a última pincelada ficaria, e em
Interseção o traço encolheria a cada dab) e um traço = um passo de
undo (`Ctrl+Z` desfaz o traço inteiro).

## Instalação rápida — plugin-janela (recomendado para começar)

Requisitos: Windows 10 1903+ ou Windows 11, 64 bits, GIMP 3.2.8 e MSYS2 com o pacote
do GIMP (`mingw-w64-clang-x86_64-gimp`, que traz o `gimptool-3.2`).

1. Baixe esta pasta `plugin-janela/` (ou o repositório inteiro).
2. Dê dois cliques em **`instalar-plugin.bat`**.
   Ele verifica `gimptool-3.2`, `clang` e `pkg-config`, compila
   (`gimptool-3.2 --build selecao-avancada-v2.c`) e instala
   (`gimptool-3.2 --install selecao-avancada-v2.c`).
   Se algo faltar, ele diz o que falta em vez de falhar em silêncio.
3. Feche o GIMP e abra de novo.
4. O pincel está em **Ferramentas → Selection Tools → Pincel de
   seleção (janela auxiliar)**.

Sem o `.bat`, no terminal MSYS2 **CLANG64**, na pasta
`plugin-janela/`:

```bash
gimptool-3.2 --build selecao-avancada-v2.c
gimptool-3.2 --install selecao-avancada-v2.c
```

Detalhes em [`plugin-janela/README.md`](plugin-janela/README.md).

## Instalação — GIMP integrado (a ferramenta dentro do GIMP)

Há dois caminhos:

- **Instalador pronto (Windows):** veja
  [`instalador/README.md`](instalador/README.md). Ele empacota um
  GIMP 3.2.8 já compilado com a ferramenta dentro, e instala em
  `C:\Program Files\GIMP 3.2 Selection Brush`. O empacotamento roda
  na máquina de quem compilou o GIMP (com o Inno Setup); o
  instalador **não** inclui o plugin-janela — o GIMP integrado já
  tem a ferramenta.
- **Compilar você mesmo:** passo a passo completo em
  [`integracao-total/INTEGRACAO_TOTAL.md`](integracao-total/INTEGRACAO_TOTAL.md)
  — dependências (`pacman`, 53 pacotes `mingw-w64-clang-x86_64-*`),
  clone do fonte (`--branch GIMP_3_2_8`), `aplicar-registro.py`
  (copia os 4 arquivos da ferramenta para `app/tools/` e aplica o
  registro em `gimp-tools.c`, `meson.build` e `toolrc`),
  `meson setup` + `ninja` + `ninja install`.

Antes de empacotar, a árvore precisa estar em **modo de
distribuição**: o build padrão é modo de desenvolvimento (com
`-Drelocatable-bundle=no`), e um instalador feito dele instala um
GIMP que não abre em outro PC — faltam as DLLs de runtime do MSYS2
(`libglib-2.0-0.dll`, `libgobject`, `libintl`, `libgio`...) e os
caminhos dos dados apontam para a pasta do build. Reconfigure para
`yes`, recompile, junte as DLLs e só então apague os `*.pdb` e rode
o `empacotar.bat` (passo a passo completo em
[`integracao-total/INTEGRACAO_TOTAL.md`](integracao-total/INTEGRACAO_TOTAL.md#distribuir-instalador),
seção "Distribuir (instalador)"):

```bash
cd /d/projetoplugingimp/gimp-3.2-fonte
meson setup --reconfigure _build-clang64 -Drelocatable-bundle=yes
ninja -C _build-clang64
ninja -C _build-clang64 install
bash instalador/empacotar-dlls.sh
find /d/projetoplugingimp/gimp-3.2-build/_install -name '*.pdb' -delete
```

Os arquivos `*.pdb` precisam ser apagados porque o script de
instalação do GIMP copia os símbolos de debug para junto de cada
plug-in, e o GIMP tenta executá-los como plug-ins ("Exec format
error"). São só símbolos de debug; apagar não afeta nada.

## Como testar — o olho do gato

1. Abra a foto do gato (ou a da astronauta).
2. Escolha o **Selection Brush** na caixa de ferramentas (grupo
   Retângulo/Elipse) ou em **Ferramentas → Selection Tools →
   Selection Brush**. No plugin-janela, abra o pincel pelo menu.
3. Nas opções, deixe Modo = **Adicionar** e Raio = 20.
4. Dê zoom no canvas (400%–1000%) e contorne a íris. A borda
   "marching ants" aparece sozinha.
5. Troque o Modo para **Subtrair** e apague o excesso na pálpebra.
6. Com a seleção ativa, pinte de vermelho dentro dela com o Pincel
   normal (ou o Balde de Tinta): a cor fica só dentro do olho.
7. `Ctrl+Z` desfaz um traço inteiro; `Ctrl+Shift+A` limpa a seleção.

### Por que a Varinha Mágica falha no olho

A varinha seleciona só pixels contíguos parecidos com o ponto
clicado. No olho do gato, íris verde + pupila preta + brilho branco
são três cores distantes: num teste, a varinha na íris pegou só
4.305 px de um olho de ~16.493 px, deixando pupila e brilho fora.
O pincel não depende da cor: ele pinta a máscara onde o mouse passa.

## Solução de problemas

- **`gimptool-3.2: command not found`** — o pacote
  `mingw-w64-clang-x86_64-gimp` não está instalado no CLANG64.
  Rode `pacman -S mingw-w64-clang-x86_64-clang
  mingw-w64-clang-x86_64-pkg-config mingw-w64-clang-x86_64-gimp`.
- **`gimp_ui_init: too many arguments`** — não acontece mais na v3:
  no GIMP 3.2, `gimp_ui_init` recebe um só argumento (`prog_name`).
- **`gimp_tool_info_new: assertion 'help_id != NULL' failed`** (só
  na integração total) — corrigido: o registro da ferramenta agora
  passa um `help_id`. Se você vir esse erro, está com uma versão
  antiga de `gimpselectionbrushtool.c`.
- **Aviso `missing tools in toolrc file` ao abrir o GIMP
  integrado** — benigno: o `toolrc` do seu perfil foi escrito antes
  da ferramenta existir, então o GIMP usa o `toolrc` padrão (que
  já tem o pincel no grupo). Some sozinho quando o GIMP reescrever
  o `toolrc` ao fechar; ou apague `%APPDATA%\GIMP\3.2\toolrc`.
- **Build do GIMP trava em `gimpcontext_pdb.h: Permission denied`**
  — corrida do `ninja` paralelo com a geração de headers no
  Windows. Rode o `ninja` de novo (ele continua de onde parou);
  se repetir, `ninja -C _build-clang64 -j1`.
- **GIMP instalado não abre: `libglib-2.0-0.dll` (ou
  `libgobject-2.0-0.dll`, `libintl-8.dll`, `libgio-2.0-0.dll`)
  "não foi encontrado"** — o `ninja install` não copia as DLLs de
  runtime do MSYS2 (elas ficam em `C:\msys64\clang64\bin`), e o
  GIMP só abria antes porque o terminal CLANG64 põe essa pasta no
  PATH. Não adianta copiar uma DLL só: faltam dezenas. Refaça o
  fluxo de distribuição: `meson setup --reconfigure _build-clang64
  -Drelocatable-bundle=yes`, `ninja` + `ninja install`,
  `bash instalador/empacotar-dlls.sh`, apague os `*.pdb` e gere o
  instalador de novo (veja "Instalação — GIMP integrado" acima).
- **A ferramenta não aparece no grupo Retângulo/Elipse** — o
  `toolrc` atualizado só vale para perfis novos. Arraste a
  ferramenta para o grupo no editor da caixa de ferramentas, ou
  apague o `toolrc` do perfil e deixe o GIMP recriar.

## Por que existem duas versões (e o limite da arquitetura)

Plugin externo (libgimp) **não pode** virar ferramenta do GIMP:
ele não herda de `GimpSelectionTool`, não registra ferramenta na
caixa de ferramentas, não recebe o mouse do canvas e não muda o
modo das ferramentas nativas. `GimpSelectionTool` vive em
`app/tools/gimpselectiontool.c`, dentro do código-fonte do GIMP —
uma ferramenta nova só existe ali, recompilando o GIMP. Por isso
este repositório tem as duas partes, e cada uma diz claramente o
que ela é.

Também não existe botão global de modo: o GIMP já tem o Modo
(Substituir/Adicionar/Subtrair/Interseção) em cada ferramenta de
seleção. O pincel usa esse Modo nativo — na ferramenta integrada,
lendo `options->operation`; no plugin-janela, com um seletor de
Modo na janela que vale só para ela.

## Estrutura do repositório

```
.
├── README.md                  <- este arquivo
├── LICENSE                    <- MIT
├── plugin-janela/             <- plugin libgimp instalável (v3)
│   ├── selecao-avancada-v2.c
│   ├── instalar-plugin.bat
│   └── README.md
├── integracao-total/          <- ferramenta do núcleo do GIMP (v4)
│   ├── gimpselectionbrushtool.c / .h
│   ├── gimpselectionbrushtool-options.c / .h
│   ├── aplicar-registro.py    <- copia os arquivos e aplica o registro
│   ├── registro-tools.txt     <- trechos exatos (gimp-tools.c, meson.build, toolrc)
│   └── INTEGRACAO_TOTAL.md    <- passo a passo completo (Linux e Windows)
├── instalador/                <- Inno Setup: empacota o GIMP já compilado
│   ├── instalador-gimp.iss
│   ├── empacotar.bat
│   ├── empacotar-dlls.sh      <- junta as DLLs de runtime na árvore
│   └── README.md
├── docs/
│   └── prompt-para-outra-ia.txt  <- prompt para outra IA reproduzir o trabalho
└── .github/workflows/
    └── build-windows.yml      <- CI: compila o GIMP + instalador no GitHub
```

> Nota: `integracao-total/INTEGRACAO_TOTAL.md` foi escrito durante
> o desenvolvimento e ainda traz notas da época ("não compilado
> aqui", "falta recompilar e testar"). O build já foi feito depois
> disso na máquina do autor e funcionou — vale o que está neste
> README como estado atual.

## Créditos e como foi feito

Feito por **Fabricio** (Bragança Paulista, Brasil), com ajuda de
**Muse**, assistente de IA da Meta — e com a colaboração de outra
IA, que escreveu a primeira versão funcional do plugin-janela.
O trabalho inteiro foi feito em conversa, em português, com testes
reais a cada passo: o plugin-janela foi compilado com `gimptool`
no MSYS2 CLANG64, e a ferramenta integrada foi verificada contra o
código-fonte real da tag `GIMP_3_2_8` e compilada com
`meson` + `ninja` até `2751/2751`.

**Outras IAs podem reproduzir este trabalho:** o prompt completo
está em [`docs/prompt-para-outra-ia.txt`](docs/prompt-para-outra-ia.txt)
— é o resumo da conversa original, em texto, sem imagens.

## Licença

MIT — veja [`LICENSE`](LICENSE). Use, modifique e distribua
livremente, mantendo o aviso de copyright. GIMP é marca da equipe
do GIMP (GNU Image Manipulation Program), licenciado sob GPLv3+;
este repositório contém apenas o código novo do pincel e os scripts
de build/empacotamento, não o código do GIMP.

---

## English (short version)

**Selection Brush for GIMP 3.2.8** — a brush that paints the
selection mask, using GIMP's native Mode (Replace / Add / Subtract /
Intersect). It was born from selecting a cat's eye, which the Magic
Wand can't do (green iris + black pupil + white highlight).

Two ways to install:

- **Window plug-in** (`plugin-janela/`): an installable libgimp
  plug-in (`gimptool-3.2 --install selecao-avancada-v2.c`, or just
  double-click `instalar-plugin.bat`). It opens the brush in an
  auxiliary window with an image preview, animated marching ants
  and a brush circle. Works with the official GIMP 3.2.8.
- **Integrated tool** (`integracao-total/` + `instalador/`): the
  brush as a real GIMP tool — toolbox icon (Rectangle/Ellipse
  group), native Mode buttons, Brush radius in Tool Options, mouse
  on the canvas, native marching ants, brush circle on the canvas.
  Requires building GIMP 3.2.8 from source (MSYS2 CLANG64,
  `meson` + `ninja`; full guide in
  `integracao-total/INTEGRACAO_TOTAL.md`) or using the Windows
  installer built from an already-compiled tree
  (`instalador/README.md`), or download the ready Windows installer
  from the [v1.0.1 release](https://github.com/majimplay/gimp-selection-brush/releases/tag/v1.0.1)
  (Windows 10 1903+ or Windows 11, 64-bit).

An external plug-in cannot register a toolbox tool — that is only
possible inside GIMP's source tree (`app/tools/`), which is why
both versions exist. License: MIT. Made by Fabricio (Brazil) with
help from Muse (Meta's AI assistant). A full prompt for other AIs
to reproduce this work is in `docs/prompt-para-outra-ia.txt`
(Portuguese).
