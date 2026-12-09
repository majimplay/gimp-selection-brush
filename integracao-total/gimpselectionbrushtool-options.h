/* ==========================================================================
 *  gimpselectionbrushtool-options.h -- PARTE B (nucleo do GIMP)
 *  ==========================================================================
 *  Opcoes da ferramenta Pincel de Selecao. Herda de GimpSelectionOptions,
 *  por isso o Modo (Substituir / Adicionar / Subtrair / Interseccao)
 *  ja vem de graca -- e o mesmo botao "Modo" das demais ferramentas
 *  de selecao, sem nenhum toggle proprio. A unica opcao nova aqui e
 *  o raio do pincel.
 *
 *  Vive em: <gimp-source>/app/tools/gimpselectionbrushtool-options.h
 *  (ao lado de gimprectangleselectoptions.h, que e o modelo a copiar).
 *
 *  NAO compila com gimptool. So dentro do build do GIMP.
 *
 *  VERIFICADO contra o source tree GIMP_3_2_8 (2026-12-07):
 *  estrutura copiada de gimprectangleselectoptions.h e
 *  gimpselectionoptions.h: a classe de opcoes e um alias de
 *  GimpToolOptionsClass, o raio e um campo publico da struct
 *  (como round_corners / corner_radius no retangulo) e a funcao
 *  de GUI reaproveita gimp_selection_options_gui().
 * ==========================================================================
 */

#pragma once

#include "gimpselectionoptions.h"


#define GIMP_TYPE_SELECTION_BRUSH_TOOL_OPTIONS            (gimp_selection_brush_tool_options_get_type ())
#define GIMP_SELECTION_BRUSH_TOOL_OPTIONS(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), GIMP_TYPE_SELECTION_BRUSH_TOOL_OPTIONS, GimpSelectionBrushToolOptions))
#define GIMP_SELECTION_BRUSH_TOOL_OPTIONS_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass), GIMP_TYPE_SELECTION_BRUSH_TOOL_OPTIONS, GimpSelectionBrushToolOptionsClass))
#define GIMP_IS_SELECTION_BRUSH_TOOL_OPTIONS(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GIMP_TYPE_SELECTION_BRUSH_TOOL_OPTIONS))
#define GIMP_IS_SELECTION_BRUSH_TOOL_OPTIONS_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass), GIMP_TYPE_SELECTION_BRUSH_TOOL_OPTIONS))
#define GIMP_SELECTION_BRUSH_TOOL_OPTIONS_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), GIMP_TYPE_SELECTION_BRUSH_TOOL_OPTIONS, GimpSelectionBrushToolOptionsClass))


typedef struct _GimpSelectionBrushToolOptions GimpSelectionBrushToolOptions;
typedef struct _GimpToolOptionsClass          GimpSelectionBrushToolOptionsClass;

struct _GimpSelectionBrushToolOptions
{
  GimpSelectionOptions  parent_instance;

  gdouble               radius;
};


GType       gimp_selection_brush_tool_options_get_type (void) G_GNUC_CONST;

GtkWidget * gimp_selection_brush_tool_options_gui      (GimpToolOptions *tool_options);
