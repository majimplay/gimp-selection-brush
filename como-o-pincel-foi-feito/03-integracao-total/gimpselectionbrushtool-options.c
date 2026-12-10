/* ==========================================================================
 *  gimpselectionbrushtool-options.c -- PARTE B (nucleo do GIMP)
 *  ==========================================================================
 *  Opcoes do Pincel de Selecao. Modelo: gimprectangleselectoptions.c
 *  e gimpregionselectoptions.c (GIMP_3_2_8).
 *
 *  O que esta classe acrescenta a GimpSelectionOptions:
 *    - "radius": raio do pincel em pixels da imagem (1..200, padrao 20).
 *      A GUI dessa propriedade (um spin) e criada por
 *      gimp_selection_brush_tool_options_gui(), que reaproveita
 *      gimp_selection_options_gui() (Modo + antialias + feather).
 *
 *  O que ela NAO acrescenta, de proposito:
 *    - Modo: ja existe em GimpSelectionOptions ("operation"), e o
 *      GIMP ja desenha os 4 botoes Modo na barra de opcoes.
 *    - Toggle global: nao existe. Cada ferramenta tem suas opcoes.
 *
 *  VERIFICADO contra o source tree GIMP_3_2_8 (2026-12-07):
 *  - GIMP_CONFIG_PROP_DOUBLE instala a propriedade; set_property /
 *    get_property guardam o valor no campo publico "radius", como
 *    fazem round_corners / corner_radius no retangulo. A versao
 *    anterior deste arquivo instalava a propriedade mas NAO
 *    implementava set/get_property (e guardava o valor num struct
 *    privado que nada lia): o raio nunca seria lido nem gravado.
 *  - Os ids de propriedade podem recomecar em 1 (PROP_RADIUS = 1):
 *    e o mesmo padrao de gimpregionselectoptions.c, e o GObject
 *    despacha as propriedades herdadas para o set_property do pai.
 * ==========================================================================
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpconfig/gimpconfig.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "gimpselectionbrushtool-options.h"
#include "gimpselectionoptions.h"

#include "gimp-intl.h"


enum
{
  PROP_0,
  PROP_RADIUS
};


static void   gimp_selection_brush_tool_options_set_property (GObject      *object,
                                                              guint         property_id,
                                                              const GValue *value,
                                                              GParamSpec   *pspec);
static void   gimp_selection_brush_tool_options_get_property (GObject      *object,
                                                              guint         property_id,
                                                              GValue       *value,
                                                              GParamSpec   *pspec);


G_DEFINE_TYPE (GimpSelectionBrushToolOptions,
               gimp_selection_brush_tool_options,
               GIMP_TYPE_SELECTION_OPTIONS)


static void
gimp_selection_brush_tool_options_class_init (
  GimpSelectionBrushToolOptionsClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->set_property = gimp_selection_brush_tool_options_set_property;
  object_class->get_property = gimp_selection_brush_tool_options_get_property;

  /* Propriedade GimpConfig: o GIMP persiste o valor entre sessoes.
   * O raio e lido pela ferramenta com g_object_get (options,
   * "radius", &radius, NULL). */
  GIMP_CONFIG_PROP_DOUBLE (object_class, PROP_RADIUS,
                           "radius",
                           _("Brush radius"),
                           _("Radius of the selection brush, in image pixels"),
                           1.0, 200.0, 20.0,
                           GIMP_PARAM_STATIC_STRINGS);
}

static void
gimp_selection_brush_tool_options_init (
  GimpSelectionBrushToolOptions *options)
{
  /* O valor padrao ja vem da propriedade (20.0). Nada a fazer aqui. */
}

static void
gimp_selection_brush_tool_options_set_property (GObject      *object,
                                                guint         property_id,
                                                const GValue *value,
                                                GParamSpec   *pspec)
{
  GimpSelectionBrushToolOptions *options =
    GIMP_SELECTION_BRUSH_TOOL_OPTIONS (object);

  switch (property_id)
    {
    case PROP_RADIUS:
      options->radius = g_value_get_double (value);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

static void
gimp_selection_brush_tool_options_get_property (GObject    *object,
                                                guint       property_id,
                                                GValue     *value,
                                                GParamSpec *pspec)
{
  GimpSelectionBrushToolOptions *options =
    GIMP_SELECTION_BRUSH_TOOL_OPTIONS (object);

  switch (property_id)
    {
    case PROP_RADIUS:
      g_value_set_double (value, options->radius);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
    }
}

GtkWidget *
gimp_selection_brush_tool_options_gui (GimpToolOptions *tool_options)
{
  GObject   *config = G_OBJECT (tool_options);
  GtkWidget *vbox   = gimp_selection_options_gui (tool_options);
  GtkWidget *scale;

  /*  o raio do pincel  */
  scale = gimp_prop_spin_scale_new (config, "radius",
                                    1.0, 10.0, 0);
  gimp_spin_scale_set_scale_limits (GIMP_SPIN_SCALE (scale),
                                    1.0, 200.0);
  gtk_box_pack_start (GTK_BOX (vbox), scale, FALSE, FALSE, 0);

  return vbox;
}
