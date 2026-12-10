# Instalador — GIMP 3.2.8 integrado (Windows)

Empacota um GIMP 3.2.8 **já compilado com a ferramenta Pincel de
Seleção dentro** num instalador `.exe` (Inno Setup 6 ou 7), que instala
por padrão em `C:\Program Files\GIMP 3.2 Selection Brush`
(a pasta pode ser mudada durante a instalação).

## Importante: o que este instalador é (e o que não é)

- **Não compila nada.** O empacotamento roda na máquina de quem já
  compilou o GIMP com a ferramenta — é só copiar a árvore já
  instalada (`ninja install`) para dentro de um `.exe` de setup.
- **Não inclui o plugin-janela** (`plugin-janela/`). O GIMP
  integrado já tem a ferramenta Selection Brush no núcleo; o
  plugin-janela seria redundante.
- **Não inclui os arquivos `.pdb`** (símbolos de debug): o script
  de instalação do GIMP copia um `.pdb` para junto de cada plug-in,
  e o GIMP tenta executá-los como plug-ins ("Exec format error").
  O `.iss` exclui `*.pdb` do pacote.

## Requisitos para empacotar

1. Windows 10/11 64 bits.
2. A árvore do GIMP já compilada e instalada **em modo de
   distribuição** (`-Drelocatable-bundle=yes`), com a ferramenta
   dentro e com as DLLs de runtime já juntadas — por exemplo
   `D:\projetoplugingimp\gimp-3.2-build\_install`, com
   `bin\gimp-3.2.exe` funcionando. Veja "Antes de empacotar" abaixo
   e [`../integracao-total/INTEGRACAO_TOTAL.md`](../integracao-total/INTEGRACAO_TOTAL.md).
3. [Inno Setup 6 ou 7](https://jrsoftware.org/isdl.php) instalado
   (gratuito). O `empacotar.bat` procura o `ISCC.exe` por conta
   própria, inclusive instalação por usuário em
   `%LOCALAPPDATA%\Programs\Inno Setup 7\`.

## Antes de empacotar: modo de distribuição (DLLs + relocatable)

O build padrão é modo de **desenvolvimento**
(`-Drelocatable-bundle=no`): as DLLs de runtime ficam no MSYS2 e
os caminhos dos dados são gravados apontando para a pasta do build.
Um instalador feito dessa árvore instala um GIMP que não abre em
outro PC — falha com `libglib-2.0-0.dll não foi encontrado` (e
depois `libgobject`, `libintl`, `libgio`...). Antes do
`empacotar.bat`, no terminal CLANG64:

```bash
cd /d/projetoplugingimp/gimp-3.2-fonte
meson configure _build-clang64 | grep -i relocatable
# se estiver "no", reconfigure:
meson setup --reconfigure _build-clang64 -Drelocatable-bundle=yes
ninja -C _build-clang64
ninja -C _build-clang64 install

# junte as DLLs de runtime na árvore (na pasta do repositório):
bash instalador/empacotar-dlls.sh
# Passa o ldd em todo .exe/.dll, copia as DLLs do CLANG64 para
# bin/, schemas do GLib, loaders do gdk-pixbuf, ícones
# Adwaita/hicolor, typelibs e módulos GIO — e testa o gimp-console
# SEM o MSYS2 no PATH, que é a prova de que o pacote funciona num
# PC sem o MSYS2.

# apague os .pdb (símbolos de debug):
find /d/projetoplugingimp/gimp-3.2-build/_install -name '*.pdb' -delete
```

O passo a passo completo, com o porquê de cada passo, está em
[`../integracao-total/INTEGRACAO_TOTAL.md`](../integracao-total/INTEGRACAO_TOTAL.md)
(seção "Distribuir (instalador)"). A CI faz tudo isso sozinha.

## Empacotar

Dois cliques em **`empacotar.bat`**. Ele verifica se a árvore
existe (com `bin\gimp-3.2.exe`), localiza o `ISCC.exe` do Inno
Setup e compila o `instalador-gimp.iss`. O instalador sai em:

```
instalador\Output\GIMP-3.2-Selection-Brush-Setup.exe
```

Se a árvore estiver em outro caminho, passe como argumento:

```bat
empacotar.bat D:\outro\caminho\_install
```

Ou edite o caminho padrão `InstallTree` no início do
`instalador-gimp.iss` (a opção `/DInstallTree=...` da linha de
comando tem prioridade sobre o padrão do arquivo).

Na mão, no prompt de comando, nesta pasta, com o `ISCC.exe` no
PATH, ou com o caminho completo dele, por exemplo na instalação
por usuário do Inno Setup 7:

```bat
"C:\Users\%USERNAME%\AppData\Local\Programs\Inno Setup 7\ISCC.exe" instalador-gimp.iss
```

Ou abra o `instalador-gimp.iss` no Inno Setup Compiler e compile
por lá.

## O que o instalador faz

- Copia a árvore inteira (`bin`, `lib`, `share`, etc., menos os
  `*.pdb`) para a pasta escolhida na instalação, por padrão
  `C:\Program Files\GIMP 3.2 Selection Brush`.
- Cria atalhos para `bin\gimp-3.2.exe` no **Menu Iniciar** e (se
  marcado) na **área de trabalho**.
- Cria o **desinstalador** (Painel de Controle → Programas, ou o
  atalho "Desinstalar" no Menu Iniciar).
- Oferece abrir o GIMP no fim da instalação.
- Requer privilégios de administrador (instala em `Program Files`).

## Testar o instalador

1. Rode o `Setup.exe` numa máquina (ou VM) limpa, sem o MSYS2.
2. Abra o GIMP instalado e confira: a ferramenta **Selection
   Brush** tem que estar no grupo Retângulo/Elipse da caixa de
   ferramentas (ou em Ferramentas → Selection Tools → Selection
   Brush).
3. Teste o fluxo do olho do gato (veja o `README.md` principal):
   Modo Adicionar, raio 20, zoom 400%–1000%, corrigir em Subtrair.

## Solução de problemas

- **GIMP instalado não abre: `libglib-2.0-0.dll` (ou `libgobject`,
  `libintl`, `libgio`) "não foi encontrado"** — a árvore foi
  empacotada sem as DLLs de runtime e/ou com
  `-Drelocatable-bundle=no`. Refaça o fluxo de "Antes de empacotar"
  acima e gere o instalador de novo. Não adianta copiar uma DLL só:
  faltam dezenas.
- **GIMP instalado abre, mas para de abrir se a pasta do build
  (`_install`) for renomeada/apagada** — o `loaders.cache` do
  gdk-pixbuf ainda tinha caminhos absolutos para
  `D:/projetoplugingimp/.../_install` (testado em 2026-12-09: com
  `_install` renomeado para `_install.bak`, o instalado carrega a
  splash e fecha sem abrir). O `empacotar-dlls.sh` novo (passo 4)
  reescreve o cache para caminhos relativos, que o gdk-pixbuf
  relocatable resolve a partir do prefixo instalado. **Não apague
  o `loaders.cache`**: sem ele o gdk-pixbuf não carrega nenhum
  loader e os ícones/imagens somem. Para testar antes de publicar:
  renomeie `_install` para `_install.bak` e abra o GIMP instalado
  — se abrir, está validado. O `empacotar.bat` novo aborta se o
  cache ainda tiver caminho absoluto.

## Publicação automática (CI)

O workflow [`.github/workflows/build-windows.yml`](../.github/workflows/build-windows.yml)
faz tudo isso no GitHub: compila o GIMP (com
`-Drelocatable-bundle=yes`), instala, junta as DLLs de runtime,
apaga os `.pdb`, compila o instalador com o Inno Setup e publica o
`Setup.exe` como artefato (e como release, quando houver tag). As
2 primeiras execuções (09/12/2026) falharam no passo "Configurar
o build (meson)" por falta do `babl-0.1` — a lista de pacotes do
workflow não tinha `babl` nem `gegl`, corrigido em 2026-12-09
adicionando `mingw-w64-clang-x86_64-babl` e
`mingw-w64-clang-x86_64-gegl`. As execuções #3 a #5 passaram do
meson e do ninja, mas falharam no passo "Instalar o Inno Setup"
porque o Chocolatey dá erro quando o Inno 6.7.1 já está
pré-instalado no runner; a #6 falhou no mesmo passo porque o
comando de teste `ISCC.exe /?` sai com código 1. Corrigido em
2026-12-09/10: o passo só instala pelo choco se o `ISCC.exe` não
existir, e o `/?` foi removido. A execução #7 (10/12/2026,
commit 763ad55, 11m5s) foi a primeira com sucesso end-to-end e
publicou o `Setup.exe` como artefato (82,5 MB).
