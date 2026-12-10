import tkinter as tk
from tkinter import colorchooser, filedialog, messagebox, simpledialog
from PIL import Image, ImageDraw, ImageTk, ImageEnhance, ImageChops, ImageColor, ImageFilter
from collections import deque

class SimpleImageEditor:
    def __init__(self, root):
        self.root = root
        self.root.title("Meu Editor de Imagens Python que vai dar um pau no Photoshop")
        self.root.geometry("1280x820")
        self.root.minsize(1050, 680)

        # -------------------- Estado --------------------
        self.brush_color = "black"
        self.brush_size = 12
        self.current_tool = "brush"
        self.selection_mask = None
        self.selection_mode = "new"
        self.temp_points = []
        self.rect_start = None
        self.rect_start_screen = None
        self.wand_tolerance = 32
        self._selbrush_started = False

        # Zoom + Pan
        self.zoom = 1.0
        self.pan_x = 0
        self.pan_y = 0
        self.is_panning = False
        self.pan_start = None
        self.space_pressed = False

        # Configurações
        self.dark_mode = False
        self.selection_opacity = 70          # 0 a 180

        # Camadas
        self.layers = []
        self.active_layer = 0
        self.canvas_width = 900
        self.canvas_height = 620

        self._add_layer("Camada 1", white=True)

        self._create_menu()
        self._create_widgets()
        self._bind_events()
        self._apply_theme()
        self._update_layers_list()
        self._update_tool_buttons()
        self._redraw_canvas()

    # ============================================================
    # MENUS
    # ============================================================
    def _create_menu(self):
        menubar = tk.Menu(self.root)
        self.root.config(menu=menubar)

        # Arquivo
        file_menu = tk.Menu(menubar, tearoff=0)
        menubar.add_cascade(label="Arquivo", menu=file_menu)
        file_menu.add_command(label="Novo", command=self.new_image, accelerator="Ctrl+N")
        file_menu.add_command(label="Abrir...", command=self.open_image, accelerator="Ctrl+O")
        file_menu.add_separator()
        file_menu.add_command(label="Salvar", command=self.save_image, accelerator="Ctrl+S")
        file_menu.add_command(label="Salvar Como...", command=self.save_image_as)
        file_menu.add_separator()
        file_menu.add_command(label="Sair", command=self.root.quit)

        # Camadas
        layer_menu = tk.Menu(menubar, tearoff=0)
        menubar.add_cascade(label="Camadas", menu=layer_menu)
        layer_menu.add_command(label="Nova Camada", command=self.new_layer)
        layer_menu.add_command(label="Duplicar Camada", command=self.duplicate_layer)
        layer_menu.add_command(label="Excluir Camada", command=self.delete_layer)
        layer_menu.add_separator()
        layer_menu.add_command(label="Subir Camada", command=self.move_layer_up)
        layer_menu.add_command(label="Descer Camada", command=self.move_layer_down)
        layer_menu.add_command(label="Alternar Visibilidade", command=self.toggle_visibility)

        # Seleção
        sel_menu = tk.Menu(menubar, tearoff=0)
        menubar.add_cascade(label="Seleção", menu=sel_menu)
        sel_menu.add_command(label="Selecionar Tudo", command=self.select_all, accelerator="Ctrl+A")
        sel_menu.add_command(label="Limpar Seleção", command=self.clear_selection, accelerator="Ctrl+D")
        sel_menu.add_separator()
        sel_menu.add_command(label="Seleção Retângulo", command=lambda: self.set_tool("rect"))
        sel_menu.add_command(label="Seleção Livre (Lasso)", command=lambda: self.set_tool("lasso"))
        sel_menu.add_command(label="Varinha Mágica", command=lambda: self.set_tool("wand"))
        sel_menu.add_command(label="Seleção Pincel ★", command=lambda: self.set_tool("select_brush"))
        sel_menu.add_separator()
        sel_menu.add_command(label="Inverter Seleção", command=self.invert_selection)

        # Visualizar
        view_menu = tk.Menu(menubar, tearoff=0)
        menubar.add_cascade(label="Visualizar", menu=view_menu)
        view_menu.add_command(label="Zoom In", command=lambda: self.change_zoom(1.2))
        view_menu.add_command(label="Zoom Out", command=lambda: self.change_zoom(1/1.2))
        view_menu.add_command(label="Zoom 100%", command=lambda: self.set_zoom(1.0))
        view_menu.add_command(label="Zoom 200%", command=lambda: self.set_zoom(2.0))
        view_menu.add_command(label="Encaixar na Tela", command=self.fit_to_screen)

        # ========== CONFIGURAÇÕES ==========
        config_menu = tk.Menu(menubar, tearoff=0)
        menubar.add_cascade(label="Configurações", menu=config_menu)
        config_menu.add_command(label="Modo Noturno", command=self.toggle_dark_mode)
        config_menu.add_separator()
        config_menu.add_command(label="Opacidade da Seleção...", command=self.change_selection_opacity)
        config_menu.add_separator()
        config_menu.add_command(label="Restaurar Padrões", command=self.reset_settings)

        # ========== AJUDA ==========
        help_menu = tk.Menu(menubar, tearoff=0)
        menubar.add_cascade(label="Ajuda", menu=help_menu)
        help_menu.add_command(label="Dicas Rápidas", command=self.show_tips)
        help_menu.add_command(label="Atalhos", command=self.show_shortcuts)
        help_menu.add_separator()
        help_menu.add_command(label="Sobre o Editor", command=self.show_about)
        help_menu.add_command(label="Qualquer dúvida → Pergunte pro Grok", command=self.ask_grok)

        # Atalhos
        self.root.bind("<Control-n>", lambda e: self.new_image())
        self.root.bind("<Control-o>", lambda e: self.open_image())
        self.root.bind("<Control-s>", lambda e: self.save_image())
        self.root.bind("<Control-a>", lambda e: self.select_all())
        self.root.bind("<Control-d>", lambda e: self.clear_selection())
        self.root.bind("<Control-plus>", lambda e: self.change_zoom(1.2))
        self.root.bind("<Control-minus>", lambda e: self.change_zoom(1/1.2))
        self.root.bind("<Control-0>", lambda e: self.set_zoom(1.0))

    # ============================================================
    # INTERFACE
    # ============================================================
    def _create_widgets(self):
        self.toolbar = tk.Frame(self.root, bd=1, relief=tk.RAISED)
        self.toolbar.pack(side=tk.TOP, fill=tk.X)

        # Pintura
        self.lbl_pintura = tk.Label(self.toolbar, text="Pintura:")
        self.lbl_pintura.pack(side=tk.LEFT, padx=(8, 2))
        self.btn_brush = tk.Button(self.toolbar, text="Pincel", width=8, command=lambda: self.set_tool("brush"))
        self.btn_brush.pack(side=tk.LEFT, padx=2, pady=4)
        self.btn_eraser = tk.Button(self.toolbar, text="Borracha", width=8, command=lambda: self.set_tool("eraser"))
        self.btn_eraser.pack(side=tk.LEFT, padx=2)

        tk.Frame(self.toolbar, width=10).pack(side=tk.LEFT)

        # Seleção
        self.lbl_selecao = tk.Label(self.toolbar, text="Seleção:")
        self.lbl_selecao.pack(side=tk.LEFT, padx=(4, 2))
        self.btn_rect = tk.Button(self.toolbar, text="Retângulo", width=9, command=lambda: self.set_tool("rect"))
        self.btn_rect.pack(side=tk.LEFT, padx=2)
        self.btn_lasso = tk.Button(self.toolbar, text="Livre", width=7, command=lambda: self.set_tool("lasso"))
        self.btn_lasso.pack(side=tk.LEFT, padx=2)
        self.btn_wand = tk.Button(self.toolbar, text="Varinha", width=8, command=lambda: self.set_tool("wand"))
        self.btn_wand.pack(side=tk.LEFT, padx=2)
        self.btn_selbrush = tk.Button(self.toolbar, text="Sel. Pincel ★", width=11,
                                      command=lambda: self.set_tool("select_brush"))
        self.btn_selbrush.pack(side=tk.LEFT, padx=2)

        tk.Frame(self.toolbar, width=10).pack(side=tk.LEFT)

        # Modo
        self.lbl_modo = tk.Label(self.toolbar, text="Modo:")
        self.lbl_modo.pack(side=tk.LEFT, padx=(4, 2))
        self.btn_mode = tk.Button(self.toolbar, text="  Novo  ", width=11, command=self.toggle_selection_mode,
                                  font=("Segoe UI", 9, "bold"))
        self.btn_mode.pack(side=tk.LEFT, padx=2)

        tk.Frame(self.toolbar, width=10).pack(side=tk.LEFT)

        # Cor + tamanho
        self.btn_color = tk.Button(self.toolbar, text="Cor", command=self.choose_color)
        self.btn_color.pack(side=tk.LEFT, padx=2)
        self.color_preview = tk.Label(self.toolbar, bg=self.brush_color, width=3, height=1, relief=tk.SUNKEN)
        self.color_preview.pack(side=tk.LEFT, padx=2)

        self.lbl_tamanho = tk.Label(self.toolbar, text="Tamanho:")
        self.lbl_tamanho.pack(side=tk.LEFT, padx=(10, 2))
        self.size_slider = tk.Scale(self.toolbar, from_=1, to=100, orient=tk.HORIZONTAL,
                                    command=self.update_brush_size, length=110)
        self.size_slider.set(self.brush_size)
        self.size_slider.pack(side=tk.LEFT)

        self.lbl_tol = tk.Label(self.toolbar, text="Tolerância:")
        self.lbl_tol.pack(side=tk.LEFT, padx=(10, 2))
        self.tol_slider = tk.Scale(self.toolbar, from_=0, to=100, orient=tk.HORIZONTAL,
                                   command=self.update_tolerance, length=80)
        self.tol_slider.set(self.wand_tolerance)
        self.tol_slider.pack(side=tk.LEFT)

        self.zoom_label = tk.Label(self.toolbar, text="Zoom: 100%", width=12)
        self.zoom_label.pack(side=tk.RIGHT, padx=10)

        # Área principal
        self.main = tk.Frame(self.root)
        self.main.pack(fill=tk.BOTH, expand=True)

        self.canvas_frame = tk.Frame(self.main)
        self.canvas_frame.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)

        self.canvas = tk.Canvas(self.canvas_frame, highlightthickness=0)
        self.canvas.pack(fill=tk.BOTH, expand=True, padx=6, pady=6)

        # Painel de camadas
        self.right = tk.LabelFrame(self.main, text="Camadas", width=210)
        self.right.pack(side=tk.RIGHT, fill=tk.Y, padx=(0, 6), pady=6)
        self.right.pack_propagate(False)

        self.layers_listbox = tk.Listbox(self.right, activestyle="dotbox", font=("Segoe UI", 10))
        self.layers_listbox.pack(fill=tk.BOTH, expand=True, padx=4, pady=4)
        self.layers_listbox.bind("<<ListboxSelect>>", self.on_layer_select)

        self.btns_frame = tk.Frame(self.right)
        self.btns_frame.pack(fill=tk.X, padx=4, pady=4)
        for txt, cmd in [("+", self.new_layer), ("−", self.delete_layer),
                         ("↑", self.move_layer_up), ("↓", self.move_layer_down),
                         ("👁", self.toggle_visibility)]:
            tk.Button(self.btns_frame, text=txt, width=3, command=cmd).pack(side=tk.LEFT, padx=1)

        # Status
        self.status = tk.Label(self.root, text="Pronto", bd=1, relief=tk.SUNKEN, anchor=tk.W, padx=8)
        self.status.pack(side=tk.BOTTOM, fill=tk.X)

    def _bind_events(self):
        self.canvas.bind("<Button-1>", self.on_press)
        self.canvas.bind("<B1-Motion>", self.on_drag)
        self.canvas.bind("<ButtonRelease-1>", self.on_release)
        self.canvas.bind("<Motion>", self.on_motion)
        self.canvas.bind("<Leave>", lambda e: self.canvas.delete("brush_preview"))

        self.canvas.bind("<MouseWheel>", self.on_mousewheel)
        self.canvas.bind("<Button-4>", self.on_mousewheel)
        self.canvas.bind("<Button-5>", self.on_mousewheel)

        self.canvas.bind("<Button-2>", self.start_pan)
        self.canvas.bind("<B2-Motion>", self.do_pan)
        self.canvas.bind("<ButtonRelease-2>", self.end_pan)

        self.root.bind("<KeyPress-space>", self.space_down)
        self.root.bind("<KeyRelease-space>", self.space_up)


    # ============================================================
    # AJUDA
    # ============================================================
    def show_tips(self):
        tips = (
            "DICAS RÁPIDAS\n\n"
            "• Roda do mouse = Zoom (mantém o ponto sob o cursor)\n"
            "• Botão do meio do mouse = Arrastar a imagem (Pan)\n"
            "• Espaço + arrastar = Pan também\n"
            "• Seleção Pincel ★ = a ferramenta mais poderosa\n"
            "• Modo + Adicionar / − Subtrair = combina seleções\n"
            "• O pincel e a borracha só funcionam DENTRO da seleção\n"
            "• Ctrl + 0 = Zoom 100%\n"
            "• Ctrl + D = Limpar seleção"
        )
        messagebox.showinfo("Dicas Rápidas", tips)

    def show_shortcuts(self):
        atalhos = (
            "ATALHOS DE TECLADO\n\n"
            "Ctrl + N          Novo\n"
            "Ctrl + O          Abrir\n"
            "Ctrl + S          Salvar\n"
            "Ctrl + A          Selecionar Tudo\n"
            "Ctrl + D          Limpar Seleção\n"
            "Ctrl + +          Zoom In\n"
            "Ctrl + -          Zoom Out\n"
            "Ctrl + 0          Zoom 100%\n"
            "Espaço + Arrastar Pan\n"
            "Botão do meio     Pan"
        )
        messagebox.showinfo("Atalhos", atalhos)



    # ============================================================
    # CONFIGURACOES / AJUDA - metodos que faltavam (o editor
    # travava na abertura porque o menu chamava estes 6 metodos)
    # ============================================================
    def _apply_theme(self):
        if self.dark_mode:
            bg, fg = "#2b2b2b", "#ffffff"
            canvas_bg = "#1e1e1e"
        else:
            bg, fg = "#f0f0f0", "#000000"
            canvas_bg = "#e8e8e8"
        try:
            self.root.config(bg=bg)
            self.toolbar.config(bg=bg)
            self.main.config(bg=bg)
            self.canvas_frame.config(bg=bg)
            self.canvas.config(bg=canvas_bg)
            self.right.config(bg=bg, fg=fg)
            self.status.config(bg=bg, fg=fg)
            for lbl in (self.lbl_pintura, self.lbl_selecao, self.lbl_modo,
                        self.lbl_tamanho, self.lbl_tol, self.zoom_label):
                lbl.config(bg=bg, fg=fg)
        except Exception:
            pass

    def toggle_dark_mode(self):
        self.dark_mode = not self.dark_mode
        self._apply_theme()
        self._update_tool_buttons()
        self._update_status()

    def change_selection_opacity(self):
        val = simpledialog.askinteger(
            "Opacidade da Selecao", "Opacidade (0 a 180):",
            initialvalue=self.selection_opacity, minvalue=0, maxvalue=180)
        if val is not None:
            self.selection_opacity = val
            self._redraw_canvas()

    def reset_settings(self):
        self.dark_mode = False
        self.selection_opacity = 70
        self.brush_size = 12
        self.wand_tolerance = 32
        self.brush_color = "black"
        self.zoom = 1.0
        self.pan_x = self.pan_y = 0
        self.size_slider.set(self.brush_size)
        self.tol_slider.set(self.wand_tolerance)
        self.color_preview.config(bg=self.brush_color)
        self._apply_theme()
        self._update_tool_buttons()
        self._update_mode_button_style()
        self._redraw_canvas()
        self.zoom_label.config(text="Zoom: 100%")
        self._update_status()
        messagebox.showinfo("Configuracoes", "Padroes restaurados.")

    def show_about(self):
        messagebox.showinfo(
            "Sobre o Editor",
            "Meu Editor de Imagens Python que vai dar um pau no Photoshop\n\n"
            "Editor simples em Tkinter + Pillow, com camadas, selecao, "
            "pincel, borracha, varinha magica e zoom.")

    def ask_grok(self):
        import webbrowser
        try:
            webbrowser.open("https://grok.com")
        except Exception as e:
            messagebox.showinfo("Pergunte pro Grok", f"Abra o Grok em: https://grok.com\n\n({e})")

    # ============================================================
    # COORDENADAS + ZOOM + PAN
    # ============================================================
    def canvas_to_image(self, x, y):
        return int((x - self.pan_x) / self.zoom), int((y - self.pan_y) / self.zoom)

    def image_to_canvas(self, x, y):
        return x * self.zoom + self.pan_x, y * self.zoom + self.pan_y

    def on_mousewheel(self, event):
        old_ix, old_iy = self.canvas_to_image(event.x, event.y)
        factor = 1.15 if (hasattr(event, "delta") and event.delta > 0) or getattr(event, "num", 0) == 4 else 1/1.15
        self.zoom = max(0.15, min(10.0, self.zoom * factor))
        self.pan_x = event.x - old_ix * self.zoom
        self.pan_y = event.y - old_iy * self.zoom
        self._redraw_canvas()
        self.zoom_label.config(text=f"Zoom: {int(self.zoom*100)}%")
        self._update_status()

    def change_zoom(self, factor):
        cx = self.canvas.winfo_width() // 2
        cy = self.canvas.winfo_height() // 2
        old_ix, old_iy = self.canvas_to_image(cx, cy)
        self.zoom = max(0.15, min(10.0, self.zoom * factor))
        self.pan_x = cx - old_ix * self.zoom
        self.pan_y = cy - old_iy * self.zoom
        self._redraw_canvas()
        self.zoom_label.config(text=f"Zoom: {int(self.zoom*100)}%")
        self._update_status()

    def set_zoom(self, value):
        cx = self.canvas.winfo_width() // 2
        cy = self.canvas.winfo_height() // 2
        old_ix, old_iy = self.canvas_to_image(cx, cy)
        self.zoom = max(0.15, min(10.0, value))
        self.pan_x = cx - old_ix * self.zoom
        self.pan_y = cy - old_iy * self.zoom
        self._redraw_canvas()
        self.zoom_label.config(text=f"Zoom: {int(self.zoom*100)}%")
        self._update_status()

    def fit_to_screen(self):
        cw = max(1, self.canvas.winfo_width() - 20)
        ch = max(1, self.canvas.winfo_height() - 20)
        self.zoom = min(cw / self.canvas_width, ch / self.canvas_height) * 0.95
        self.pan_x = (self.canvas.winfo_width() - self.canvas_width * self.zoom) / 2
        self.pan_y = (self.canvas.winfo_height() - self.canvas_height * self.zoom) / 2
        self._redraw_canvas()
        self.zoom_label.config(text=f"Zoom: {int(self.zoom*100)}%")
        self._update_status()

    def start_pan(self, event):
        self.is_panning = True
        self.pan_start = (event.x, event.y, self.pan_x, self.pan_y)
        self.canvas.config(cursor="fleur")

    def do_pan(self, event):
        if self.is_panning and self.pan_start:
            dx = event.x - self.pan_start[0]
            dy = event.y - self.pan_start[1]
            self.pan_x = self.pan_start[2] + dx
            self.pan_y = self.pan_start[3] + dy
            self._redraw_canvas()

    def end_pan(self, event):
        self.is_panning = False
        self.pan_start = None
        self.canvas.config(cursor="cross")

    def space_down(self, event):
        self.space_pressed = True
        self.canvas.config(cursor="fleur")

    def space_up(self, event):
        self.space_pressed = False
        if not self.is_panning:
            self.canvas.config(cursor="cross")

    # ============================================================
    # FERRAMENTAS
    # ============================================================
    def set_tool(self, tool):
        self.current_tool = tool
        self._update_tool_buttons()
        cursors = {
            "brush": "cross", "eraser": "dotbox",
            "rect": "cross", "lasso": "cross",
            "wand": "target", "select_brush": "pencil"
        }
        self.canvas.config(cursor=cursors.get(tool, "cross"))
        self.canvas.delete("brush_preview")
        self._update_status()

    def _update_tool_buttons(self):
        mapping = {
            "brush": self.btn_brush, "eraser": self.btn_eraser,
            "rect": self.btn_rect, "lasso": self.btn_lasso,
            "wand": self.btn_wand, "select_brush": self.btn_selbrush
        }
        active_bg = "#4a90d9" if self.dark_mode else "#a0d0ff"
        for t, btn in mapping.items():
            if t == self.current_tool:
                btn.config(relief=tk.SUNKEN, bg=active_bg)
            else:
                normal = "#3c3c3c" if self.dark_mode else "#f0f0f0"
                if t == "select_brush":
                    normal = "#2d5a2d" if self.dark_mode else "#d0f0d0"
                btn.config(relief=tk.RAISED, bg=normal)

    def _update_mode_button_style(self):
        if self.selection_mode == "new":
            self.btn_mode.config(text="  Novo  ", bg="#ffe0a0" if not self.dark_mode else "#8a6d1d")
        elif self.selection_mode == "add":
            self.btn_mode.config(text="  +  Adicionar  ", bg="#a0ffa0" if not self.dark_mode else "#2d6b2d")
        else:
            self.btn_mode.config(text="  −  Subtrair  ", bg="#ffa0a0" if not self.dark_mode else "#8b2e2e")

    def toggle_selection_mode(self):
        if self.selection_mode == "new":
            self.selection_mode = "add"
        elif self.selection_mode == "add":
            self.selection_mode = "subtract"
        else:
            self.selection_mode = "new"
        self._update_mode_button_style()
        self._update_status()

    def update_brush_size(self, val):
        self.brush_size = int(val)

    def update_tolerance(self, val):
        self.wand_tolerance = int(val)

    def choose_color(self):
        c = colorchooser.askcolor(color=self.brush_color)[1]
        if c:
            self.brush_color = c
            self.color_preview.config(bg=c)

    # ============================================================
    # EVENTOS DE MOUSE
    # ============================================================
    def on_motion(self, event):
        if self.current_tool not in ("brush", "eraser", "select_brush") or self.is_panning:
            self.canvas.delete("brush_preview")
            return
        self.canvas.delete("brush_preview")
        r = (self.brush_size * self.zoom) / 2
        color = "#00e5ff"
        self.canvas.create_oval(event.x-r, event.y-r, event.x+r, event.y+r,
                                outline=color, width=1.5, tags="brush_preview")
        s = 4
        self.canvas.create_line(event.x-s, event.y, event.x+s, event.y, fill=color, tags="brush_preview")
        self.canvas.create_line(event.x, event.y-s, event.x, event.y+s, fill=color, tags="brush_preview")

    def on_press(self, event):
        if self.space_pressed:
            self.start_pan(event)
            return
        ix, iy = self.canvas_to_image(event.x, event.y)
        self.last_x, self.last_y = ix, iy
        self.temp_points = [(ix, iy)]
        self.rect_start = (ix, iy)
        self.rect_start_screen = (event.x, event.y)

        if self.current_tool == "wand":
            self.magic_wand(ix, iy)
        elif self.current_tool in ("brush", "eraser", "select_brush"):
            self._paint_at(ix, iy)

    def on_drag(self, event):
        if self.is_panning or self.space_pressed:
            self.do_pan(event)
            return
        ix, iy = self.canvas_to_image(event.x, event.y)

        if self.current_tool in ("brush", "eraser", "select_brush"):
            self._paint_line(self.last_x, self.last_y, ix, iy)
            self.last_x, self.last_y = ix, iy
            self.on_motion(event)
        elif self.current_tool == "rect":
            self.canvas.delete("temp_sel")
            x0, y0 = self.rect_start_screen
            self.canvas.create_rectangle(x0, y0, event.x, event.y,
                                         outline="#00ccff", width=2, dash=(5, 3), tags="temp_sel")
        elif self.current_tool == "lasso":
            self.temp_points.append((ix, iy))
            self.canvas.delete("temp_sel")
            screen_pts = []
            for px, py in self.temp_points:
                sx, sy = self.image_to_canvas(px, py)
                screen_pts.extend([sx, sy])
            if len(screen_pts) >= 4:
                self.canvas.create_line(screen_pts, fill="#00ccff", width=2, tags="temp_sel", smooth=True)

    def on_release(self, event):
        if self.is_panning or self.space_pressed:
            self.end_pan(event)
            return
        ix, iy = self.canvas_to_image(event.x, event.y)

        if self.current_tool == "rect" and self.rect_start:
            x0, y0 = self.rect_start
            self._apply_rect_selection(x0, y0, ix, iy)
            self.canvas.delete("temp_sel")
        elif self.current_tool == "lasso" and len(self.temp_points) > 2:
            self._apply_lasso_selection(self.temp_points)
            self.canvas.delete("temp_sel")

        self.last_x = self.last_y = None
        self.temp_points = []
        self.rect_start = None
        self._selbrush_started = False
        self._redraw_canvas()

    # ============================================================
    # PINTURA (com clipping na seleção)
    # ============================================================
    def _paint_at(self, x, y):
        self._paint_line(x, y, x, y)

    def _paint_line(self, x0, y0, x1, y1):
        if self.current_tool == "select_brush":
            self._paint_selection_brush(x0, y0, x1, y1)
        else:
            self._paint_on_layer(x0, y0, x1, y1)
        self._redraw_canvas()

    def _paint_on_layer(self, x0, y0, x1, y1):
        if not self.layers:
            return
        layer = self.layers[self.active_layer]
        w, h = layer["image"].size

        stroke = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        sdraw = ImageDraw.Draw(stroke)

        if self.current_tool == "eraser":
            self._draw_stroke(sdraw, x0, y0, x1, y1, self.brush_size, (255, 255, 255, 255))
            if self.selection_mask is not None:
                alpha = stroke.split()[3]
                alpha = ImageChops.multiply(alpha, self.selection_mask)
                stroke.putalpha(alpha)
            r, g, b, a = layer["image"].split()
            stroke_a = stroke.split()[3]
            a = ImageChops.subtract(a, stroke_a)
            layer["image"] = Image.merge("RGBA", (r, g, b, a))
        else:
            color = self._rgba_color()
            self._draw_stroke(sdraw, x0, y0, x1, y1, self.brush_size, color)
            if self.selection_mask is not None:
                alpha = stroke.split()[3]
                alpha = ImageChops.multiply(alpha, self.selection_mask)
                stroke.putalpha(alpha)
            layer["image"] = Image.alpha_composite(layer["image"], stroke)

    def _paint_selection_brush(self, x0, y0, x1, y1):
        if self.selection_mask is None:
            self.selection_mask = Image.new("L", (self.canvas_width, self.canvas_height), 0)
        stroke = Image.new("L", self.selection_mask.size, 0)
        sdraw = ImageDraw.Draw(stroke)
        self._draw_stroke(sdraw, x0, y0, x1, y1, self.brush_size, 255)

        if self.selection_mode == "new":
            if not self._selbrush_started:
                self.selection_mask = stroke
                self._selbrush_started = True
            else:
                self.selection_mask = ImageChops.lighter(self.selection_mask, stroke)
        elif self.selection_mode == "add":
            self.selection_mask = ImageChops.lighter(self.selection_mask, stroke)
        else:
            inv = ImageChops.invert(stroke)
            self.selection_mask = ImageChops.darker(self.selection_mask, inv)

    def _draw_stroke(self, draw, x0, y0, x1, y1, size, color):
        draw.line([x0, y0, x1, y1], fill=color, width=size, joint="curve")
        r = max(1, size // 2)
        draw.ellipse([x0-r, y0-r, x0+r, y0+r], fill=color)
        draw.ellipse([x1-r, y1-r, x1+r, y1+r], fill=color)

    def _rgba_color(self):
        if isinstance(self.brush_color, str):
            rgb = ImageColor.getrgb(self.brush_color)
            return (*rgb, 255)
        return self.brush_color

    # ============================================================
    # SELEÇÃO
    # ============================================================
    def _apply_to_mask(self, new_mask):
        if self.selection_mask is None or self.selection_mode == "new":
            self.selection_mask = new_mask
        elif self.selection_mode == "add":
            self.selection_mask = ImageChops.lighter(self.selection_mask, new_mask)
        else:
            inv = ImageChops.invert(new_mask)
            self.selection_mask = ImageChops.darker(self.selection_mask, inv)
        self._selbrush_started = False
        self._update_status()

    def _apply_rect_selection(self, x0, y0, x1, y1):
        x0, x1 = sorted([max(0, x0), min(self.canvas_width-1, x1)])
        y0, y1 = sorted([max(0, y0), min(self.canvas_height-1, y1)])
        mask = Image.new("L", (self.canvas_width, self.canvas_height), 0)
        ImageDraw.Draw(mask).rectangle([x0, y0, x1, y1], fill=255)
        self._apply_to_mask(mask)

    def _apply_lasso_selection(self, points):
        mask = Image.new("L", (self.canvas_width, self.canvas_height), 0)
        ImageDraw.Draw(mask).polygon(points, fill=255)
        self._apply_to_mask(mask)

    def magic_wand(self, x, y):
        if not self.layers:
            return
        composite = self._get_composite().convert("RGB")
        if not (0 <= x < composite.width and 0 <= y < composite.height):
            return
        target = composite.getpixel((x, y))
        mask = self._flood_fill(composite, x, y, target, self.wand_tolerance)
        self._apply_to_mask(mask)
        self._redraw_canvas()

    def _flood_fill(self, img, x, y, target_color, tolerance):
        w, h = img.size
        mask = Image.new("L", (w, h), 0)
        pixels = img.load()
        mask_px = mask.load()

        def dist(c1, c2):
            return abs(c1[0]-c2[0]) + abs(c1[1]-c2[1]) + abs(c1[2]-c2[2])

        queue = deque([(x, y)])
        visited = {(x, y)}

        while queue:
            cx, cy = queue.popleft()
            if dist(pixels[cx, cy], target_color) <= tolerance * 3:
                mask_px[cx, cy] = 255
                for nx, ny in ((cx+1,cy),(cx-1,cy),(cx,cy+1),(cx,cy-1)):
                    if 0 <= nx < w and 0 <= ny < h and (nx, ny) not in visited:
                        visited.add((nx, ny))
                        queue.append((nx, ny))
        return mask

    def select_all(self):
        self.selection_mask = Image.new("L", (self.canvas_width, self.canvas_height), 255)
        self._selbrush_started = False
        self._redraw_canvas()
        self._update_status()

    def clear_selection(self):
        self.selection_mask = None
        self._selbrush_started = False
        self._redraw_canvas()
        self._update_status()

    def invert_selection(self):
        if self.selection_mask is None:
            self.select_all()
        else:
            self.selection_mask = ImageChops.invert(self.selection_mask)
            self._redraw_canvas()
            self._update_status()

    # ============================================================
    # CAMADAS
    # ============================================================
    def _add_layer(self, name=None, white=False, image=None):
        if name is None:
            name = f"Camada {len(self.layers)+1}"
        if image is None:
            img = Image.new("RGBA", (self.canvas_width, self.canvas_height),
                            (255, 255, 255, 255) if white else (0, 0, 0, 0))
        else:
            img = image.convert("RGBA")
            if img.size != (self.canvas_width, self.canvas_height):
                img = img.resize((self.canvas_width, self.canvas_height), Image.LANCZOS)
        self.layers.append({"name": name, "image": img, "visible": True, "opacity": 1.0})
        self.active_layer = len(self.layers) - 1
        return self.layers[-1]

    def new_layer(self):
        name = simpledialog.askstring("Nova Camada", "Nome:", initialvalue=f"Camada {len(self.layers)+1}")
        if name:
            self._add_layer(name)
            self._update_layers_list()
            self._redraw_canvas()
            self._update_status()

    def duplicate_layer(self):
        if not self.layers: return
        src = self.layers[self.active_layer]
        self._add_layer(name=src["name"]+" cópia", image=src["image"].copy())
        self.layers[-1]["visible"] = src["visible"]
        self._update_layers_list()
        self._redraw_canvas()

    def delete_layer(self):
        if len(self.layers) <= 1:
            messagebox.showwarning("Aviso", "Não é possível excluir a última camada.")
            return
        del self.layers[self.active_layer]
        self.active_layer = min(self.active_layer, len(self.layers)-1)
        self._update_layers_list()
        self._redraw_canvas()
        self._update_status()

    def move_layer_up(self):
        if self.active_layer >= len(self.layers)-1: return
        i = self.active_layer
        self.layers[i], self.layers[i+1] = self.layers[i+1], self.layers[i]
        self.active_layer += 1
        self._update_layers_list()
        self._redraw_canvas()

    def move_layer_down(self):
        if self.active_layer <= 0: return
        i = self.active_layer
        self.layers[i], self.layers[i-1] = self.layers[i-1], self.layers[i]
        self.active_layer -= 1
        self._update_layers_list()
        self._redraw_canvas()

    def toggle_visibility(self):
        if not self.layers: return
        self.layers[self.active_layer]["visible"] = not self.layers[self.active_layer]["visible"]
        self._update_layers_list()
        self._redraw_canvas()

    def on_layer_select(self, event):
        sel = self.layers_listbox.curselection()
        if sel:
            self.active_layer = len(self.layers) - 1 - sel[0]
            self._update_status()

    def _update_layers_list(self):
        self.layers_listbox.delete(0, tk.END)
        for i in range(len(self.layers)-1, -1, -1):
            layer = self.layers[i]
            prefix = "👁 " if layer["visible"] else "🚫 "
            self.layers_listbox.insert(tk.END, prefix + layer["name"])
            if i == self.active_layer:
                self.layers_listbox.selection_set(len(self.layers)-1-i)

    # ============================================================
    # DESENHO
    # ============================================================
    def _get_composite(self):
        composite = Image.new("RGBA", (self.canvas_width, self.canvas_height), (0, 0, 0, 0))
        for layer in self.layers:
            if layer["visible"]:
                img = layer["image"]
                if layer["opacity"] < 1.0:
                    alpha = img.split()[3]
                    alpha = ImageEnhance.Brightness(alpha).enhance(layer["opacity"])
                    img = img.copy()
                    img.putalpha(alpha)
                composite = Image.alpha_composite(composite, img)
        return composite

    def _redraw_canvas(self):
        composite = self._get_composite()
        display = Image.new("RGB", composite.size, "white")
        display.paste(composite, mask=composite.split()[3] if composite.mode == "RGBA" else None)

        if self.selection_mask is not None:
            overlay = Image.new("RGBA", display.size, (0, 0, 0, 0))
            blue = Image.new("RGBA", display.size, (0, 160, 255, self.selection_opacity))
            overlay.paste(blue, mask=self.selection_mask)
            display = Image.alpha_composite(display.convert("RGBA"), overlay).convert("RGB")

            edge = self.selection_mask.filter(ImageFilter.FIND_EDGES)
            edge = edge.point(lambda p: 255 if p > 20 else 0)
            edge_colored = Image.new("RGB", display.size, (0, 200, 255))
            display.paste(edge_colored, mask=edge)

        if abs(self.zoom - 1.0) > 0.001:
            new_size = (max(1, int(display.width * self.zoom)),
                        max(1, int(display.height * self.zoom)))
            resample = Image.NEAREST if self.zoom >= 1.8 else Image.BILINEAR
            display = display.resize(new_size, resample)

        self.photo = ImageTk.PhotoImage(display)
        self.canvas.delete("all")
        self.canvas.create_image(self.pan_x, self.pan_y, anchor=tk.NW, image=self.photo)

    def _update_status(self):
        tool_names = {
            "brush": "Pincel", "eraser": "Borracha",
            "rect": "Retângulo", "lasso": "Seleção Livre",
            "wand": "Varinha Mágica", "select_brush": "Seleção Pincel ★"
        }
        mode_names = {"new": "Novo", "add": "+ Adicionar", "subtract": "− Subtrair"}
        sel = "ativa" if self.selection_mask is not None else "nenhuma"
        layer_name = self.layers[self.active_layer]["name"] if self.layers else "-"
        self.status.config(
            text=f"Ferramenta: {tool_names.get(self.current_tool)}  |  "
                 f"Modo: {mode_names[self.selection_mode]}  |  "
                 f"Camada: {layer_name}  |  Seleção: {sel}  |  Zoom: {int(self.zoom*100)}%"
        )

    # ============================================================
    # ARQUIVO
    # ============================================================
    def new_image(self):
        if messagebox.askyesno("Novo", "Descartar o trabalho atual?"):
            self.layers.clear()
            self.selection_mask = None
            self.zoom = 1.0
            self.pan_x = self.pan_y = 0
            self._add_layer("Camada 1", white=True)
            self._update_layers_list()
            self._redraw_canvas()
            self.zoom_label.config(text="Zoom: 100%")
            self._update_status()

    def open_image(self):
        path = filedialog.askopenfilename(filetypes=[("Imagens", "*.png *.jpg *.jpeg *.bmp *.webp"), ("Todos", "*.*")])
        if not path: return
        try:
            img = Image.open(path)
            choice = messagebox.askyesnocancel("Abrir", "Sim = substituir tudo\nNão = nova camada")
            if choice is None: return
            if choice:
                self.layers.clear()
                self.selection_mask = None
            self._add_layer(name=path.split("/")[-1].split("\\")[-1], image=img)
            self.zoom = 1.0
            self.pan_x = self.pan_y = 0
            self._update_layers_list()
            self._redraw_canvas()
            self.zoom_label.config(text="Zoom: 100%")
            self._update_status()
        except Exception as e:
            messagebox.showerror("Erro", str(e))

    def save_image(self):
        self.save_image_as()

    def save_image_as(self):
        path = filedialog.asksaveasfilename(defaultextension=".png",
                                            filetypes=[("PNG", "*.png"), ("JPEG", "*.jpg"), ("Todos", "*.*")])
        if not path: return
        try:
            composite = self._get_composite()
            if path.lower().endswith((".jpg", ".jpeg")):
                bg = Image.new("RGB", composite.size, "white")
                bg.paste(composite, mask=composite.split()[3])
                bg.save(path, quality=95)
            else:
                composite.save(path)
            messagebox.showinfo("Sucesso", f"Salvo em:\n{path}")
        except Exception as e:
            messagebox.showerror("Erro", str(e))


if __name__ == "__main__":
    root = tk.Tk()
    app = SimpleImageEditor(root)
    root.mainloop()