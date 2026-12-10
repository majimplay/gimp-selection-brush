/* ==========================================================================
 *  gimpselectionbrushtool.c -- PARTE B (nucleo do GIMP, NAO e plugin)
 *  ==========================================================================
 *  Ferramenta "Pincel de Selecao" como ferramenta interna do GIMP 3.2.8,
 *  seguindo o padrao real das ferramentas de selecao do nucleo
 *  (gimprectangleselecttool.c e o modelo principal).
 *
 *  COMO FUNCIONA:
 *    - Herda de GimpSelectionTool -> GimpDrawTool -> GimpTool.
 *    - GimpToolClass::button_press / motion / button_release sao os
 *      eventos de mouse no canvas (com GimpCoords, nao com eventos GTK
 *      crus -- o canvas ja converte tela -> imagem, com zoom/pan).
 *    - Modo: NAO ha toggle proprio. A ferramenta le o Modo nativo
 *      do GIMP em options->operation (GimpSelectionOptions):
 *      REPLACE / ADD / SUBTRACT / INTERSECT -- os mesmos 4 botoes
 *      "Modo" que aparecem nas opcoes de Retangulo, Livre e Varinha.
 *      Shift (Adicionar) / Ctrl (Subtrair) funcionam por cima, pelo
 *      modifier_key do proprio GimpSelectionTool.
 *    - Cada pincelada e um disco na mascara de selecao, aplicado com
 *      gimp_channel_select_ellipse() no canal de selecao
 *      (gimp_image_get_mask()), dentro de
 *      gimp_selection_tool_start_change() / end_change() e de um
 *      undo group: um traco = um passo de undo.
 *    - Substituir e Interseccao sao POR TRACO (mesma correcao feita
 *      no plugin-janela v2): o primeiro dab usa a operacao do Modo;
 *      os dabs seguintes somam (ADD). Em Interseccao, a selecao
 *      original e salva no press e cada dab soma e depois faz
 *      INTERSECT com ela (gimp_channel_combine_mask). Sem isso,
 *      cada dab faria REPLACE/INTERSECT sozinho e o traco nao
 *      acumularia.
 *
 *  VERIFICADO contra o source tree GIMP_3_2_8 (2026-12-07).
 *  Correcoes em relacao ao esqueleto anterior:
 *    - gimp_selection_tool_start_change() recebe (sel_tool, create,
 *      operation) -- nao (sel_tool, image).
 *    - gimp_selection_tool_end_change() recebe (sel_tool, cancel) --
 *      nao (sel_tool, image). Passar a imagem ali era o mesmo que
 *      cancel=TRUE sempre.
 *    - gimp_image_select_ellipse() so existe na libgimp (PDB); no
 *      nucleo usa-se gimp_channel_select_ellipse() no canal de
 *      selecao.
 *    - gimp_draw_tool_on_motion() nao existe; removido.
 *    - GIMP_TOOL_CURSOR_BRUSH nao existe; o cursor e
 *      GIMP_TOOL_CURSOR_PAINTBRUSH.
 *    - gimp_selection_brush_tool_register() recebe so (callback,
 *      data), como todas as ferramentas (tools-types.h).
 *    - tool->display precisa ser setado no button_press: sem ele,
 *      start_change()/end_change() retornam sem fazer nada.
 *    - gimp_draw_tool_start() nao era chamado porque o virtual
 *      draw() era NULL (ele chama draw() sem checar NULL). Desde
 *      a v4, draw() existe e desenha o circulo do pincel (abaixo),
 *      e o start/stop acontece no oper_update, como no Paint Tool.
 *    - gimp_tool_control_set_action_object_1() nao e usado por
 *      nenhuma ferramenta de selecao; removido.
 *    - "S" como atalho conflita com o Smudge; "D"/"X" sao acoes do
 *      nucleo (Default/Swap Colors). A ferramenta fica sem atalho
 *      (NULL), como Foreground Select e Paint Select; o usuario
 *      pode atribuir um em Edit > Keyboard Shortcuts.
 *
 * CORRECAO 2026-12-07: o registro passava help_data NULL e o
 *  GIMP abortava o registro na inicializacao
 *  (gimp_tool_info_new: assertion 'help_id != NULL' failed --
 *  app/core/gimptoolinfo.c:142). help_domain pode ser NULL (o
 *  Retangulo faz o mesmo), mas help_data vira o help_id e tem de
 *  ser uma string. Nao existe pagina de ajuda para esta ferramenta
 *  ainda, entao usa-se o id literal "gimp-tool-selection-brush"
 *  (o F1 so nao achara a pagina); o Paint Select faz parecido e
 *  reaproveita o help do Foreground Select.
 *
 *  CIRCULO DO PINCEL (v4, 2026-12-07): o virtual draw() do
 *  GimpDrawTool desenha um circulo com o raio real do pincel,
 *  centrado no cursor (gimp_draw_tool_add_arc, como o fallback
 *  do Paint Tool). O oper_update liga o draw tool quando o mouse
 *  entra no canvas e desliga quando sai; o motion redesenha o
 *  circulo durante a pincelada. A borda da selecao continua sendo
 *  as "marching ants" do proprio GIMP.
 *
 *  CORRECAO v4.1 (2026-12-07): pause()/resume() tem de andar em
 *  par, como no Paint Tool (gimppainttool.c, tag GIMP_3_2_8):
 *  pause() incrementa paused_count e resume() decrementa e so
 *  redesenha ao chegar a 0. A v4 chamava resume() sem pause()
 *  antes, em oper_update e em motion — o contador desbalanceia
 *  e o draw() nao e chamado de novo, entao o circulo nao segue
 *  o mouse (fica parado onde apareceu). A v4.1 poe pause() antes
 *  de atualizar as coordenadas e resume() no fim, nos dois
 *  lugares. O add_arc em si estava certo (mesma chamada do
 *  Paint Tool: canto superior esquerdo, 0 a 2*PI).
 * ==========================================================================
 */

#include "config.h"

#include <gegl.h>
#include <gtk/gtk.h>
#include <math.h>

#include "libgimpbase/gimpbase.h"
#include "libgimpmath/gimpmath.h"
#include "libgimpwidgets/gimpwidgets.h"

#include "tools-types.h"

#include "core/gimpchannel.h"
#include "core/gimpchannel-select.h"
#include "core/gimpchannel-combine.h"
#include "core/gimpimage.h"
#include "core/gimpimage-undo.h"
#include "core/gimpitem.h"

#include "display/gimpdisplay.h"

#include "gimpselectionbrushtool.h"
#include "gimpselectionbrushtool-options.h"
#include "gimpdrawtool.h"
#include "gimpselectiontool.h"
#include "gimptoolcontrol.h"

#include "gimp-intl.h"


struct _GimpSelectionBrushToolPrivate
{
  gdouble         start_x;          /* ponto inicial do traco (img) */
  gdouble         start_y;
  gdouble         last_x;           /* ultimo ponto aplicado */
  gdouble         last_y;
  gboolean        pintando;         /* TRUE entre press e release */
  gdouble         raio;             /* raio padrao, se nao houver opcoes */
  GimpChannel    *stroke_saved;     /* selecao original, em Interseccao */
  gboolean        stroke_first_dab; /* TRUE ate o primeiro dab do traco */
  gdouble         cursor_x;         /* posicao do mouse no canvas (img) */
  gdouble         cursor_y;
  gboolean        cursor_inside;    /* TRUE com o mouse sobre o canvas */
};


/* --- Prototipos --------------------------------------------------- */

static void     gimp_selection_brush_tool_class_init (
                  GimpSelectionBrushToolClass *klass);
static void     gimp_selection_brush_tool_init (
                  GimpSelectionBrushTool *brush_tool);

static void     gimp_selection_brush_tool_control (
                  GimpTool        *tool,
                  GimpToolAction   action,
                  GimpDisplay     *display);
static void     gimp_selection_brush_tool_button_press (
                  GimpTool        *tool,
                  const GimpCoords *coords,
                  guint32          time,
                  GdkModifierType  state,
                  GimpButtonPressType press_type,
                  GimpDisplay     *display);
static void     gimp_selection_brush_tool_button_release (
                  GimpTool        *tool,
                  const GimpCoords *coords,
                  guint32          time,
                  GdkModifierType  state,
                  GimpButtonReleaseType release_type,
                  GimpDisplay     *display);
static void     gimp_selection_brush_tool_motion (
                  GimpTool        *tool,
                  const GimpCoords *coords,
                  guint32          time,
                  GdkModifierType  state,
                  GimpDisplay     *display);
static void     gimp_selection_brush_tool_oper_update (
                  GimpTool        *tool,
                  const GimpCoords *coords,
                  GdkModifierType  state,
                  gboolean         proximity,
                  GimpDisplay     *display);
static void     gimp_selection_brush_tool_draw (
                  GimpDrawTool      *draw_tool);
static void     gimp_selection_brush_tool_cursor_update (
                  GimpTool        *tool,
                  const GimpCoords *coords,
                  GdkModifierType  state,
                  GimpDisplay     *display);

/* Raio: vem das opcoes da ferramenta (barra de opcoes, spin "Raio").
 * Se as opcoes nao forem do tipo customizado (ex.: registro antigo),
 * usa o valor padrao da instancia. */
static gdouble
gimp_selection_brush_tool_get_radius (GimpSelectionBrushTool *brush_tool)
{
  GimpSelectionOptions *options =
    GIMP_SELECTION_TOOL_GET_OPTIONS (brush_tool);
  gdouble radius = brush_tool->private->raio;

  if (GIMP_IS_SELECTION_BRUSH_TOOL_OPTIONS (options))
    g_object_get (options, "radius", &radius, NULL);

  return radius;
}

static void     gimp_selection_brush_tool_apply_dab (
                  GimpSelectionBrushTool *brush_tool,
                  GimpImage              *image,
                  gdouble                 x,
                  gdouble                 y);
static void     gimp_selection_brush_tool_apply_stroke (
                  GimpSelectionBrushTool *brush_tool,
                  GimpImage              *image,
                  gdouble                 x0,
                  gdouble                 y0,
                  gdouble                 x1,
                  gdouble                 y1);
static void     gimp_selection_brush_tool_end_stroke (
                  GimpSelectionBrushTool *brush_tool,
                  GimpImage              *image,
                  gboolean                cancel);

G_DEFINE_TYPE_WITH_PRIVATE (GimpSelectionBrushTool, gimp_selection_brush_tool,
                            GIMP_TYPE_SELECTION_TOOL)

#define parent_class gimp_selection_brush_tool_parent_class

/* ------------------------------------------------------------------ */
/*  Registro da ferramenta (chamado por gimp-tools.c)                */
/* ------------------------------------------------------------------ */

void
gimp_selection_brush_tool_register (GimpToolRegisterCallback  callback,
                                    gpointer                  data)
{
  (* callback) (GIMP_TYPE_SELECTION_BRUSH_TOOL,
                GIMP_TYPE_SELECTION_BRUSH_TOOL_OPTIONS,
                gimp_selection_brush_tool_options_gui,
                0,
                "gimp-selection-brush-tool",
                _("Selection Brush"),
                _("Selection Brush Tool: Paint the selection mask with a brush"),
                N_("_Selection Brush"), NULL,
                NULL, "gimp-tool-selection-brush",
                GIMP_ICON_TOOL_PAINTBRUSH,
                data);
}

/* ------------------------------------------------------------------ */
/*  GObject / GimpToolClass                                           */
/* ------------------------------------------------------------------ */

static void
gimp_selection_brush_tool_class_init (GimpSelectionBrushToolClass *klass)
{
  GimpToolClass     *tool_class      = GIMP_TOOL_CLASS (klass);
  GimpDrawToolClass *draw_tool_class = GIMP_DRAW_TOOL_CLASS (klass);

  draw_tool_class->draw = gimp_selection_brush_tool_draw;

  tool_class->control        = gimp_selection_brush_tool_control;
  tool_class->button_press   = gimp_selection_brush_tool_button_press;
  tool_class->button_release = gimp_selection_brush_tool_button_release;
  tool_class->motion         = gimp_selection_brush_tool_motion;
  tool_class->oper_update    = gimp_selection_brush_tool_oper_update;
  tool_class->cursor_update  = gimp_selection_brush_tool_cursor_update;
}

static void
gimp_selection_brush_tool_init (GimpSelectionBrushTool *brush_tool)
{
  GimpTool *tool = GIMP_TOOL (brush_tool);

  brush_tool->private =
    gimp_selection_brush_tool_get_instance_private (brush_tool);

  /* Sem modo proprio: o modo vem de options->operation (Modo nativo). */
  brush_tool->private->raio     = 20.0;  /* px da imagem */
  brush_tool->private->pintando = FALSE;

  gimp_tool_control_set_wants_click (tool->control, TRUE);
  gimp_tool_control_set_active_modifiers (tool->control,
                                          GIMP_TOOL_ACTIVE_MODIFIERS_SEPARATE);
  gimp_tool_control_set_precision (tool->control,
                                   GIMP_CURSOR_PRECISION_PIXEL_BORDER);
  gimp_tool_control_set_tool_cursor (tool->control,
                                     GIMP_TOOL_CURSOR_PAINTBRUSH);
}

/* ------------------------------------------------------------------ */
/*  Modo (nativo do GIMP, sem botao proprio)                         */
/*  ------------------------------------------------------------------ */
/*  O Modo e o das GimpSelectionOptions (options->operation):
 *  GIMP_CHANNEL_OP_REPLACE / ADD / SUBTRACT / INTERSECT. O GIMP ja
 *  desenha esses 4 botoes na barra de opcoes de toda ferramenta de
 *  selecao -- inclusive desta, por herdar de GimpSelectionTool.
 *  Nao se cria GtkToggleButton nem botao global: a ferramenta apenas
 *  LE options->operation em apply_dab(), e os modificadores
 *  Shift (Add) / Ctrl (Subtract) continuam funcionando por cima,
 *  como nas demais ferramentas de selecao.                         */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/*  Circulo do pincel no canvas (GimpDrawTool::draw)                 */
/* ------------------------------------------------------------------ */

static void
gimp_selection_brush_tool_draw (GimpDrawTool *draw_tool)
{
  GimpSelectionBrushTool        *brush_tool = GIMP_SELECTION_BRUSH_TOOL (draw_tool);
  GimpSelectionBrushToolPrivate *private   = brush_tool->private;
  gdouble                        radius;

  if (! private->cursor_inside)
    return;

  radius = gimp_selection_brush_tool_get_radius (brush_tool);

  /* Circulo com o raio real do pincel, centrado no cursor.
   * Angulos em radianos: 0 a 2*PI = circulo completo. As
   * coordenadas sao da imagem; o canvas aplica o zoom sozinho. */
  gimp_draw_tool_add_arc (draw_tool,
                          FALSE,
                          private->cursor_x - radius,
                          private->cursor_y - radius,
                          2.0 * radius,
                          2.0 * radius,
                          0.0, 2.0 * G_PI);
}

/* ------------------------------------------------------------------ */
/*  Aplicacao da pincelada                                           */
/* ------------------------------------------------------------------ */

static void
gimp_selection_brush_tool_apply_dab (GimpSelectionBrushTool *brush_tool,
                                     GimpImage              *image,
                                     gdouble                 x,
                                     gdouble                 y)
{
  GimpSelectionBrushToolPrivate *private = brush_tool->private;
  GimpSelectionOptions          *options =
    GIMP_SELECTION_TOOL_GET_OPTIONS (brush_tool);
  GimpChannel                   *mask;
  GimpChannelOps                 op = options->operation;
  gdouble                        radius;
  gint                           x0, y0, d;

  /* Substituir e Interseccao sao POR TRACO, nao por dab (mesma
   * correcao do plugin-janela v2): o primeiro dab usa a operacao
   * do Modo; os seguintes somam. Sem isso, em Substituir so a
   * ultima pincelada ficaria, e em Interseccao o traco encolheria
   * a cada dab. */
  if (! private->stroke_first_dab &&
      (op == GIMP_CHANNEL_OP_REPLACE || op == GIMP_CHANNEL_OP_INTERSECT))
    op = GIMP_CHANNEL_OP_ADD;

  radius = gimp_selection_brush_tool_get_radius (brush_tool);
  mask   = gimp_image_get_mask (image);

  x0 = SIGNED_ROUND (x - radius);
  y0 = SIGNED_ROUND (y - radius);
  d  = MAX (1, SIGNED_ROUND (2.0 * radius));

  /* Um disco = uma elipse no canal de selecao, com antialias e
   * feather das opcoes. push_undo=TRUE: cada dab empilha um undo,
   * mas todos caem dentro do undo group do traco (um Ctrl+Z
   * desfaz o traco inteiro). */
  gimp_channel_select_ellipse (mask,
                               x0, y0, d, d,
                               op,
                               options->antialias,
                               options->feather,
                               options->feather_radius,
                               options->feather_radius,
                               TRUE);

  /* Em Interseccao, o traco final e original ∩ (uniao dos dabs):
   * depois de somar o dab, corta o resultado pela selecao salva
   * no button_press. */
  if (options->operation == GIMP_CHANNEL_OP_INTERSECT && private->stroke_saved)
    gimp_channel_combine_mask (mask, private->stroke_saved,
                               GIMP_CHANNEL_OP_INTERSECT, 0, 0);

  private->stroke_first_dab = FALSE;
}

static void
gimp_selection_brush_tool_apply_stroke (GimpSelectionBrushTool *brush_tool,
                                        GimpImage              *image,
                                        gdouble                 x0,
                                        gdouble                 y0,
                                        gdouble                 x1,
                                        gdouble                 y1)
{
  gdouble dx = x1 - x0, dy = y1 - y0;
  gdouble dist = sqrt (dx * dx + dy * dy);
  gdouble passo = MAX (1.0,
                       gimp_selection_brush_tool_get_radius (brush_tool) * 0.5);
  gint n = (gint) ceil (dist / passo);
  gint i;

  if (n < 1) n = 1;
  for (i = 0; i <= n; i++)
    {
      gdouble t = (gdouble) i / (gdouble) n;
      gimp_selection_brush_tool_apply_dab (brush_tool, image,
                                           x0 + dx * t, y0 + dy * t);
    }
}

/* Encerra o traco atual: fecha o undo group, termina a mudanca de
 * selecao e descarta a selecao salva (Interseccao). Se cancel for
 * TRUE, desfaz o traco inteiro com gimp_image_undo(): o end_change()
 * sozinho nao desfaz nada quando a mudanca foi criada com
 * create=TRUE (o redo so existe no caminho create=FALSE). */
static void
gimp_selection_brush_tool_end_stroke (GimpSelectionBrushTool *brush_tool,
                                      GimpImage              *image,
                                      gboolean                cancel)
{
  GimpSelectionBrushToolPrivate *private = brush_tool->private;

  if (! private->pintando)
    return;

  gimp_image_undo_group_end (image);

  gimp_selection_tool_end_change (GIMP_SELECTION_TOOL (brush_tool),
                                  cancel);

  if (cancel)
    gimp_image_undo (image);

  g_clear_object (&private->stroke_saved);
  private->pintando = FALSE;
}

/* ------------------------------------------------------------------ */
/*  Eventos virtuais de GimpTool (mouse no canvas)                   */
/* ------------------------------------------------------------------ */

static void
gimp_selection_brush_tool_control (GimpTool       *tool,
                                   GimpToolAction  action,
                                   GimpDisplay    *display)
{
  GimpSelectionBrushTool *brush_tool = GIMP_SELECTION_BRUSH_TOOL (tool);

  switch (action)
    {
    case GIMP_TOOL_ACTION_HALT:
      /* Some com o circulo do pincel ao trocar de ferramenta. */
      if (gimp_draw_tool_is_active (GIMP_DRAW_TOOL (tool)))
        gimp_draw_tool_stop (GIMP_DRAW_TOOL (tool));

      /* Interrompido no meio do traco (ex.: troca de ferramenta com
       * o botao ainda pressionado): encerra o traco sem cancelar. */
      if (brush_tool->private->pintando && tool->display)
        {
          gimp_selection_brush_tool_end_stroke (
            brush_tool,
            gimp_display_get_image (tool->display),
            FALSE);
        }

      /* O halt do GimpSelectionTool desfaz a mudanca quando o undo
       * do topo e o da ferramenta. O traco ja terminou (ou acabou
       * de terminar aqui): confirma antes (COMMIT limpa o ponteiro
       * de undo), para o halt nao desfazer o ultimo traco. */
      GIMP_TOOL_CLASS (parent_class)->control (tool,
                                               GIMP_TOOL_ACTION_COMMIT,
                                               display);
      tool->display = NULL;
      break;

    default:
      break;
    }

  GIMP_TOOL_CLASS (parent_class)->control (tool, action, display);
}

static void
gimp_selection_brush_tool_button_press (GimpTool            *tool,
                                        const GimpCoords    *coords,
                                        guint32              time,
                                        GdkModifierType      state,
                                        GimpButtonPressType  press_type,
                                        GimpDisplay         *display)
{
  GimpSelectionBrushTool        *brush_tool = GIMP_SELECTION_BRUSH_TOOL (tool);
  GimpSelectionBrushToolPrivate *private   = brush_tool->private;
  GimpSelectionOptions          *options;
  GimpImage                     *image;

  /* Se a ferramenta esta inativa e o clique foi dentro de uma selecao
   * existente, o comportamento padrao do GimpSelectionTool e deixar
   * a GimpEditSelectionTool mover a selecao -- delega para ela. */
  if (gimp_selection_tool_start_edit (GIMP_SELECTION_TOOL (brush_tool),
                                      display, coords))
    return;

  /* Se havia um display anterior diferente, encerra o estado dele
   * antes de comecar neste (mesmo padrao do Retangulo). */
  if (tool->display && display != tool->display)
    gimp_tool_control (tool, GIMP_TOOL_ACTION_COMMIT, tool->display);

  image   = gimp_display_get_image (display);
  options = GIMP_SELECTION_TOOL_GET_OPTIONS (brush_tool);

  /* start_change()/end_change() exigem tool->display != NULL. */
  tool->display = display;

  private->pintando         = TRUE;
  private->cursor_x         = coords->x;
  private->cursor_y         = coords->y;
  private->cursor_inside    = TRUE;
  private->start_x          = coords->x;
  private->start_y          = coords->y;
  private->last_x           = coords->x;
  private->last_y           = coords->y;
  private->stroke_first_dab = TRUE;

  /* Em Interseccao, guarda a selecao original: os dabs seguintes
   * somam e depois fazem INTERSECT com ela (veja apply_dab).
   * A copia fica fora da imagem (sem add_channel): nao aparece no
   * dialogo de Canais e nao cria passo de undo proprio. Mesmo
   * padrao de copia do invoker de gimp-selection-save
   * (app/pdb/selection-cmds.c). */
  if (options->operation == GIMP_CHANNEL_OP_INTERSECT)
    {
      private->stroke_saved =
        GIMP_CHANNEL (gimp_item_duplicate (
                        GIMP_ITEM (gimp_image_get_mask (image)),
                        GIMP_TYPE_CHANNEL));
    }

  /* create=TRUE: o traco acumula sobre os tracos anteriores, em vez
   * de desfazer o traco anterior como faz o retangulo ao ser
   * arrastado de novo (create=FALSE). */
  gimp_selection_tool_start_change (GIMP_SELECTION_TOOL (brush_tool),
                                    TRUE,
                                    options->operation);

  /* Um traco = um passo de undo. */
  gimp_image_undo_group_start (image,
                               GIMP_UNDO_GROUP_MASK,
                               C_ ("undo-type", "Selection Brush"));

  gimp_tool_control_activate (tool->control);

  gimp_selection_brush_tool_apply_dab (brush_tool, image,
                                       coords->x, coords->y);
}

static void
gimp_selection_brush_tool_motion (GimpTool           *tool,
                                  const GimpCoords   *coords,
                                  guint32             time,
                                  GdkModifierType     state,
                                  GimpDisplay        *display)
{
  GimpSelectionBrushTool        *brush_tool = GIMP_SELECTION_BRUSH_TOOL (tool);
  GimpSelectionBrushToolPrivate *private   = brush_tool->private;
  GimpImage                     *image;

  if (! private->pintando)
    return;

  image = gimp_display_get_image (display);

  /* Redesenha o circulo na posicao nova: pause()/resume() em
   * par, como no Paint Tool. resume() sozinho nao redesenha. */
  gimp_draw_tool_pause (GIMP_DRAW_TOOL (tool));
  private->cursor_x      = coords->x;
  private->cursor_y      = coords->y;
  private->cursor_inside = TRUE;
  gimp_draw_tool_resume (GIMP_DRAW_TOOL (tool));

  /* motion: aplica o traco do ultimo ponto ate o atual, com a
   * operacao do Modo nativo (options->operation). */
  gimp_selection_brush_tool_apply_stroke (brush_tool, image,
                                          private->last_x,
                                          private->last_y,
                                          coords->x, coords->y);
  private->last_x = coords->x;
  private->last_y = coords->y;
}

static void
gimp_selection_brush_tool_button_release (GimpTool              *tool,
                                          const GimpCoords      *coords,
                                          guint32                time,
                                          GdkModifierType        state,
                                          GimpButtonReleaseType  release_type,
                                          GimpDisplay           *display)
{
  GimpSelectionBrushTool        *brush_tool = GIMP_SELECTION_BRUSH_TOOL (tool);
  GimpSelectionBrushToolPrivate *private   = brush_tool->private;
  GimpImage                     *image;

  if (! private->pintando)
    return;

  image = gimp_display_get_image (display);

  gimp_tool_control_halt (tool->control);

  /* button_release: aplica o ultimo segmento do traco e o encerra.
   * Um clique (press + release sem arrastar) NAO cancela: ele pinta
   * um unico dab -- diferente do Retangulo, que cancela o clique
   * porque um retangulo de tamanho zero nao e selecao. So
   * GIMP_BUTTON_RELEASE_CANCEL desfaz o traco. */
  gimp_selection_brush_tool_apply_stroke (brush_tool, image,
                                          private->last_x,
                                          private->last_y,
                                          coords->x, coords->y);

  gimp_selection_brush_tool_end_stroke (brush_tool, image,
                                        release_type == GIMP_BUTTON_RELEASE_CANCEL);
}

static void
gimp_selection_brush_tool_oper_update (GimpTool        *tool,
                                       const GimpCoords *coords,
                                       GdkModifierType  state,
                                       gboolean         proximity,
                                       GimpDisplay     *display)
{
  GimpSelectionBrushTool *brush_tool = GIMP_SELECTION_BRUSH_TOOL (tool);
  GimpDrawTool           *draw_tool  = GIMP_DRAW_TOOL (tool);

  /* Circulo do pincel (mesmo padrao do Paint Tool): pause() no
   * comeco, guarda a posicao, liga o draw tool com o mouse sobre
   * o canvas (desliga quando sai) e resume() no fim — o par
   * pause/resume e o que faz o draw() redesenhar o circulo na
   * posicao nova. */
  gimp_draw_tool_pause (draw_tool);

  if (proximity)
    {
      brush_tool->private->cursor_x      = coords->x;
      brush_tool->private->cursor_y      = coords->y;
      brush_tool->private->cursor_inside = TRUE;

      if (! gimp_draw_tool_is_active (draw_tool))
        gimp_draw_tool_start (draw_tool, display);
    }
  else if (gimp_draw_tool_is_active (draw_tool))
    {
      brush_tool->private->cursor_inside = FALSE;
      gimp_draw_tool_stop (draw_tool);
    }

  /* Shift = Add, Ctrl = Subtract, como nas demais ferramentas de
   * selecao: os modificadores continuam funcionando por cima do
   * Modo, que e o comportamento padrao do GimpSelectionTool. */
  GIMP_TOOL_CLASS (parent_class)->
    oper_update (tool, coords, state, proximity, display);

  gimp_draw_tool_resume (draw_tool);
}

static void
gimp_selection_brush_tool_cursor_update (GimpTool        *tool,
                                         const GimpCoords *coords,
                                         GdkModifierType  state,
                                         GimpDisplay     *display)
{
  GIMP_TOOL_CLASS (parent_class)->
    cursor_update (tool, coords, state, display);
}
