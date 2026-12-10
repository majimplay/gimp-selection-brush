/*
 * selecao-avancada.c
 *
 * Parte A — plugin externo libgimp para GIMP 3.x.
 * Janela auxiliar: o pincel desenha a máscara de seleção usando chamadas PDB.
 *
 * IMPORTANTE:
 * - Este processo NÃO herda de GimpSelectionTool e não registra ferramenta
 *   no canvas principal.
 * - O modo do combo pertence somente a esta janela.
 * - O caminho por gimp_image_select_ellipse() é um fallback portátil e
 *   deliberadamente mais lento que editar diretamente o canal GEGL.
 *
 * Compilação/validação: este arquivo é uma base de implementação, NÃO foi
 * compilado neste ambiente. Confira os avisos TODO contra os headers da
 * instalação GIMP 3.2.6 antes de distribuir.
 */

#include <libgimp/gimp.h>
#include <libgimp/gimpui.h>
#include <gtk/gtk.h>
#include <math.h>

#define PLUG_IN_TYPE (selecao_plugin_get_type ())
G_DECLARE_FINAL_TYPE (SelecaoPlugin, selecao_plugin, SELECAO, PLUGIN, GimpPlugIn)

struct _SelecaoPlugin { GimpPlugIn parent_instance; };

G_DEFINE_TYPE (SelecaoPlugin, selecao_plugin, GIMP_TYPE_PLUG_IN)
GIMP_MAIN (PLUG_IN_TYPE)

typedef struct
{
  GimpImage       *image;
  GimpDrawable    *drawable;
  GtkWidget       *window;
  GtkWidget       *area;
  GtkWidget       *mode_combo;
  GtkWidget       *radius_spin;
  GtkWidget       *zoom_spin;
  GtkWidget       *scrolled;
  GdkPixbuf       *preview;
  GBytes          *selection_mask;
  gint             selection_width;
  gint             selection_height;
  gint             selection_bpp;
  gboolean         drawing;
  gboolean         cursor_inside;
  gdouble          zoom;
  gdouble          cursor_x;
  gdouble          cursor_y;
  gdouble          last_x;
  gdouble          last_y;
  GimpChannelOps   operation;
} BrushUi;

static GList          *selecao_query_procedures (GimpPlugIn *plug_in);
static GimpProcedure  *selecao_create_procedure (GimpPlugIn *plug_in,
                                                  const gchar *name);
static GimpValueArray *selecao_run (GimpProcedure *procedure,
                                    GimpRunMode run_mode,
                                    GimpImage *image,
                                    GimpDrawable **drawables,
                                    GimpProcedureConfig *config,
                                    gpointer run_data);
static gboolean        selecao_dialog (GimpImage *image, GimpDrawable *drawable);
static gboolean        preview_draw (GtkWidget *widget, cairo_t *cr, gpointer data);
static void            refresh_selection_mask (BrushUi *ui);
static gboolean        mouse_press (GtkWidget *widget, GdkEventButton *event, gpointer data);
static gboolean        mouse_motion (GtkWidget *widget, GdkEventMotion *event, gpointer data);
static gboolean        mouse_release (GtkWidget *widget, GdkEventButton *event, gpointer data);
static gboolean        mouse_leave (GtkWidget *widget, GdkEventCrossing *event, gpointer data);
static void            zoom_changed (GtkSpinButton *spin, gpointer data);
static void            radius_changed (GtkSpinButton *spin, gpointer data);
static gboolean        window_delete (GtkWidget *widget, GdkEvent *event, gpointer data);
static void            apply_dab (BrushUi *ui, gdouble x, gdouble y);
static void            mode_changed (GtkComboBox *combo, gpointer data);
static GimpValueArray *heart_run (GimpProcedure *procedure,
                                  GimpRunMode run_mode,
                                  GimpImage *image,
                                  GimpDrawable **drawables,
                                  GimpProcedureConfig *config,
                                  gpointer run_data);
static GimpProcedure  *create_heart_procedure (GimpPlugIn *plug_in);

static void
selecao_plugin_class_init (SelecaoPluginClass *klass)
{
  GimpPlugInClass *plug_in_class = GIMP_PLUG_IN_CLASS (klass);
  plug_in_class->query_procedures = selecao_query_procedures;
  plug_in_class->create_procedure = selecao_create_procedure;
}

static void
selecao_plugin_init (SelecaoPlugin *self)
{
}

static GList *
selecao_query_procedures (GimpPlugIn *plug_in)
{
  GList *list = NULL;
  list = g_list_append (list, g_strdup ("plug-in-selecao-avancada"));
  list = g_list_append (list, g_strdup ("plug-in-selecao-coracao"));
  return list;
}

static GimpProcedure *
selecao_create_procedure (GimpPlugIn *plug_in, const gchar *name)
{
  GimpProcedure *procedure;

  if (g_strcmp0 (name, "plug-in-selecao-coracao") == 0)
    return create_heart_procedure (plug_in);

  procedure = gimp_image_procedure_new (plug_in, name,
                                        GIMP_PDB_PROC_TYPE_PLUGIN,
                                        selecao_run, NULL, NULL);
  gimp_procedure_set_menu_label (procedure, "Pincel de seleção (janela auxiliar)");
  gimp_procedure_add_menu_path (procedure, "<Image>/Tools/Selection Tools");
  gimp_procedure_set_documentation (procedure,
    "Abre um pincel de seleção em uma janela auxiliar.",
    "Pinta a seleção com Replace/Add/Subtract/Intersect local à janela.",
    name);
  gimp_procedure_set_attribution (procedure, "Autor", "Autor", "2026");
  return procedure;
}

/* Segundo procedimento: coração vermelho recortado pela seleção existente. */
static GimpProcedure *
create_heart_procedure (GimpPlugIn *plug_in)
{
  GimpProcedure *p = gimp_image_procedure_new (plug_in,
    "plug-in-selecao-coracao", GIMP_PDB_PROC_TYPE_PLUGIN,
    heart_run, NULL, NULL);

  gimp_procedure_set_menu_label (p, "Pintar coração vermelho na seleção");
  gimp_procedure_add_menu_path (p, "<Image>/Tools/Selection Tools");
  gimp_procedure_set_documentation (p,
    "Pinta um coração paramétrico dentro da seleção atual.",
    "A seleção é intersectada temporariamente com o coração e restaurada ao final.",
    "plug-in-selecao-coracao");
  gimp_procedure_set_attribution (p, "Autor", "Autor", "2026");
  return p;
}

static GimpValueArray *
selecao_run (GimpProcedure *procedure,
             GimpRunMode run_mode,
             GimpImage *image,
             GimpDrawable **drawables,
             GimpProcedureConfig *config,
             gpointer run_data)
{
  GimpDrawable *drawable = (drawables && drawables[0]) ? drawables[0] : NULL;
  GimpPDBStatusType status = GIMP_PDB_EXECUTION_ERROR;

  if (image && drawable && selecao_dialog (image, drawable))
    status = GIMP_PDB_SUCCESS;

  return gimp_procedure_new_return_values (procedure, status, NULL);
}

static gboolean
selecao_dialog (GimpImage *image, GimpDrawable *drawable)
{
  BrushUi ui;
  GtkWidget *outer, *toolbar, *label;
  gint width, height;

  memset (&ui, 0, sizeof (ui));
  ui.image = image;
  ui.drawable = drawable;
  ui.operation = GIMP_CHANNEL_OP_ADD;
  gimp_ui_init ("selecao-avancada");

  /* A miniatura vem do GIMP; não redimensionamos nem alteramos a imagem real. */
  ui.preview = gimp_image_get_thumbnail (image, 1000, 760,
                                         GIMP_PIXBUF_SMALL_CHECKS);
  if (!ui.preview)
    return FALSE;

  width = gdk_pixbuf_get_width (ui.preview);
  height = gdk_pixbuf_get_height (ui.preview);
  ui.zoom = 1.0;
  refresh_selection_mask (&ui);

  ui.window = gtk_window_new (GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title (GTK_WINDOW (ui.window), "Seleção avançada — pincel auxiliar");
  gtk_window_set_default_size (GTK_WINDOW (ui.window), width + 24, height + 90);
  gtk_container_set_border_width (GTK_CONTAINER (ui.window), 8);

  outer = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_container_add (GTK_CONTAINER (ui.window), outer);

  toolbar = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start (GTK_BOX (outer), toolbar, FALSE, FALSE, 0);

  label = gtk_label_new ("Modo:");
  gtk_box_pack_start (GTK_BOX (toolbar), label, FALSE, FALSE, 0);

  ui.mode_combo = gtk_combo_box_text_new ();
  gtk_combo_box_text_append_text (GTK_COMBO_BOX_TEXT (ui.mode_combo), "Substituir");
  gtk_combo_box_text_append_text (GTK_COMBO_BOX_TEXT (ui.mode_combo), "Adicionar");
  gtk_combo_box_text_append_text (GTK_COMBO_BOX_TEXT (ui.mode_combo), "Subtrair");
  gtk_combo_box_text_append_text (GTK_COMBO_BOX_TEXT (ui.mode_combo), "Interseção");
  gtk_combo_box_set_active (GTK_COMBO_BOX (ui.mode_combo), 1);
  gtk_box_pack_start (GTK_BOX (toolbar), ui.mode_combo, FALSE, FALSE, 0);
  g_signal_connect (ui.mode_combo, "changed", G_CALLBACK (mode_changed), &ui);

  label = gtk_label_new ("Raio:");
  gtk_box_pack_start (GTK_BOX (toolbar), label, FALSE, FALSE, 0);
  ui.radius_spin = gtk_spin_button_new_with_range (1.0, 200.0, 1.0);
  gtk_spin_button_set_value (GTK_SPIN_BUTTON (ui.radius_spin), 12.0);
  gtk_box_pack_start (GTK_BOX (toolbar), ui.radius_spin, FALSE, FALSE, 0);
  g_signal_connect (ui.radius_spin, "value-changed", G_CALLBACK (radius_changed), &ui);

  label = gtk_label_new ("Zoom (%):");
  gtk_box_pack_start (GTK_BOX (toolbar), label, FALSE, FALSE, 0);
  ui.zoom_spin = gtk_spin_button_new_with_range (25.0, 400.0, 25.0);
  gtk_spin_button_set_value (GTK_SPIN_BUTTON (ui.zoom_spin), 100.0);
  gtk_box_pack_start (GTK_BOX (toolbar), ui.zoom_spin, FALSE, FALSE, 0);
  g_signal_connect (ui.zoom_spin, "value-changed", G_CALLBACK (zoom_changed), &ui);

  ui.scrolled = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (ui.scrolled),
                                  GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
  gtk_box_pack_start (GTK_BOX (outer), ui.scrolled, TRUE, TRUE, 0);

  ui.area = gtk_drawing_area_new ();
  gtk_widget_set_size_request (ui.area, width, height);
  gtk_widget_add_events (ui.area, GDK_BUTTON_PRESS_MASK |
                         GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK |
                         GDK_LEAVE_NOTIFY_MASK);
  gtk_container_add (GTK_CONTAINER (ui.scrolled), ui.area);
  g_signal_connect (ui.area, "draw", G_CALLBACK (preview_draw), &ui);
  g_signal_connect (ui.area, "button-press-event", G_CALLBACK (mouse_press), &ui);
  g_signal_connect (ui.area, "motion-notify-event", G_CALLBACK (mouse_motion), &ui);
  g_signal_connect (ui.area, "button-release-event", G_CALLBACK (mouse_release), &ui);
  g_signal_connect (ui.area, "leave-notify-event", G_CALLBACK (mouse_leave), &ui);
  g_signal_connect (ui.window, "delete-event", G_CALLBACK (window_delete), &ui);

  label = gtk_label_new ("Pinte nesta prévia. As pinceladas são aplicadas à imagem aberta no GIMP.");
  gtk_box_pack_start (GTK_BOX (outer), label, FALSE, FALSE, 0);

  gtk_widget_show_all (ui.window);
  gtk_main ();

  if (ui.preview)
    g_object_unref (ui.preview);
  if (ui.selection_mask)
    g_bytes_unref (ui.selection_mask);
  gtk_widget_destroy (ui.window);
  return TRUE;
}

static gboolean
preview_draw (GtkWidget *widget, cairo_t *cr, gpointer data)
{
  BrushUi *ui = (BrushUi *) data;
  cairo_save (cr);
  cairo_scale (cr, ui->zoom, ui->zoom);
  gdk_cairo_set_source_pixbuf (cr, ui->preview, 0, 0);
  cairo_paint (cr);

  /*
   * Desenha uma borda pontilhada da máscara de seleção na prévia.
   * A máscara vem do canal de seleção real do GIMP, não de uma estimativa.
   */
  if (ui->selection_mask && ui->selection_width > 0 &&
      ui->selection_height > 0 && ui->selection_bpp > 0)
    {
      gsize mask_size = 0;
      const guchar *mask = g_bytes_get_data (ui->selection_mask, &mask_size);
      gint stride = ui->selection_width * ui->selection_bpp;
      gint x, y;

      for (y = 0; y < ui->selection_height; y++)
        for (x = 0; x < ui->selection_width; x++)
          {
            gint offset = y * stride + x * ui->selection_bpp;
            gboolean inside;
            gboolean edge = FALSE;

            if ((gsize) offset >= mask_size)
              continue;

            inside = mask[offset] >= 128;
            if (!inside)
              continue;

            if (x == 0 || y == 0 || x == ui->selection_width - 1 ||
                y == ui->selection_height - 1)
              edge = TRUE;
            else
              {
                gint left = offset - ui->selection_bpp;
                gint right = offset + ui->selection_bpp;
                gint up = offset - stride;
                gint down = offset + stride;
                edge = mask[left] < 128 || mask[right] < 128 ||
                       mask[up] < 128 || mask[down] < 128;
              }

            if (edge)
              {
                if (((x + y) & 1) == 0)
                  cairo_set_source_rgb (cr, 0.05, 0.05, 0.05);
                else
                  cairo_set_source_rgb (cr, 1.0, 1.0, 1.0);
                cairo_rectangle (cr, x, y, 1.0, 1.0);
                cairo_fill (cr);
              }
          }
    }

  /* Contorno do pincel: acompanha o raio real usado nas pinceladas. */
  if (ui->cursor_inside)
    {
      gdouble radius = gtk_spin_button_get_value (GTK_SPIN_BUTTON (ui->radius_spin));
      cairo_arc (cr, ui->cursor_x, ui->cursor_y, radius, 0, 2.0 * G_PI);
      cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 0.85);
      cairo_set_line_width (cr, 3.0 / ui->zoom);
      cairo_stroke_preserve (cr);
      cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 0.95);
      cairo_set_line_width (cr, 1.0 / ui->zoom);
      cairo_stroke (cr);
    }

  cairo_restore (cr);
  return FALSE;
}

static void
refresh_selection_mask (BrushUi *ui)
{
  GimpSelection *selection;
  GBytes *new_mask = NULL;
  gint width = gdk_pixbuf_get_width (ui->preview);
  gint height = gdk_pixbuf_get_height (ui->preview);
  gint actual_width = 0;
  gint actual_height = 0;
  gint bpp = 0;

  /* Sem seleção ativa, não há contorno para desenhar. */
  if (gimp_selection_is_empty (ui->image))
    {
      if (ui->selection_mask)
        {
          g_bytes_unref (ui->selection_mask);
          ui->selection_mask = NULL;
        }
      ui->selection_width = 0;
      ui->selection_height = 0;
      ui->selection_bpp = 0;
      return;
    }

  selection = gimp_image_get_selection (ui->image);
  if (selection)
    new_mask = gimp_drawable_get_thumbnail_data (GIMP_DRAWABLE (selection),
                                                  width, height,
                                                  &actual_width,
                                                  &actual_height,
                                                  &bpp);

  if (new_mask && actual_width > 0 && actual_height > 0 && bpp > 0)
    {
      if (ui->selection_mask)
        g_bytes_unref (ui->selection_mask);
      ui->selection_mask = new_mask;
      ui->selection_width = actual_width;
      ui->selection_height = actual_height;
      ui->selection_bpp = bpp;
    }
  else if (new_mask)
    g_bytes_unref (new_mask);
}

static void
zoom_changed (GtkSpinButton *spin, gpointer data)
{
  BrushUi *ui = (BrushUi *) data;
  gint width = gdk_pixbuf_get_width (ui->preview);
  gint height = gdk_pixbuf_get_height (ui->preview);

  ui->zoom = gtk_spin_button_get_value (spin) / 100.0;
  gtk_widget_set_size_request (ui->area,
                               (gint) ceil (width * ui->zoom),
                               (gint) ceil (height * ui->zoom));
  gtk_widget_queue_draw (ui->area);
}

static void
radius_changed (GtkSpinButton *spin, gpointer data)
{
  BrushUi *ui = (BrushUi *) data;
  if (ui->area)
    gtk_widget_queue_draw (ui->area);
}

static void
mode_changed (GtkComboBox *combo, gpointer data)
{
  BrushUi *ui = (BrushUi *) data;
  switch (gtk_combo_box_get_active (combo))
    {
    case 0: ui->operation = GIMP_CHANNEL_OP_REPLACE; break;
    case 1: ui->operation = GIMP_CHANNEL_OP_ADD; break;
    case 2: ui->operation = GIMP_CHANNEL_OP_SUBTRACT; break;
    case 3: ui->operation = GIMP_CHANNEL_OP_INTERSECT; break;
    default: ui->operation = GIMP_CHANNEL_OP_ADD; break;
    }
}

/*
 * Fallback público e confiável: cada dab é uma elipse combinada com a seleção
 * usando a operação escolhida. A elipse é circular no espaço da imagem.
 * TODO: implementar interpolação de dabs em espaçamento <= raio/3 para
 * eliminar lacunas em movimentos rápidos; a versão abaixo já interpola.
 */
static void
apply_dab (BrushUi *ui, gdouble x, gdouble y)
{
  gdouble radius = gtk_spin_button_get_value (GTK_SPIN_BUTTON (ui->radius_spin));
  gdouble sx = (gdouble) gimp_image_get_width (ui->image) /
               (gdouble) gdk_pixbuf_get_width (ui->preview);
  gdouble sy = (gdouble) gimp_image_get_height (ui->image) /
               (gdouble) gdk_pixbuf_get_height (ui->preview);
  gdouble ix = x * sx;
  gdouble iy = y * sy;
  gdouble rx = radius * sx;
  gdouble ry = radius * sy;

  /* Converte coordenadas da miniatura para pixels reais da imagem. */
  gimp_image_select_ellipse (ui->image, ui->operation,
                             ix - rx, iy - ry, rx * 2.0, ry * 2.0);
}

static gboolean
mouse_press (GtkWidget *widget, GdkEventButton *event, gpointer data)
{
  BrushUi *ui = (BrushUi *) data;
  if (event->button != 1) return FALSE;
  ui->drawing = TRUE;
  ui->cursor_inside = TRUE;
  ui->cursor_x = event->x / ui->zoom;
  ui->cursor_y = event->y / ui->zoom;
  ui->last_x = ui->cursor_x;
  ui->last_y = ui->cursor_y;
  apply_dab (ui, ui->last_x, ui->last_y);
  refresh_selection_mask (ui);
  gtk_widget_queue_draw (ui->area);
  return TRUE;
}

static gboolean
mouse_motion (GtkWidget *widget, GdkEventMotion *event, gpointer data)
{
  BrushUi *ui = (BrushUi *) data;
  gdouble x, y, dx, dy, distance, radius, step;
  gint i, count;

  ui->cursor_inside = TRUE;
  x = event->x / ui->zoom;
  y = event->y / ui->zoom;
  ui->cursor_x = x;
  ui->cursor_y = y;
  gtk_widget_queue_draw (ui->area);
  if (!ui->drawing) return TRUE;
  dx = x - ui->last_x;
  dy = y - ui->last_y;
  distance = hypot (dx, dy);
  radius = gtk_spin_button_get_value (GTK_SPIN_BUTTON (ui->radius_spin));
  step = MAX (1.0, radius * 0.35);
  count = MAX (1, (gint) ceil (distance / step));

  for (i = 1; i <= count; i++)
    apply_dab (ui, ui->last_x + dx * i / count,
               ui->last_y + dy * i / count);

  ui->last_x = x;
  ui->last_y = y;
  refresh_selection_mask (ui);
  gtk_widget_queue_draw (ui->area);
  return TRUE;
}

static gboolean
mouse_release (GtkWidget *widget, GdkEventButton *event, gpointer data)
{
  BrushUi *ui = (BrushUi *) data;
  if (event->button == 1) ui->drawing = FALSE;
  return TRUE;
}

static gboolean
mouse_leave (GtkWidget *widget, GdkEventCrossing *event, gpointer data)
{
  BrushUi *ui = (BrushUi *) data;
  if (!ui->drawing)
    {
      ui->cursor_inside = FALSE;
      gtk_widget_queue_draw (ui->area);
    }
  return FALSE;
}

static gboolean
window_delete (GtkWidget *widget, GdkEvent *event, gpointer data)
{
  gtk_main_quit ();
  return FALSE;
}

/*
 * Coração paramétrico. A seleção atual é salva como canal temporário; a
 * seleção passa a ser a interseção entre seleção original e coração.
 * O preenchimento usa foreground vermelho. Por fim restaura a seleção.
 *
 * TODO de validação: conferir a assinatura de gimp_selection_save() e a
 * inserção/remoção do canal temporário na versão exata do SDK.
 */
static GimpValueArray *
heart_run (GimpProcedure *procedure,
           GimpRunMode run_mode,
           GimpImage *image,
           GimpDrawable **drawables,
           GimpProcedureConfig *config,
           gpointer run_data)
{
  GimpDrawable *drawable = (drawables && drawables[0]) ? drawables[0] : NULL;
  GimpChannel *saved = NULL;
  GeglColor *red = NULL;
  gdouble pts[2 * 120];
  gint i, n = 120;
  gdouble cx, cy, sx, sy;
  gboolean ok = FALSE;
  GimpPDBStatusType status = GIMP_PDB_EXECUTION_ERROR;

  if (!image || !drawable)
    return gimp_procedure_new_return_values (procedure, status, NULL);

  cx = gimp_image_get_width (image) * 0.5;
  cy = gimp_image_get_height (image) * 0.5;
  sx = gimp_image_get_width (image) * 0.12;
  sy = gimp_image_get_height (image) * 0.12;

  /* Salva a máscara original para restaurá-la sem perda. */
  saved = gimp_selection_save (image);
  if (!saved)
    goto cleanup;

  for (i = 0; i < n; i++)
    {
      gdouble t = (2.0 * G_PI * i) / n;
      gdouble hx = 16.0 * pow (sin (t), 3.0);
      gdouble hy = 13.0 * cos (t) - 5.0 * cos (2.0 * t)
                   - 2.0 * cos (3.0 * t) - cos (4.0 * t);
      pts[2 * i]     = cx + hx * sx / 32.0;
      pts[2 * i + 1] = cy - hy * sy / 30.0;
    }

  /* INTERSECT mantém somente a região comum ao coração e à seleção original. */
  if (!gimp_image_select_polygon (image, GIMP_CHANNEL_OP_INTERSECT, n, pts))
    goto cleanup;

  red = gegl_color_new ("rgb(1.0, 0.0, 0.0)");
  if (red)
    {
      gimp_context_set_foreground (red);
      ok = gimp_drawable_edit_fill (drawable, GIMP_FILL_FOREGROUND);
      g_object_unref (red);
      red = NULL;
    }

cleanup:
  if (red)
    g_object_unref (red);
  if (saved)
    {
      /* A seleção salva é restaurada como substituição. */
      gimp_image_select_item (image, GIMP_CHANNEL_OP_REPLACE, GIMP_ITEM (saved));
      gimp_image_remove_channel (image, saved);
      g_object_unref (saved);
    }

  if (ok) status = GIMP_PDB_SUCCESS;
  return gimp_procedure_new_return_values (procedure, status, NULL);
}
