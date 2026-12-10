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
 *
 * VERSÃO v2 (2026-12-07, revisão do arquivo da outra IA):
 * - Corrigido Substituir/Interseção POR TRAÇO (antes, cada dab fazia
 *   REPLACE/INTERSECT sozinho: em Substituir, só a última pincelada
 *   ficava; em Interseção, o traço encolhia a cada dab). Agora
 *   Substituir limpa a seleção no início do traço e soma os dabs;
 *   Interseção salva a seleção no início do traço e, a cada dab,
 *   soma o dab e faz INTERSECT com a seleção salva.
 * - CORRECAO 2026-12-07: gimp_ui_init() no GIMP 3.2 recebe UM
 *   argumento so (prog_name), como mostra o header instalado
 *   (libgimp/gimpui.h:61). A versao original com 1 argumento estava
 *   certa; uma "correcao" anterior para 2 argumentos estava errada
 *   e foi desfeita.
 * - Procedimentos com image_types "*" e sensitivity DRAWABLE.
 * - Undo group da sessão inteira do diálogo (um Ctrl+Z desfaz tudo).
 * - Zoom até 1000% (antes, 400%).
 * - selecao_run respeita run_mode (não abre diálogo em batch).
 *
 * VERSÃO v3 (2026-12-07, a pedido do Fabricio):
 * - REMOVIDO o procedimento "Pintar coração vermelho na seleção"
 *   (plug-in-selecao-coracao): o plugin agora só tem o pincel.
 * - Contorno pontilhado ANIMADO ("marching ants"): um timer de
 *   120 ms avança a fase do pontilhado e redesenha a prévia, em
 *   vez do pontilhado estático preto/branco anterior.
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
  /* Animação do contorno pontilhado ("marching ants"). */
  guint            ants_timer;    /* id do timer g_timeout_add */
  gint             ants_phase;    /* fase atual do pontilhado (0..3) */
  /* Estado do traço atual (para Substituir/Interseção por traço). */
  GimpChannel     *stroke_saved;   /* seleção original, em Interseção */
  gboolean         stroke_started;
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
static gboolean        ants_tick (gpointer data);
static void            apply_dab (BrushUi *ui, gdouble x, gdouble y);
static void            mode_changed (GtkComboBox *combo, gpointer data);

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
  return list;
}

static GimpProcedure *
selecao_create_procedure (GimpPlugIn *plug_in, const gchar *name)
{
  GimpProcedure *procedure;

  procedure = gimp_image_procedure_new (plug_in, name,
                                        GIMP_PDB_PROC_TYPE_PLUGIN,
                                        selecao_run, NULL, NULL);
  gimp_procedure_set_image_types (procedure, "*");
  gimp_procedure_set_sensitivity_mask (procedure,
                                       GIMP_PROCEDURE_SENSITIVE_DRAWABLE);
  gimp_procedure_set_menu_label (procedure, "Pincel de seleção (janela auxiliar)");
  gimp_procedure_add_menu_path (procedure, "<Image>/Tools/Selection Tools");
  gimp_procedure_set_documentation (procedure,
    "Abre um pincel de seleção em uma janela auxiliar.",
    "Pinta a seleção com Replace/Add/Subtract/Intersect local à janela.",
    name);
  gimp_procedure_set_attribution (procedure, "Autor", "Autor", "2026");
  return procedure;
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

  /* O pincel é interativo: em batch não há diálogo para abrir. */
  if (run_mode == GIMP_RUN_NONINTERACTIVE)
    return gimp_procedure_new_return_values (procedure, status, NULL);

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
  ui.zoom_spin = gtk_spin_button_new_with_range (25.0, 1000.0, 25.0);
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

  /* Contorno pontilhado animado ("marching ants"): o timer avança
   * a fase do pontilhado e redesenha a prévia ~8x por segundo. */
  ui.ants_timer = g_timeout_add (120, ants_tick, &ui);

  /* Uma sessão = um passo de undo: um Ctrl+Z desfaz todas as
   * pinceladas da janela, em vez de uma por dab. */
  gimp_image_undo_group_start (image);
  gtk_main ();
  if (ui.ants_timer)
    g_source_remove (ui.ants_timer);
  gimp_image_undo_group_end (image);
  gimp_displays_flush ();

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
                /* "Marching ants": o padrão 2 pretos / 2 brancos
                 * desliza ao longo da borda conforme ants_phase
                 * avança a cada tick do timer. */
                if (((x + y + ui->ants_phase) % 4) < 2)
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

/* Timer das "marching ants": avança a fase do pontilhado e
 * redesenha a prévia. Só redesenha quando há seleção para animar. */
static gboolean
ants_tick (gpointer data)
{
  BrushUi *ui = (BrushUi *) data;
  ui->ants_phase = (ui->ants_phase + 1) % 4;
  if (ui->area && ui->selection_mask)
    gtk_widget_queue_draw (ui->area);
  return G_SOURCE_CONTINUE;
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
 * Cada dab é uma elipse combinada com a seleção. A elipse é circular
 * no espaço da imagem.
 *
 * Substituir e Interseção são POR TRAÇO, não por dab (v2):
 * - Substituir: a seleção foi limpa no mouse_press; aqui o dab soma.
 * - Interseção: o dab soma e, em seguida, a seleção é intersectada
 *   com a seleção salva no mouse_press. Resultado do traço:
 *   original ∩ (união dos dabs). Sem isso, cada dab faria INTERSECT
 *   sozinho e o traço encolheria a cada pincelada.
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
  GimpChannelOps op = ui->operation;

  if (op == GIMP_CHANNEL_OP_REPLACE || op == GIMP_CHANNEL_OP_INTERSECT)
    op = GIMP_CHANNEL_OP_ADD; /* o modo real é aplicado no traço */

  /* Converte coordenadas da miniatura para pixels reais da imagem. */
  gimp_image_select_ellipse (ui->image, op,
                             ix - rx, iy - ry, rx * 2.0, ry * 2.0);

  if (ui->operation == GIMP_CHANNEL_OP_INTERSECT && ui->stroke_saved)
    gimp_image_select_item (ui->image, GIMP_CHANNEL_OP_INTERSECT,
                            GIMP_ITEM (ui->stroke_saved));
}

/* Limpa a seleção inteira (usado no início de um traço Substituir). */
static void
clear_selection (BrushUi *ui)
{
  gimp_image_select_rectangle (ui->image, GIMP_CHANNEL_OP_SUBTRACT,
                               0, 0,
                               gimp_image_get_width (ui->image),
                               gimp_image_get_height (ui->image));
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
  ui->stroke_started = TRUE;
  if (ui->operation == GIMP_CHANNEL_OP_REPLACE)
    clear_selection (ui);
  else if (ui->operation == GIMP_CHANNEL_OP_INTERSECT)
    ui->stroke_saved = gimp_selection_save (ui->image);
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
  if (event->button != 1)
    return TRUE;
  ui->drawing = FALSE;
  ui->stroke_started = FALSE;
  if (ui->stroke_saved)
    {
      gimp_image_remove_channel (ui->image, ui->stroke_saved);
      ui->stroke_saved = NULL;
    }
  gimp_displays_flush ();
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
  /* TRUE: impede o GTK de destruir a janela aqui; selecao_dialog()
   * a destroi uma unica vez depois do gtk_main(). Com FALSE, o GTK
   * destruia e o gtk_widget_destroy() de selecao_dialog() acertava
   * um widget morto (Gtk-CRITICAL no log, inofensivo mas barulhento). */
  return TRUE;
}
