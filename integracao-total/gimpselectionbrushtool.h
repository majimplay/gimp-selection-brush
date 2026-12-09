/* ==========================================================================
 *  gimpselectionbrushtool.h -- PARTE B (nucleo do GIMP, NAO e plugin)
 *  ==========================================================================
 *  Ferramenta customizada de selecao por pincel, para o codigo-fonte
 *  do GIMP 3.2.8. Herda de GimpSelectionTool (que herda de GimpDrawTool,
 *  que herda de GimpTool). O estado do traco fica no struct privado
 *  em gimpselectionbrushtool.c, como faz gimprectangleselecttool.c.
 *
 *  ONDE ESTE ARQUIVO VIVE:
 *    <gimp-source>/app/tools/gimpselectionbrushtool.h
 *    <gimp-source>/app/tools/gimpselectionbrushtool.c
 *
 *  NAO compile com gimptool-3.2: ele so compila dentro do build do
 *  GIMP (meson), com os headers internos de app/tools, app/core, etc.
 *
 *  Registro necessario (veja registro-tools.txt):
 *    1. app/tools/gimp-tools.c: incluir este header e acrescentar
 *       gimp_selection_brush_tool_register ao array register_funcs[],
 *       na secao das ferramentas de selecao.
 *    2. app/tools/meson.build: adicionar gimpselectionbrushtool.c
 *       e gimpselectionbrushtool-options.c a libapptools_sources.
 *    3. etc/toolrc: acrescentar a ferramenta ao grupo
 *       Retangulo/Elipse, para perfis novos a verem no mesmo grupo
 *       da caixa de ferramentas.
 *
 *  Opcoes: GimpSelectionBrushToolOptions (subclasse de
 *  GimpSelectionOptions). O Modo e o campo options->operation, que
 *  TODAS as ferramentas de selecao do nucleo ja usam. Nao ha toggle
 *  proprio nem botao global.
 *
 *  VERIFICADO contra o source tree GIMP_3_2_8 (2026-12-07):
 *  assinatura do registro e das virtuais conferidas em
 *  gimprectangleselecttool.c/.h, gimpselectiontool.h e tools-types.h.
 * ==========================================================================
 */

#ifndef __GIMP_SELECTION_BRUSH_TOOL_H__
#define __GIMP_SELECTION_BRUSH_TOOL_H__

#include "gimpselectiontool.h"

#define GIMP_TYPE_SELECTION_BRUSH_TOOL            (gimp_selection_brush_tool_get_type ())
#define GIMP_SELECTION_BRUSH_TOOL(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_SELECTION_BRUSH_TOOL, GimpSelectionBrushTool))
#define GIMP_SELECTION_BRUSH_TOOL_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass), GIMP_TYPE_SELECTION_BRUSH_TOOL, GimpSelectionBrushToolClass))
#define GIMP_IS_SELECTION_BRUSH_TOOL(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_SELECTION_BRUSH_TOOL))
#define GIMP_IS_SELECTION_BRUSH_TOOL_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass), GIMP_TYPE_SELECTION_BRUSH_TOOL))
#define GIMP_SELECTION_BRUSH_TOOL_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), GIMP_TYPE_SELECTION_BRUSH_TOOL, GimpSelectionBrushToolClass))

#define GIMP_SELECTION_BRUSH_TOOL_GET_OPTIONS(t)  (GIMP_SELECTION_BRUSH_TOOL_OPTIONS (gimp_tool_get_options (GIMP_TOOL (t))))

typedef struct _GimpSelectionBrushTool        GimpSelectionBrushTool;
typedef struct _GimpSelectionBrushToolPrivate GimpSelectionBrushToolPrivate;
typedef struct _GimpSelectionBrushToolClass   GimpSelectionBrushToolClass;

struct _GimpSelectionBrushTool
{
  GimpSelectionTool               parent_instance;

  GimpSelectionBrushToolPrivate  *private;
};

struct _GimpSelectionBrushToolClass
{
  GimpSelectionToolClass  parent_class;
};

void   gimp_selection_brush_tool_register (GimpToolRegisterCallback  callback,
                                           gpointer                  data);
GType  gimp_selection_brush_tool_get_type (void) G_GNUC_CONST;

#endif /* __GIMP_SELECTION_BRUSH_TOOL_H__ */
