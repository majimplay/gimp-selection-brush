#!/usr/bin/env python3
# aplicar-registro.py — registra o Pincel de Selecao no source tree do GIMP 3.2.8
#
# Uso (terminal MSYS2 CLANG64, na pasta do projeto):
#   cd /d/projetoplugingimp/selecao-avancada-gimp-3.2.8
#   python aplicar-registro.py [caminho-do-fonte]
#
# Sem argumento, o fonte e ../gimp-3.2-fonte (ao lado desta pasta).
# O script e idempotente: rodar duas vezes nao duplica nada.
# Se algum trecho-ancora nao for achado, ele PARA e diz qual, sem
# mexer em nada naquele arquivo.

import shutil
import sys
from pathlib import Path

TOOL_FILES = [
    "gimpselectionbrushtool.h",
    "gimpselectionbrushtool.c",
    "gimpselectionbrushtool-options.h",
    "gimpselectionbrushtool-options.c",
]

def fail(msg):
    print(f"ERRO: {msg}")
    sys.exit(1)

def eol_of(line):
    return "\r\n" if line.endswith("\r\n") else "\n"

def indent_of(line):
    return line[: len(line) - len(line.lstrip())]

def already_present(lines, new_lines):
    return all(any(nl.strip() == ln.strip() for ln in lines)
               for nl in new_lines if nl.strip())

def insert_after(path, anchor, new_lines, label):
    """Insere new_lines logo depois da linha que contem anchor.
    A indentacao relativa de new_lines e preservada (somada a
    indentacao da linha-ancora). Retorna True se inseriu."""
    text = path.read_text(encoding="utf-8")
    lines = text.splitlines(keepends=True)
    if already_present(lines, new_lines):
        print(f"  [ok] {label}: ja estava aplicado, pulando.")
        return False
    for i, ln in enumerate(lines):
        if anchor in ln:
            indent = indent_of(ln)
            eol = eol_of(ln)
            block = []
            for nl in new_lines:
                rel = nl[: len(nl) - len(nl.lstrip())]
                block.append(indent + rel + nl.strip() + eol)
            lines[i + 1:i + 1] = block
            path.write_text("".join(lines), encoding="utf-8", newline="")
            print(f"  [ok] {label}")
            return True
    fail(f"{label}: trecho-ancora nao achado em {path}:\n     {anchor}")

def insert_toolrc(path):
    """Acrescenta o GimpToolInfo do pincel no grupo Retangulo/Elipse.
    O ultimo filho do grupo carrega os ')' que fecham (children) e
    (GimpToolGroup) na sua linha final; o script transfere esses ')'
    da entrada da elipse (ultima ate agora) para a entrada nova."""
    label = "toolrc: ferramenta no grupo Retangulo/Elipse"
    text = path.read_text(encoding="utf-8")
    lines = text.splitlines(keepends=True)
    new_lines = ['(GimpToolInfo "gimp-selection-brush-tool"',
                 '    (icon-name "gimp-tool-paintbrush")',
                 '    (visible yes))']
    if already_present(lines, new_lines):
        print(f"  [ok] {label}: ja estava aplicado, pulando.")
        return False
    start = None
    for i, ln in enumerate(lines):
        if '(GimpToolInfo "gimp-ellipse-select-tool"' in ln:
            start = i
            break
    if start is None:
        fail(f"{label}: trecho-ancora nao achado em {path}:\n"
             '     (GimpToolInfo "gimp-ellipse-select-tool"')
    end = None
    for j in range(start, len(lines)):
        if "(visible yes)" in lines[j]:
            end = j
            break
    if end is None:
        fail(f"{label}: fim do bloco da elipse nao achado em {path}.")
    indent = indent_of(lines[start])
    eol = eol_of(lines[end])
    # Conta os ')' no fim da linha da elipse: 2 fecham (visible yes)
    # e (GimpToolInfo; o resto fecha (children)/(GimpToolGroup).
    stripped = lines[end].rstrip("\r\n")
    trailing = len(stripped) - len(stripped.rstrip(")"))
    extra = max(0, trailing - 2)
    # A elipse volta a fechar so ela mesma.
    lines[end] = indent_of(lines[end]) + "(visible yes))" + eol
    # A entrada nova vira a ultima: carrega os ')' extras.
    block = [
        indent + '(GimpToolInfo "gimp-selection-brush-tool"' + eol,
        indent + '    (icon-name "gimp-tool-paintbrush")' + eol,
        indent + '    (visible yes))' + (")" * extra) + eol,
    ]
    lines[end + 1:end + 1] = block
    path.write_text("".join(lines), encoding="utf-8", newline="")
    print(f"  [ok] {label}")
    return True

def main():
    project = Path(__file__).resolve().parent
    source = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 \
        else (project.parent / "gimp-3.2-fonte").resolve()

    print(f"Pasta do projeto: {project}")
    print(f"Fonte do GIMP:   {source}")
    if not (source / "app" / "tools" / "meson.build").is_file():
        fail(f"nao achei {source / 'app' / 'tools' / 'meson.build'} — "
             "confira o caminho do fonte.")

    # 0. Copiar os 4 arquivos da ferramenta para app/tools/
    print("Copiando arquivos da ferramenta para app/tools/ ...")
    dest = source / "app" / "tools"
    for name in TOOL_FILES:
        src = project / name
        if not src.is_file():
            fail(f"nao achei {src} na pasta do projeto.")
        shutil.copy2(src, dest / name)
        print(f"  [ok] {name}")

    # 1. app/tools/meson.build
    print("Editando app/tools/meson.build ...")
    insert_after(
        dest / "meson.build",
        "'gimpseamlessclonetool.c',",
        ["'gimpselectionbrushtool-options.c',",
         "'gimpselectionbrushtool.c',"],
        "meson.build: fontes da ferramenta")

    # 2a. app/tools/gimp-tools.c — include
    print("Editando app/tools/gimp-tools.c ...")
    insert_after(
        dest / "gimp-tools.c",
        '#include "gimpscaletool.h"',
        ['#include "gimpselectionbrushtool.h"'],
        "gimp-tools.c: include do header")

    # 2b. app/tools/gimp-tools.c — register_funcs[]
    insert_after(
        dest / "gimp-tools.c",
        "gimp_paint_select_tool_register,",
        ["gimp_selection_brush_tool_register,"],
        "gimp-tools.c: registro da ferramenta")

    # 3. etc/toolrc — grupo Retangulo/Elipse (opcional, perfis novos)
    toolrc = source / "etc" / "toolrc"
    if toolrc.is_file():
        print("Editando etc/toolrc ...")
        insert_toolrc(toolrc)
    else:
        print("  [aviso] etc/toolrc nao achado, pulando (opcional).")

    print()
    print("Pronto! Registro aplicado. Proximo passo (na raiz do fonte):")
    print("  meson setup _build-clang64 --prefix=/d/projetoplugingimp/gimp-3.2-build/_install -Drelocatable-bundle=no -Dpkgconfig.relocatable=true -Denable-default-bin=enabled")
    print("  ninja -C _build-clang64")

if __name__ == "__main__":
    main()
