/* ==========================================================================
 *  selecao-avancada.c -- Plugin de Selecao Avancada para GIMP 3.2.6
 *  ==========================================================================
 *  PARTE A -- O QUE REALMENTE COMPILA E INSTALA COM gimptool-3.2
 *  --------------------------------------------------------------------------
 *  Este arquivo e um plugin libgimp legitimo (GimpPlugIn + GimpImageProcedure).
 *  Ele instala com:
 *
 *      gimptool-3.2 --install selecao-avancada.c
 *
 *  e aparece em <Image>/Tools/Selection Tools.
 *
 *  LEIA ANTES DE USAR -- limite honesto da arquitetura pedida:
 *  --------------------------------------------------------------------------
 *  Plugins do GIMP sao processos externos que falam com o nucleo via PDB
 *  (libgimp). Eles NAO podem:
 *    - herdar de GimpSelectionTool / GimpTool / GimpDrawTool;
 *    - registrar uma ferramenta nova na caixa de ferramentas;
 *    - receber eventos de mouse do canvas do GIMP;
 *    - mudar o modo (Add/Subtract) das ferramentas nativas
 *      (Retangulo, Livre, Varinha) -- o modo delas vive nas
 *      GimpSelectionOptions de cada ferramenta, e ja existe na barra de
 *      opcoes como Mode: Replace / Add / Subtract / Intersect.
 *
 *  GimpSelectionTool vive em app/tools/gimpselectiontool.c, dentro do
 *  codigo-fonte do proprio GIMP. A ferramenta customizada pedida, com
 *  button_press / motion / button_release no canvas, so existe como
 *  codigo do nucleo -- veja a PARTE B (gimpselectionbrushtool.c/h),
 *  que e um esqueleto para o source tree do GIMP, e NAO compila com
 *  gimptool.
 *
 *  ATUALIZACAO (2026-12-07): o GIMP JA TEM, para cada ferramenta de
 *  selecao, um botao "Modo" nas opcoes da ferramenta (Substituir /
 *  Adicionar / Subtrair / Interseccao). Por isso NAO ha mais botao
 *  global nem toggle Adicionar/Subtrair neste plugin. O pincel usa
 *  o Modo nativo: na Parte B, lendo options->operation; na Parte A,
 *  com um seletor de Modo na janela do plugin com as MESMAS 4
 *  opcoes do GIMP -- esse seletor vale so para a janela do plugin,
 *  nao e global e nao muda as outras ferramentas.
 *
 *  O que este plugin FAZ, dentro do que a API publica permite:
 *    1. Procedimento "Pincel de Selecao (Avancado)": abre uma janela
 *       propria com um preview da imagem, onde voce pinta a mascara de
 *       selecao com o mouse (button_press / motion / button_release
 *       no GtkDrawingArea do plugin), com um seletor de Modo com as
 *       mesmas 4 opcoes do GIMP (Substituir / Adicionar / Subtrair /
 *       Interseccao). Cada pincelada e aplicada a selecao real via
 *       GEGL (buffer do canal de selecao) -- com fallback para
 *       gimp_image_select_ellipse() por pincelada, com o
 *       GimpChannelOps correspondente ao Modo escolhido.
 *    2. Procedimento "Pintar Coracao na Selecao": desenha um coracao
 *       vermelho (poligono parametrico) contido na selecao atual,
 *       usando gimp_image_select_polygon() com INTERSECT e depois
 *       gimp_drawable_edit_fill() com o foreground vermelho.
 *
 *  APIs usadas (GIMP 3.0, validas para a serie 3.* / 3.2):
 *    - GimpPlugIn, GimpImageProcedure, GIMP_MAIN()
 *    - gimp_image_select_ellipse / _polygon / _item
 *    - GimpChannelOps: GIMP_CHANNEL_OP_ADD / SUBTRACT / REPLACE /
 *      INTERSECT
 *    - gimp_drawable_get_buffer() + GeglBuffer (gegl_buffer_set/get)
 *    - GTK 3 (GtkComboBoxText, GtkDrawingArea, GtkSpinButton)
 *
 *  Referencias:
 *    - https://developer.gimp.org/api/3.0/libgimp/class.PlugIn.html
 *    - https://developer.gimp.org/api/3.0/libgimp/enum.ChannelOps.html
 *    - https://developer.gimp.org/api/3.0/libgimp/method.Image.select_ellipse.html
 *    - docs.gimp.org/3.2/en/gimp-scripting.html (gimptool-3.2 --install)
 *
 *  NOTA: este codigo NAO foi compilado nesta maquina (aqui nao ha o SDK
 *  do GIMP 3.2 instalado: sem gimp-3.0.pc, gegl-0.4.pc nem gtk+-3.0.pc).
 *  Compile na maquina com o GIMP 3.2.6 + SDK, com o comando acima, e
 *  corrija qualquer assinatura que tenha mudado entre 3.0 e 3.2.6
 *  consultando a referencia da API instalada.
 * ==========================================================================
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <gegl.h>
#include <gtk/gtk.h>

#include <libgimp/gimp.h>
#include <libgimp/gimpui.h>

/* ------------------------------------------------------------------ */
/*  Constantes                                                        */
/* ------------------------------------------------------------------ */

#define PLUG_IN_PROC_BRUSH  "plug-in-selecao-avancada-pincel"
#define PLUG_IN_PROC_HEART  "plug-in-selecao-avancada-coracao"
#define PLUG_IN_BINARY      "selecao-avancada"
#define PLUG_IN_ROLE        "gimp-selecao-avancada"

#define PREVIEW_MAX_W  900
#define PREVIEW_MAX_H  650

/* ------------------------------------------------------------------ */
/*  Estado da sessao do pincel (o Modo e o "modo" nativo do GIMP)  */
/*  + start_x/start_y do enunciado, mas dentro do plugin)            */
/* ------------------------------------------------------------------ */

typedef struct
{
  GimpImage    *image;          /* imagem ativa (proxy libgimp)          */
  GimpDrawable *drawable;       /* camada ativa                          */
  /* Modo nativo do GIMP (igual ao botao "Modo" das ferramentas de
   * selecao): REPLACE / ADD / SUBTRACT / INTERSECT. Vale so para
   * esta janela do plugin -- nao e um botao global. */
  GimpChannelOps modo;
  gboolean      primeira_do_traco; /* TRUE na 1a. pincelada do traco  */
  gboolean      pintando;       /* TRUE entre button_press e release     */
  gdouble       start_x;        /* ponto inicial do traco (img, px)      */
  gdouble       start_y;
  gdouble       last_x;         /* ultimo ponto aplicado (img, px)       */
  gdouble       last_y;
  gdouble       raio;           /* raio do pincel em pixels da imagem    */
  gdouble       escala;         /* preview -> imagem                     */
  gint          off_x, off_y;   /* offset do preview centralizado        */
  gint          prev_w, prev_h; /* tamanho do widget de preview          */
  GeglBuffer   *preview_buf;    /* copia RGB da camada p/ o preview      */
  gint          img_w, img_h;
  GtkWidget    *area;           /* GtkDrawingArea do preview             */
  GtkWidget    *modo_label;     /* rotulo "Adicionando / Subtraindo"     */
  GtkWidget    *status_label;   /* contador de pinceladas                */
  gint          tracos;         /* n. de pinceladas aplicadas            */
} BrushState;

static BrushState brush_state;

/* ------------------------------------------------------------------ */
/*  Util: operacao atual a partir do Modo                            */
/* ------------------------------------------------------------------ */

static GimpChannelOps
brush_get_op (void)
{
  return brush_state.modo;
}

static const gchar *
brush_modo_nome (void)
{
  switch (brush_state.modo)
    {
    case GIMP_CHANNEL_OP_REPLACE:   return "SUBSTITUIR";
    case GIMP_CHANNEL_OP_ADD:       return "ADICIONAR";
    case GIMP_CHANNEL_OP_SUBTRACT:  return "SUBTRAIR";
    case GIMP_CHANNEL_OP_INTERSECT: return "INTERSECAO";
    default:                        return "?";
    }
}

/* Substituir: limpa a selecao no inicio do traco (a 1a. pincelada
 * passa a somar sobre uma mascara vazia). Via GEGL, e via
 * gimp_image_select_rectangle() com SUBTRACT no fallback. */
static void
brush_clear_selection (void)
{
  GimpChannel *selection = gimp_image_get_selection (brush_state.image);
  GeglBuffer *sel_buf = selection
    ? gimp_drawable_get_buffer (GIMP_DRAWABLE (selection)) : NULL;
  GeglRectangle rect;

  if (sel_buf)
    {
      gfloat *zeros = g_new0 (gfloat,
                              (gsize) brush_state.img_w * brush_state.img_h);
      gegl_rectangle_set (&rect, 0, 0, brush_state.img_w, brush_state.img_h);
      gegl_buffer_set (sel_buf, &rect, 0, "Y float", zeros,
                       GEGL_AUTO_ROWSTRIDE);
      gegl_buffer_flush (sel_buf);
      g_free (zeros);
    }
  else
    {
      gimp_image_select_rectangle (brush_state.image,
                                   GIMP_CHANNEL_OP_SUBTRACT,
                                   0, 0, brush_state.img_w, brush_state.img_h);
    }
}

/* ------------------------------------------------------------------ */
/*  GEGL: aplica UMA pincelada circular na mascara de selecao        */
/*  ------------------------------------------------------------------ */
/*  Caminho rapido: escreve direto no buffer do canal de selecao     */
/*  (formato "Y float", 0.0 = fora, 1.0 = dentro). A pincelada e um  */
/*  disco solido com borda suavizada (falloff de 2 px).              */
/*  Se o buffer nao estiver disponivel, o chamador usa o fallback    */
/*  gimp_image_select_ellipse() (veja brush_apply_dab()).            */
/* ------------------------------------------------------------------ */

static gboolean
brush_apply_dab_gegl (gdouble cx, gdouble cy)
{
  GimpChannel *selection;
  GeglBuffer  *sel_buf;
  GeglRectangle rect;
  gint r = (gint) ceil (brush_state.raio);
  gint x0 = (gint) floor (cx) - r;
  gint y0 = (gint) floor (cy) - r;
  gint w  = 2 * r + 1;
  gint h  = 2 * r + 1;
  gfloat *data;
  gint x, y;

  selection = gimp_image_get_selection (brush_state.image);
  if (! selection)
    return FALSE;

  sel_buf = gimp_drawable_get_buffer (GIMP_DRAWABLE (selection));
  if (! sel_buf)
    return FALSE;

  /* Corta o retangulo para dentro da imagem. */
  if (x0 < 0) { w += x0; x0 = 0; }
  if (y0 < 0) { h += y0; y0 = 0; }
  if (x0 + w > brush_state.img_w) w = brush_state.img_w - x0;
  if (y0 + h > brush_state.img_h) h = brush_state.img_h - y0;
  if (w <= 0 || h <= 0)
    return TRUE; /* fora da imagem: nada a fazer */

  gegl_rectangle_set (&rect, x0, y0, w, h);

  data = g_new0 (gfloat, (gsize) w * h);

  /* Le a mascara atual, para somar/subtrair sem apagar o resto. */
  gegl_buffer_get (sel_buf, &rect, 1.0, "Y float", data,
                   GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);

  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++)
      {
        gdouble dx = (x0 + x + 0.5) - cx;
        gdouble dy = (y0 + y + 0.5) - cy;
        gdouble d  = sqrt (dx * dx + dy * dy);
        gdouble a; /* cobertura do disco: 1 dentro, 0 fora, rampa na borda */

        if (d <= brush_state.raio - 2.0)
          a = 1.0;
        else if (d >= brush_state.raio)
          a = 0.0;
        else
          a = (brush_state.raio - d) / 2.0;

        if (a > 0.0)
          {
            gfloat *p = &data[(gsize) y * w + x];
            switch (brush_state.modo)
              {
              case GIMP_CHANNEL_OP_ADD:
              case GIMP_CHANNEL_OP_REPLACE: /* apos limpar, soma */
                *p = MAX (*p, (gfloat) a);
                break;
              case GIMP_CHANNEL_OP_SUBTRACT:
                *p = MIN (*p, (gfloat) (1.0 - a));
                break;
              case GIMP_CHANNEL_OP_INTERSECT:
                /* So fica o que ja estava selecionado E esta no disco. */
                *p = *p * (gfloat) a;
                break;
              default:
                break;
              }
          }
      }

  gegl_buffer_set (sel_buf, &rect, 0, "Y float", data,
                   GEGL_AUTO_ROWSTRIDE);
  gegl_buffer_flush (sel_buf);
  g_free (data);

  gimp_drawable_update (GIMP_DRAWABLE (selection), x0, y0, w, h);
  return TRUE;
}

/* Fallback PDB: uma elipse por pincelada, exatamente como o enunciado
 * descreve ("aplica gimp_image_select_* com ADD ou SUBTRACT").
 * Mais lento, mas nao depende do buffer GEGL. */
static void
brush_apply_dab_pdb (gdouble cx, gdouble cy)
{
  gimp_image_select_ellipse (brush_state.image,
                             brush_get_op (),
                             cx - brush_state.raio,
                             cy - brush_state.raio,
                             2.0 * brush_state.raio,
                             2.0 * brush_state.raio);
}

static void
brush_apply_dab (gdouble cx, gdouble cy)
{
  if (brush_state.modo == GIMP_CHANNEL_OP_REPLACE &&
      brush_state.primeira_do_traco)
    brush_clear_selection ();
  brush_state.primeira_do_traco = FALSE;

  if (! brush_apply_dab_gegl (cx, cy))
    brush_apply_dab_pdb (cx, cy);
}

/* Interpola pinceladas entre dois pontos, para o traco nao ficar
 * "pontilhado" quando o mouse se move rapido. */
static void
brush_apply_stroke (gdouble x0, gdouble y0, gdouble x1, gdouble y1)
{
  gdouble dx = x1 - x0, dy = y1 - y0;
  gdouble dist = sqrt (dx * dx + dy * dy);
  gdouble passo = MAX (1.0, brush_state.raio * 0.5);
  gint n = (gint) ceil (dist / passo);
  gint i;

  if (n < 1) n = 1;
  for (i = 0; i <= n; i++)
    {
      gdouble t = (gdouble) i / (gdouble) n;
      brush_apply_dab (x0 + dx * t, y0 + dy * t);
    }
  brush_state.tracos++;
}

/* ------------------------------------------------------------------ */
/*  Preview: converte coordenadas do widget -> coordenadas da imagem */
/* ------------------------------------------------------------------ */

static gboolean
preview_to_image (gdouble wx, gdouble wy, gdouble *ix, gdouble *iy)
{
  gdouble px = (wx - brush_state.off_x) / brush_state.escala;
  gdouble py = (wy - brush_state.off_y) / brush_state.escala;

  if (px < 0 || py < 0 || px >= brush_state.img_w || py >= brush_state.img_h)
    return FALSE;

  *ix = px;
  *iy = py;
  return TRUE;
}

/* ------------------------------------------------------------------ */
/*  Eventos de mouse do GtkDrawingArea (o equivalente, no plugin,    */
/*  aos button_press / motion / button_release da ferramenta)        */
/* ------------------------------------------------------------------ */

static gboolean
on_preview_button_press (GtkWidget *widget,
                         GdkEventButton *event,
                         gpointer data)
{
  gdouble ix, iy;

  if (event->button != 1)
    return FALSE;
  if (! preview_to_image (event->x, event->y, &ix, &iy))
    return FALSE;

  /* button_press: inicia o traco, guarda o ponto inicial. */
  brush_state.pintando = TRUE;
  brush_state.primeira_do_traco = TRUE;
  brush_state.start_x  = ix;
  brush_state.start_y  = iy;
  brush_state.last_x   = ix;
  brush_state.last_y   = iy;

  brush_apply_dab (ix, iy);
  gtk_widget_queue_draw (widget);
  return TRUE;
}

static gboolean
on_preview_motion (GtkWidget *widget,
                   GdkEventMotion *event,
                   gpointer data)
{
  gdouble ix, iy;

  if (! brush_state.pintando)
    return FALSE;
  if (! preview_to_image (event->x, event->y, &ix, &iy))
    return FALSE;

  /* motion: aplica o traco do ultimo ponto ate o ponto atual,
   * com a operacao do Modo escolhido. */
  brush_apply_stroke (brush_state.last_x, brush_state.last_y, ix, iy);
  brush_state.last_x = ix;
  brush_state.last_y = iy;

  gtk_widget_queue_draw (widget);
  return TRUE;
}

static gboolean
on_preview_button_release (GtkWidget *widget,
                           GdkEventButton *event,
                           gpointer data)
{
  gchar *txt;

  if (event->button != 1 || ! brush_state.pintando)
    return FALSE;

  /* button_release: finaliza o traco e atualiza a interface. */
  brush_state.pintando = FALSE;

  txt = g_strdup_printf ("Pinceladas aplicadas: %d  |  Modo: %s",
                         brush_state.tracos,
                         brush_modo_nome ());
  gtk_label_set_text (GTK_LABEL (brush_state.status_label), txt);
  g_free (txt);

  gimp_displays_flush ();
  gtk_widget_queue_draw (widget);
  return TRUE;
}

/* Callback do spin de raio (C puro: sem lambda -- lambdas nao existem
 * em C e nao compilariam com gimptool). */
static void
on_raio_changed (GtkSpinButton *spin, gpointer data)
{
  brush_state.raio = gtk_spin_button_get_value (spin);
}

/* Desenha o preview: imagem + overlay azul translucido da selecao.
 * Usa cairo_image_surface_create() (stride alinhado, devolvido por
 * cairo_format_stride_for_width) em vez de create_for_data() com
 * stride img_w*3, que estaria errado quando img_w*3 nao e multiplo
 * de 4. O overlay e uma segunda superficie ARGB32, montada pixel a
 * pixel a partir da mascara -- bem mais rapido que um retangulo
 * cairo por pixel selecionado. */
static gboolean
on_preview_draw (GtkWidget *widget, cairo_t *cr, gpointer data)
{
  gint w, h;
  cairo_surface_t *surface, *overlay;
  GimpChannel *selection;
  GeglBuffer *sel_buf;
  GeglRectangle rect;
  gint x, y;

  w = gtk_widget_get_allocated_width (widget);
  h = gtk_widget_get_allocated_height (widget);
  brush_state.prev_w = w;
  brush_state.prev_h = h;

  /* Fundo cinza. */
  cairo_set_source_rgb (cr, 0.15, 0.15, 0.15);
  cairo_paint (cr);

  if (! brush_state.preview_buf)
    return FALSE;

  gegl_rectangle_set (&rect, 0, 0, brush_state.img_w, brush_state.img_h);

  /* ARGB32 + formato babl "B'G'R'A u8": e o layout nativo do cairo
   * em little-endian. Usar "R'G'B' u8" aqui trocaria vermelho/azul. */
  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                        brush_state.img_w,
                                        brush_state.img_h);
  gegl_buffer_get (brush_state.preview_buf, &rect, 1.0,
                   "B'G'R'A u8",
                   cairo_image_surface_get_data (surface),
                   cairo_format_stride_for_width (CAIRO_FORMAT_ARGB32,
                                                  brush_state.img_w),
                   GEGL_ABYSS_NONE);
  cairo_surface_mark_dirty (surface);

  cairo_save (cr);
  cairo_translate (cr, brush_state.off_x, brush_state.off_y);
  cairo_scale (cr, brush_state.escala, brush_state.escala);
  cairo_set_source_surface (cr, surface, 0, 0);
  cairo_paint (cr);

  /* Overlay da selecao: azul (0, 160, 255), alfa = mascara * 0.35. */
  selection = gimp_image_get_selection (brush_state.image);
  sel_buf = selection ? gimp_drawable_get_buffer (GIMP_DRAWABLE (selection))
                      : NULL;
  if (sel_buf)
    {
      gfloat *mask = g_new (gfloat,
                            (gsize) brush_state.img_w * brush_state.img_h);
      gint stride = cairo_format_stride_for_width (CAIRO_FORMAT_ARGB32,
                                                   brush_state.img_w);
      guchar *odata;
      gegl_buffer_get (sel_buf, &rect, 1.0, "Y float", mask,
                       GEGL_AUTO_ROWSTRIDE, GEGL_ABYSS_NONE);
      overlay = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                            brush_state.img_w,
                                            brush_state.img_h);
      odata = cairo_image_surface_get_data (overlay);
      for (y = 0; y < brush_state.img_h; y++)
        for (x = 0; x < brush_state.img_w; x++)
          {
            gfloat m = mask[(gsize) y * brush_state.img_w + x];
            guint32 *p = (guint32 *) (odata + (gsize) y * stride + x * 4);
            if (m > 0.01)
              *p = ((guint32) (m * 0.35 * 255) << 24) |
                   (160 << 8) | 255; /* ARGB: A, R=0, G=160, B=255 */
            else
              *p = 0;
          }
      g_free (mask);
      cairo_surface_mark_dirty (overlay);
      cairo_set_source_surface (cr, overlay, 0, 0);
      cairo_paint (cr);
      cairo_surface_destroy (overlay);
    }
  cairo_restore (cr);

  cairo_surface_destroy (surface);
  return FALSE;
}

/* Seletor de Modo da janela do plugin: as MESMAS 4 opcoes do botao
 * "Modo" do GIMP. O sinal "changed" atualiza brush_state.modo, que
 * e lido por todos os tracos (button_press / motion) da sessao.
 * Este seletor vale SO para esta janela -- nao e um botao global e
 * nao muda o Modo das outras ferramentas de selecao. */
static void
on_modo_changed (GtkComboBox *combo, gpointer data)
{
  const gchar *id = gtk_combo_box_get_active_id (combo);
  gchar *txt;

  if (! id)
    return;
  if (g_strcmp0 (id, "replace") == 0)
    brush_state.modo = GIMP_CHANNEL_OP_REPLACE;
  else if (g_strcmp0 (id, "add") == 0)
    brush_state.modo = GIMP_CHANNEL_OP_ADD;
  else if (g_strcmp0 (id, "subtract") == 0)
    brush_state.modo = GIMP_CHANNEL_OP_SUBTRACT;
  else if (g_strcmp0 (id, "intersect") == 0)
    brush_state.modo = GIMP_CHANNEL_OP_INTERSECT;

  txt = g_strdup_printf ("Modo: %s  (igual ao botao Modo do GIMP)",
                         brush_modo_nome ());
  gtk_label_set_text (GTK_LABEL (brush_state.modo_label), txt);
  g_free (txt);
}

/* ------------------------------------------------------------------ */
/*  Dialogo do pincel (GTK 3)                                        */
/* ------------------------------------------------------------------ */

static gboolean
run_brush_dialog (GimpImage *image, GimpDrawable *drawable)
{
  GtkWidget *dialog, *vbox, *combo, *hbox, *label, *spin, *button;
  GtkWidget *scroll, *area;
  GeglBuffer *buf;
  gint img_w, img_h;
  gdouble escala;

  img_w = gimp_image_get_width (image);
  img_h = gimp_image_get_height (image);

  memset (&brush_state, 0, sizeof (brush_state));
  brush_state.image          = image;
  brush_state.drawable       = drawable;
  brush_state.modo = GIMP_CHANNEL_OP_ADD; /* comeca em Adicionar */
  brush_state.raio           = 20.0;
  brush_state.img_w          = img_w;
  brush_state.img_h          = img_h;

  escala = MIN ((gdouble) PREVIEW_MAX_W / img_w,
                (gdouble) PREVIEW_MAX_H / img_h);
  if (escala > 1.0) escala = 1.0;
  brush_state.escala = escala;
  brush_state.off_x  = (gint) ((PREVIEW_MAX_W - img_w * escala) / 2);
  brush_state.off_y  = (gint) ((PREVIEW_MAX_H - img_h * escala) / 2);

  buf = gimp_drawable_get_buffer (drawable);
  brush_state.preview_buf = buf ? g_object_ref (buf) : NULL;

  gimp_ui_init (PLUG_IN_BINARY);

  dialog = gtk_dialog_new_with_buttons (
             "Pincel de Selecao (Avancado)",
             NULL, GTK_DIALOG_MODAL,
             "_Aplicar e fechar", GTK_RESPONSE_OK,
             "_Cancelar",         GTK_RESPONSE_CANCEL,
             NULL);
  gtk_window_set_default_size (GTK_WINDOW (dialog),
                               PREVIEW_MAX_W + 40, PREVIEW_MAX_H + 140);
  vbox = gtk_dialog_get_content_area (GTK_DIALOG (dialog));

  /* --- Seletor de Modo (igual ao do GIMP, so vale nesta janela) --- */
  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  label = gtk_label_new ("Modo:");
  gtk_box_pack_start (GTK_BOX (hbox), label, FALSE, FALSE, 0);
  combo = gtk_combo_box_text_new ();
  gtk_combo_box_text_append (GTK_COMBO_BOX_TEXT (combo),
                             "replace", "Substituir a selecao");
  gtk_combo_box_text_append (GTK_COMBO_BOX_TEXT (combo),
                             "add", "Adicionar a selecao");
  gtk_combo_box_text_append (GTK_COMBO_BOX_TEXT (combo),
                             "subtract", "Subtrair da selecao");
  gtk_combo_box_text_append (GTK_COMBO_BOX_TEXT (combo),
                             "intersect", "Interseccao com a selecao");
  gtk_combo_box_set_active_id (GTK_COMBO_BOX (combo), "add");
  g_signal_connect (combo, "changed", G_CALLBACK (on_modo_changed), NULL);
  gtk_box_pack_start (GTK_BOX (hbox), combo, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 4);

  brush_state.modo_label = gtk_label_new (
    "Modo: ADICIONAR  (igual ao botao Modo do GIMP)");
  gtk_box_pack_start (GTK_BOX (vbox), brush_state.modo_label,
                      FALSE, FALSE, 2);

  /* --- Tamanho do pincel --- */
  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  label = gtk_label_new ("Raio do pincel (px da imagem):");
  gtk_box_pack_start (GTK_BOX (hbox), label, FALSE, FALSE, 0);
  spin = gtk_spin_button_new_with_range (1, 200, 1);
  gtk_spin_button_set_value (GTK_SPIN_BUTTON (spin), 20);
  g_signal_connect (spin, "value-changed",
                    G_CALLBACK (on_raio_changed), NULL);
  gtk_box_pack_start (GTK_BOX (hbox), spin, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 4);

  /* --- Area de pintura (preview) --- */
  scroll = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scroll),
                                  GTK_POLICY_AUTOMATIC,
                                  GTK_POLICY_AUTOMATIC);
  area = gtk_drawing_area_new ();
  gtk_widget_set_size_request (area, PREVIEW_MAX_W, PREVIEW_MAX_H);
  gtk_widget_add_events (area,
                         GDK_BUTTON_PRESS_MASK |
                         GDK_BUTTON_RELEASE_MASK |
                         GDK_POINTER_MOTION_MASK |
                         GDK_BUTTON1_MOTION_MASK);
  g_signal_connect (area, "draw", G_CALLBACK (on_preview_draw), NULL);
  g_signal_connect (area, "button-press-event",
                    G_CALLBACK (on_preview_button_press), NULL);
  g_signal_connect (area, "motion-notify-event",
                    G_CALLBACK (on_preview_motion), NULL);
  g_signal_connect (area, "button-release-event",
                    G_CALLBACK (on_preview_button_release), NULL);
  brush_state.area = area;
  gtk_container_add (GTK_CONTAINER (scroll), area);
  gtk_box_pack_start (GTK_BOX (vbox), scroll, TRUE, TRUE, 4);

  brush_state.status_label = gtk_label_new ("Pinceladas aplicadas: 0");
  gtk_box_pack_start (GTK_BOX (vbox), brush_state.status_label,
                      FALSE, FALSE, 2);

  button = gtk_label_new (
    "Arraste sobre o olho do gato para selecionar. "
    "Troque o Modo para Subtrair para apagar o excesso na palpebra.\n"
    "A pintura vale na selecao real em tempo real; "
    "\"Aplicar e fechar\" so fecha a janela.");
  gtk_label_set_line_wrap (GTK_LABEL (button), TRUE);
  gtk_box_pack_start (GTK_BOX (vbox), button, FALSE, FALSE, 4);

  gtk_widget_show_all (dialog);

  gimp_image_undo_group_start (image);
  gint response = gtk_dialog_run (GTK_DIALOG (dialog));
  gimp_image_undo_group_end (image);

  if (brush_state.preview_buf)
    g_object_unref (brush_state.preview_buf);
  gtk_widget_destroy (dialog);
  gimp_displays_flush ();

  return response == GTK_RESPONSE_OK;
}

/* ------------------------------------------------------------------ */
/*  Coracao: poligono parametrico, contido na selecao atual          */
/* ------------------------------------------------------------------ */

/* Curva classica do coracao: x = 16 sin^3 t,
 * y = 13 cos t - 5 cos 2t - 2 cos 3t - cos 4t. */
static gint
heart_points (gdouble cx, gdouble cy, gdouble escala,
              gdouble *out, gint max_pts)
{
  gint n = 64, i;
  if (n > max_pts) n = max_pts;
  for (i = 0; i < n; i++)
    {
      gdouble t = 2.0 * G_PI * i / n;
      gdouble x = 16.0 * pow (sin (t), 3.0);
      gdouble y = 13.0 * cos (t) - 5.0 * cos (2 * t)
                - 2.0 * cos (3 * t) - cos (4 * t);
      out[2 * i]     = cx + x * escala;
      out[2 * i + 1] = cy - y * escala; /* y da tela cresce p/ baixo */
    }
  return n;
}

static gboolean
run_heart (GimpImage *image, GimpDrawable *drawable)
{
  gboolean non_empty = FALSE;
  gint x1, y1, x2, y2;
  gdouble pts[128];
  gint n;
  GimpChannel *salva;
  /* CORRECAO (2026-12-07): no GIMP 3, gimp_context_set_foreground()
   * recebe GeglColor*, nao GimpRGB* -- a versao anterior com GimpRGB
   * nao compilaria / passaria o tipo errado. "#ff0000" e interpretado
   * como vermelho sRGB. Ref.: developer.gimp.org/api/3.0/libgimp/
   * func.context_set_foreground.html */
  GeglColor *vermelho = NULL;
  gdouble cx, cy, escala;

  if (gimp_selection_is_empty (image))
    {
      gimp_message ("Selecione primeiro o olho com o Pincel de Selecao.");
      return FALSE;
    }

  gimp_selection_bounds (image, &non_empty, &x1, &y1, &x2, &y2);
  if (! non_empty)
    return FALSE;

  /* Coracao com 70% do menor lado da selecao, centrado nela. */
  cx = (x1 + x2) / 2.0;
  cy = (y1 + y2) / 2.0;
  escala = 0.70 * MIN (x2 - x1, y2 - y1) / 32.0; /* 16 sin^3 -> +-16 */
  n = heart_points (cx, cy, escala, pts, 64);

  gimp_image_undo_group_start (image);

  /* Salva a selecao do olho, para restaura-la no final. */
  salva = gimp_selection_save (image);

  /* Coracao = olho INTERSECT coracao: so pinta dentro dos dois. */
  gimp_image_select_polygon (image, GIMP_CHANNEL_OP_INTERSECT, n, pts);

  gimp_context_push ();
  vermelho = gegl_color_new ("#ff0000");
  if (vermelho)
    {
      gimp_context_set_foreground (vermelho);
      gimp_drawable_edit_fill (drawable, GIMP_FILL_FOREGROUND);
      g_object_unref (vermelho);
    }
  gimp_context_pop ();

  /* Restaura a selecao original do olho. */
  if (salva)
    {
      gimp_image_select_item (image, GIMP_CHANNEL_OP_REPLACE,
                              GIMP_ITEM (salva));
      gimp_image_remove_channel (image, salva);
    }

  gimp_image_undo_group_end (image);
  gimp_displays_flush ();
  return TRUE;
}

/* ------------------------------------------------------------------ */
/*  GimpPlugIn: registro dos dois procedimentos                       */
/* ------------------------------------------------------------------ */

typedef struct _SelecaoAvancadaPlugIn
{
  GimpPlugIn parent_instance;
} SelecaoAvancadaPlugIn;

typedef struct _SelecaoAvancadaPlugInClass
{
  GimpPlugInClass parent_class;
} SelecaoAvancadaPlugInClass;

#define SELECAO_AVANCADA_TYPE_PLUG_IN (selecao_avancada_plug_in_get_type ())
G_DECLARE_FINAL_TYPE (SelecaoAvancadaPlugIn, selecao_avancada_plug_in,
                      SELECAO_AVANCADA, PLUG_IN, GimpPlugIn)

static GList *selecao_avancada_query_procedures (GimpPlugIn *plug_in);
static GimpProcedure *selecao_avancada_create_procedure (
  GimpPlugIn *plug_in, const gchar *name);

G_DEFINE_TYPE (SelecaoAvancadaPlugIn, selecao_avancada_plug_in,
               GIMP_TYPE_PLUG_IN)

static void
selecao_avancada_plug_in_class_init (SelecaoAvancadaPlugInClass *klass)
{
  GimpPlugInClass *plug_in_class = GIMP_PLUG_IN_CLASS (klass);

  plug_in_class->query_procedures  = selecao_avancada_query_procedures;
  plug_in_class->create_procedure  = selecao_avancada_create_procedure;
}

static void
selecao_avancada_plug_in_init (SelecaoAvancadaPlugIn *plug_in)
{
}

/* Funcao de execucao comum aos dois procedimentos. */
static GimpValueArray *
selecao_avancada_run (GimpProcedure *procedure,
                      GimpRunMode    run_mode,
                      GimpImage     *image,
                      GimpDrawable **drawables,
                      GimpProcedureConfig *config,
                      gpointer       run_data)
{
  const gchar *name = gimp_procedure_get_name (procedure);
  gboolean ok = FALSE;

  if (run_mode == GIMP_RUN_NONINTERACTIVE)
    {
      /* Em modo batch nao ha dialogo: o coracao roda direto; o pincel
       * precisa do modo interativo (ele e uma ferramenta de pintura). */
      if (g_strcmp0 (name, PLUG_IN_PROC_HEART) == 0)
        ok = run_heart (image, drawables[0]);
      else
        gimp_message ("O Pincel de Selecao precisa do modo interativo.");
    }
  else
    {
      if (g_strcmp0 (name, PLUG_IN_PROC_BRUSH) == 0)
        ok = run_brush_dialog (image, drawables[0]);
      else if (g_strcmp0 (name, PLUG_IN_PROC_HEART) == 0)
        ok = run_heart (image, drawables[0]);
    }

  return gimp_procedure_new_return_values (
           procedure,
           ok ? GIMP_PDB_SUCCESS : GIMP_PDB_EXECUTION_ERROR,
           NULL);
}

static GList *
selecao_avancada_query_procedures (GimpPlugIn *plug_in)
{
  GList *list = NULL;
  list = g_list_append (list, g_strdup (PLUG_IN_PROC_BRUSH));
  list = g_list_append (list, g_strdup (PLUG_IN_PROC_HEART));
  return list;
}

static GimpProcedure *
selecao_avancada_create_procedure (GimpPlugIn *plug_in,
                                   const gchar *name)
{
  GimpProcedure *procedure = NULL;

  if (g_strcmp0 (name, PLUG_IN_PROC_BRUSH) == 0)
    {
      procedure = gimp_image_procedure_new (
                    plug_in, name, GIMP_PDB_PROC_TYPE_PLUGIN,
                    selecao_avancada_run, NULL, NULL);
      gimp_procedure_set_image_types (procedure, "*");
      gimp_procedure_set_sensitivity_mask (
        procedure, GIMP_PROCEDURE_SENSITIVE_DRAWABLE);
      gimp_procedure_set_menu_label (
        procedure, _("Pincel de Selecao (Avancado)..."));
      gimp_procedure_add_menu_path (
        procedure, "<Image>/Tools/Selection Tools");
      gimp_procedure_set_documentation (
        procedure,
        _("Pinta a mascara de selecao com o mouse, no Modo escolhido."),
        _("Abre um preview da imagem onde cada traco do mouse adiciona ou "
          "conforme o Modo escolhido (Substituir/Adicionar/Subtrair/Interseccao)."),
        name);
      gimp_procedure_set_attribution (
        procedure, "Fabricio", "Fabricio", "2026");
    }
  else if (g_strcmp0 (name, PLUG_IN_PROC_HEART) == 0)
    {
      procedure = gimp_image_procedure_new (
                    plug_in, name, GIMP_PDB_PROC_TYPE_PLUGIN,
                    selecao_avancada_run, NULL, NULL);
      gimp_procedure_set_image_types (procedure, "*");
      gimp_procedure_set_sensitivity_mask (
        procedure, GIMP_PROCEDURE_SENSITIVE_DRAWABLE);
      gimp_procedure_set_menu_label (
        procedure, _("Pintar Coracao na Selecao"));
      gimp_procedure_add_menu_path (
        procedure, "<Image>/Tools/Selection Tools");
      gimp_procedure_set_documentation (
        procedure,
        _("Desenha um coracao vermelho contido na selecao atual."),
        _("Calcula um coracao parametrico centrado na selecao, faz "
          "INTERSECT com a selecao e preenche de vermelho."),
        name);
      gimp_procedure_set_attribution (
        procedure, "Fabricio", "Fabricio", "2026");
    }

  return procedure;
}

GIMP_MAIN (SELECAO_AVANCADA_TYPE_PLUG_IN)
