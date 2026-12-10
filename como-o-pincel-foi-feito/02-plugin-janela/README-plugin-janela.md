# Plugin-janela — Pincel de Seleção (v3)

Plugin instalável do GIMP 3.2.8 que abre o pincel de seleção numa
**janela auxiliar** com prévia da imagem. Funciona com o GIMP
oficial, sem recompilar nada.

## O que ele faz

- Pinta a máscara de seleção com o mouse, na prévia da janela.
- **Modo nativo do GIMP** na janela: Substituir / Adicionar /
  Subtrair / Interseção (vale só para a janela).
- Raio de 1 a 200 px, zoom na prévia de 25% a **1000%**.
- Borda da seleção com pontilhado **animado** ("marching ants").
- Círculo do pincel seguindo o mouse na prévia.
- Substituir e Interseção tratados **por traço**: em Substituir, o
  traço inteiro acumula (antes, só a última pincelada ficava); em
  Interseção, o traço é `original ∩ (união dos dabs)`.
- Um Ctrl+Z desfaz a sessão inteira da janela (undo group).

O procedimento de pintar um coração vermelho na seleção existia
nas versões anteriores e foi **removido na v3**, a pedido do autor.

## Instalar

**Jeito fácil (Windows):** dois cliques em
[`instalar-plugin.bat`](instalar-plugin.bat). Ele verifica
`gimptool-3.2`, `clang` e `pkg-config`, compila e instala — e diz o
que falta se algo não estiver instalado.

**Na mão**, no terminal MSYS2 **CLANG64**, nesta pasta:

```bash
gimptool-3.2 --build selecao-avancada-v2.c
gimptool-3.2 --install selecao-avancada-v2.c
```

Pré-requisito: MSYS2 com o pacote do GIMP no CLANG64:

```bash
pacman -S mingw-w64-clang-x86_64-clang mingw-w64-clang-x86_64-pkg-config mingw-w64-clang-x86_64-gimp
```

Depois, feche o GIMP e abra de novo. O pincel está em
**Ferramentas → Selection Tools → Pincel de seleção (janela
auxiliar)**.

## Testar — o olho do gato

1. Abra uma foto (ex.: gato laranja de olhos verdes).
2. Abra o pincel pelo menu.
3. Modo **Adicionar**, raio ~20, contorne a íris na prévia.
4. Errou na pálpebra? Modo **Subtrair** e passe sobre o excesso.
5. Feche a janela: a seleção fica ativa no GIMP.

## Solução de problemas

- **`gimptool-3.2: command not found`** — instale o pacote
  `mingw-w64-clang-x86_64-gimp` no CLANG64 (comando acima). O
  `gimptool` que vem dentro da pasta `bin` do GIMP instalado não
  funciona sozinho se não achar o `pkg-config`; use o do MSYS2.
- **Erro de compilação** — copie a mensagem completa e compare com
  o `README.md` principal (seção "Solução de problemas").

## E a ferramenta dentro do GIMP?

Este plugin abre numa janela separada. Para o pincel virar
ferramenta de verdade — ícone na caixa de ferramentas, mouse direto
no canvas — veja [`../integracao-total/INTEGRACAO_TOTAL.md`](../integracao-total/INTEGRACAO_TOTAL.md)
e [`../instalador/README.md`](../instalador/README.md).
