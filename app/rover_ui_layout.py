"""rover_ui_layout.py — app-shell layout widgets (VS Code / Linear style) for a
tkinter dark dashboard.

Standalone module: imports only ``math``, ``tkinter`` and ``tkinter.ttk``.
It does NOT import rover_app, and does not require rover_widgets either — it
carries its own copy of the ``_shade`` color helper.

Default palette (a user-supplied ``colors`` dict is merged over these)::

    bg #0d1117, sidebar #0a0e14, panel #161b27, raised #1f2637,
    border #2d3648, text #e6edf3, muted #8b98a9, accent #4cc2ff,
    ok #3ddc84, warn #ffb454, err #ff5c6c

Widgets:
    Card              rounded-rect panel with an uppercase muted title;
                      ttk/tk widgets go into ``card.inner``
    Sidebar           vertical icon bar; the active item gets a 3px accent
                      left bar + lighter bg; ``select(key)`` / ``current()``
    TopBar            title bar: accent dot + bold title on the left,
                      ``self.right`` frame on the right (entries, pills...)
    StatusBar         bottom bar; ``add_item(text)`` -> tk.Label,
                      ``add_pill()`` -> StatusPill, items separated by "│"
    StatusPill        "● text" label; ``set(state, text)`` with state in
                      ok / warn / err / off
    SegmentedControl  exclusive row of rounded buttons (own mini round-button,
                      no rover_widgets dependency); ``select(key)`` / ``current()``

Run directly (``py -3.12 rover_ui_layout.py``) for a self-test that builds a
mini app shell (TopBar + Sidebar + 3 stacked pages with Cards +
SegmentedControls + StatusBar), calls update_idletasks() and prints LAYOUT OK.
"""

import math
import tkinter as tk
from tkinter import ttk

__all__ = [
    "DEFAULT_COLORS",
    "Card",
    "Sidebar",
    "TopBar",
    "StatusBar",
    "StatusPill",
    "SegmentedControl",
]

DEFAULT_COLORS = {
    "bg": "#0d1117",        # window background
    "sidebar": "#0a0e14",   # sidebar / topbar / statusbar chrome
    "panel": "#161b27",     # cards / panels
    "raised": "#1f2637",    # raised controls: buttons, entries, active tab
    "border": "#2d3648",    # hairlines / outlines
    "text": "#e6edf3",      # primary text
    "muted": "#8b98a9",     # secondary text
    "accent": "#4cc2ff",    # blue: primary actions, active markers
    "ok": "#3ddc84",        # green status
    "warn": "#ffb454",      # orange status
    "err": "#ff5c6c",       # red status
}

UI = "Segoe UI"             # UI font family (Tk substitutes if missing)


# ---------------------------------------------------------------- helpers --
def _colors(colors=None):
    """Merge a user-supplied colors dict over DEFAULT_COLORS."""
    merged = dict(DEFAULT_COLORS)
    if colors:
        merged.update(colors)
    return merged


def _shade(hexcol, f):
    """Lighten (f > 0) or darken (f < 0) a #rrggbb color by fraction f.

    Copy of the helper from rover_widgets.py so this module stays
    self-contained.
    """
    hexcol = hexcol.lstrip("#")
    r, g, b = (int(hexcol[i:i + 2], 16) for i in (0, 2, 4))
    if f >= 0:
        r += (255 - r) * f; g += (255 - g) * f; b += (255 - b) * f
    else:
        r *= 1 + f; g *= 1 + f; b *= 1 + f
    return "#%02x%02x%02x" % (int(r), int(g), int(b))


def _round_rect(canvas, x0, y0, x1, y1, r, **kw):
    """Rounded rectangle on a Canvas via a smoothed polygon (true radius)."""
    r = max(0.0, min(float(r), (x1 - x0) / 2.0, (y1 - y0) / 2.0))
    pts = [x0 + r, y0, x1 - r, y0,
           x1, y0 + r, x1, y1 - r,
           x1 - r, y1, x0 + r, y1,
           x0, y1 - r, x0, y0 + r]
    return canvas.create_polygon(pts, smooth=True, **kw)


# ------------------------------------------------------------------- Card --
class Card(tk.Canvas):
    """Rounded-rect panel drawn on a Canvas (canvas bg = colors["bg"]).

    Usage::

        card = Card(parent, "TITRE")
        card.pack(fill="both", expand=True)
        ttk.Label(card.inner, text="...").pack(...)   # content goes in .inner

    The canvas size is configurable via ``configure(width=, height=)``; when
    packed with fill/expand a <Configure> handler redraws the rounded rect and
    resizes ``self.inner`` to fit inside the padding. The title is drawn
    top-left in muted uppercase small font; ``set_title(t)`` changes it.
    """

    TITLE_FONT = (UI, 8, "bold")
    TITLE_H = 18          # reserved title strip height when a title is set

    def __init__(self, parent, title="", colors=None, radius=12, pad=12,
                 width=240, height=140, **kw):
        self.colors = _colors(colors)
        self._radius = radius
        self._pad = pad
        self._title = title
        super().__init__(parent, width=width, height=height,
                         bg=self.colors["bg"], highlightthickness=0, **kw)
        self.inner = tk.Frame(self, bg=self.colors["panel"])
        self._win = self.create_window(self._pad, self._pad + self._title_h(),
                                       window=self.inner, anchor="nw")
        self.bind("<Configure>", self._on_configure)
        self._redraw()

    # -- public API
    def set_title(self, t):
        """Change the card title (redraws + repositions the inner frame)."""
        self._title = t
        self._place_inner()
        self._redraw()

    # -- internals
    def _title_h(self):
        return self.TITLE_H if self._title else 0

    def _size(self):
        w, h = self.winfo_width(), self.winfo_height()
        if w <= 1:
            w = int(self.cget("width"))
        if h <= 1:
            h = int(self.cget("height"))
        return w, h

    def _place_inner(self):
        w, h = self._size()
        th = self._title_h()
        self.coords(self._win, self._pad, self._pad + th)
        self.itemconfigure(self._win,
                           width=max(1, w - 2 * self._pad),
                           height=max(1, h - 2 * self._pad - th))

    def _on_configure(self, event):
        self._redraw(event.width, event.height)
        th = self._title_h()
        self.coords(self._win, self._pad, self._pad + th)
        self.itemconfigure(self._win,
                           width=max(1, event.width - 2 * self._pad),
                           height=max(1, event.height - 2 * self._pad - th))

    def _redraw(self, w=None, h=None):
        if w is None or h is None:
            w, h = self._size()
        c = self.colors
        # ne supprimer QUE les items de decor : delete("all") tuerait aussi la
        # fenetre (create_window) qui heberge self.inner et tout son contenu
        self.delete("bg")
        self.delete("title")
        if w < 4 or h < 4:
            return
        # bord rectangulaire 1 px net (pas de polygone lisse -> pas d'aliasing)
        self.create_rectangle(1, 1, w - 1, h - 1,
                              fill=c["panel"], outline=c["border"], width=1,
                              tags="bg")
        th = self._title_h()
        if self._title:
            self.create_text(self._pad + 2, self._pad + th / 2.0,
                             text=self._title.upper(), anchor="w",
                             fill=c["muted"], font=self.TITLE_FONT, tags="title")


# ---------------------------------------------------------------- Sidebar --
class Sidebar(tk.Frame):
    """Vertical icon bar (VS Code activity-bar style).

    ``items`` is a list of ``(icon, label, key)`` tuples, e.g.
    ``[("\\U0001f5fa", "Carte", "map"), ...]`` — icon is a big emoji (22pt),
    label a small caption under it. Clicking an item calls ``select(key)``,
    which highlights it (3px accent left bar + raised bg) and fires
    ``on_select(key)``. bg = colors["sidebar"].
    """

    ITEM_H = 58

    def __init__(self, parent, items=(), on_select=None, colors=None,
                 width=64, **kw):
        self.colors = _colors(colors)
        c = self.colors
        opts = dict(bg=c["sidebar"], width=width)
        opts.update(kw)
        super().__init__(parent, **opts)
        self.pack_propagate(False)
        self.grid_propagate(False)
        self._width = width
        self.on_select = on_select
        self._items = {}      # key -> {"frame","bar","icon","cap"}
        self._order = []
        self._current = None
        for icon, label, key in items:
            self._add(icon, label, key)
        if self._order:
            self.select(self._order[0], fire=False)

    # -- public API
    def select(self, key, fire=True):
        """Activate item ``key`` (accent bar + lighter bg); fires on_select."""
        if key not in self._items:
            return
        self._current = key
        c = self.colors
        for k, it in self._items.items():
            active = (k == key)
            bg = c["raised"] if active else c["sidebar"]
            fg = c["text"] if active else c["muted"]
            it["frame"].configure(bg=bg)
            it["icon"].configure(bg=bg, fg=fg)
            it["cap"].configure(bg=bg)
            if active:
                it["bar"].pack(side="left", fill="y")
            else:
                it["bar"].pack_forget()
        if fire and self.on_select:
            self.on_select(key)

    def current(self):
        """Key of the currently selected item (or None)."""
        return self._current

    # -- internals
    def _add(self, icon, label, key):
        c = self.colors
        f = tk.Frame(self, bg=c["sidebar"], height=self.ITEM_H)
        bar = tk.Frame(f, bg=c["accent"], width=3)          # visible if active
        ic = tk.Label(f, text=icon, font=(UI, 22), bg=c["sidebar"],
                      fg=c["muted"])
        ic.place(relx=0.5, y=6, anchor="n")
        cap = tk.Label(f, text=label, font=(UI, 7), bg=c["sidebar"],
                       fg=c["muted"])
        cap.place(relx=0.5, rely=1.0, y=-3, anchor="s")
        f.pack(fill="x")
        for w in (f, ic, cap):
            w.bind("<Button-1>", lambda e, k=key: self.select(k))
            w.bind("<Enter>", lambda e, k=key: self._hover(k, True))
            w.bind("<Leave>", lambda e, k=key: self._hover(k, False))
        self._items[key] = {"frame": f, "bar": bar, "icon": ic, "cap": cap}
        self._order.append(key)

    def _hover(self, key, on):
        if key == self._current:
            return
        c = self.colors
        bg = _shade(c["sidebar"], 0.18) if on else c["sidebar"]
        it = self._items[key]
        it["frame"].configure(bg=bg)
        it["icon"].configure(bg=bg)
        it["cap"].configure(bg=bg)


# ----------------------------------------------------------------- TopBar --
class TopBar(tk.Frame):
    """Title bar: accent dot + bold 15pt title on the left, ``self.right``
    frame on the right (pack entries / pill buttons there). bg = sidebar,
    with a 1px bottom border line. Fixed ``height`` (default 48).
    """

    def __init__(self, parent, title="Rover Astra", colors=None, height=48,
                 **kw):
        self.colors = _colors(colors)
        c = self.colors
        opts = dict(bg=c["sidebar"], height=height)
        opts.update(kw)
        super().__init__(parent, **opts)
        self.pack_propagate(False)
        self.grid_propagate(False)
        self._height = height
        # bottom border hairline
        tk.Frame(self, bg=c["border"], height=1).pack(side="bottom", fill="x")
        # right side (caller packs widgets here)
        self.right = tk.Frame(self, bg=c["sidebar"])
        self.right.pack(side="right", padx=12)
        # left: accent dot + title
        left = tk.Frame(self, bg=c["sidebar"])
        left.pack(side="left", padx=12)
        self.dot = tk.Canvas(left, width=10, height=10, bg=c["sidebar"],
                             highlightthickness=0)
        self.dot.create_oval(0, 0, 10, 10, fill=c["accent"], outline="")
        self.dot.pack(side="left", padx=(0, 8))
        self.title_label = tk.Label(left, text=title, font=(UI, 15, "bold"),
                                    bg=c["sidebar"], fg=c["text"])
        self.title_label.pack(side="left")


# -------------------------------------------------------------- StatusBar --
class StatusPill(tk.Label):
    """Small status pill: ``set(state, text)`` renders "● text" with the dot
    colored by state (ok / warn / err / off -> ok / warn / err / muted),
    9pt bold.
    """

    STATES = ("ok", "warn", "err", "off")

    def __init__(self, parent, colors=None, **kw):
        self.colors = _colors(colors)
        c = self.colors
        opts = dict(text="●", font=(UI, 9, "bold"), bg=c["sidebar"],
                    fg=c["muted"])
        opts.update(kw)
        super().__init__(parent, **opts)
        self._state = "off"
        self._text = ""
        self.set("off", "")

    def set(self, state, text):
        if state not in self.STATES:
            state = "off"
        self._state = state
        self._text = text
        col = self.colors["muted"] if state == "off" else self.colors[state]
        self.configure(fg=col, text="● " + text)

    def state(self):
        return self._state


class StatusBar(tk.Frame):
    """Bottom bar: a row of small muted items separated by "│", with a 1px
    top border. bg = sidebar, fixed ``height`` (default 28).

    ``add_item(text="")`` -> tk.Label (keep the ref and later call
    ``lbl.configure(text=...)``); ``add_pill()`` -> StatusPill.
    """

    def __init__(self, parent, colors=None, height=28, **kw):
        self.colors = _colors(colors)
        c = self.colors
        opts = dict(bg=c["sidebar"], height=height)
        opts.update(kw)
        super().__init__(parent, **opts)
        self.pack_propagate(False)
        self.grid_propagate(False)
        self._height = height
        # top border hairline
        tk.Frame(self, bg=c["border"], height=1).pack(side="top", fill="x")
        self._row = tk.Frame(self, bg=c["sidebar"])
        self._row.pack(side="left", fill="both", expand=True, padx=10)
        self._count = 0

    def add_item(self, text=""):
        """Append a muted text item; returns the tk.Label."""
        self._sep()
        self._count += 1
        lbl = tk.Label(self._row, text=text, font=(UI, 9),
                       fg=self.colors["muted"], bg=self.colors["sidebar"])
        lbl.pack(side="left", anchor="w")
        return lbl

    def add_pill(self):
        """Append a StatusPill; returns it (call ``pill.set(state, text)``)."""
        self._sep()
        self._count += 1
        pill = StatusPill(self._row, colors=self.colors)
        pill.pack(side="left", anchor="w")
        return pill

    def _sep(self):
        if self._count:
            tk.Label(self._row, text="│", font=(UI, 9),
                     fg=self.colors["border"],
                     bg=self.colors["sidebar"]).pack(side="left", padx=6,
                                                     anchor="w")


# ------------------------------------------------------- SegmentedControl --
class _SegButton(tk.Button):
    """Segment button: native flat tk.Button (no canvas -> crisp anti-aliased
    text). Selected = accent fill, else transparent on the track, hover light."""

    FONT = (UI, 9, "bold")

    def __init__(self, parent, text, track, colors, command=None):
        self.colors = colors
        self._command = command
        self._selected = False
        self._track = track
        super().__init__(parent, text=text, font=self.FONT, relief="flat", bd=0,
                         highlightthickness=0, cursor="hand2",
                         bg=track, fg=colors["text"],
                         activebackground=track, activeforeground=colors["text"],
                         padx=12, pady=4,
                         command=self._click)
        self.bind("<Enter>", lambda e: self._set_hover(True))
        self.bind("<Leave>", lambda e: self._set_hover(False))

    def set_selected(self, sel):
        self._selected = bool(sel)
        c = self.colors
        if self._selected:
            self.configure(bg=c["accent"], fg=c["bg"],
                           activebackground=_shade(c["accent"], -0.15),
                           activeforeground=c["bg"])
        else:
            self.configure(bg=self._track, fg=c["text"],
                           activebackground=_shade(self._track, 0.10),
                           activeforeground=c["text"])

    def _set_hover(self, h):
        if self._selected:
            return
        c = self.colors
        self.configure(bg=_shade(self._track, 0.10) if h else self._track)

    def _click(self):
        if self._command:
            self._command()


class SegmentedControl(tk.Frame):
    """Exclusive row of rounded buttons (Linear-style segmented control).

    ``options`` is a list of ``(key, label)`` tuples. The selected segment
    gets an accent fill; clicking a segment calls ``select(key)`` which fires
    ``on_change(key)``. Methods: ``select(key)``, ``current()``.
    The frame bg is a dark inset track derived from colors["panel"].
    """

    def __init__(self, parent, options=(), on_change=None, colors=None, **kw):
        self.colors = _colors(colors)
        c = self.colors
        self._track = _shade(c["panel"], -0.30)
        opts = dict(bg=self._track)
        opts.update(kw)
        super().__init__(parent, **opts)
        self.on_change = on_change
        self._btns = {}
        self._order = []
        self._current = None
        for key, label in options:
            b = _SegButton(self, label, self._track, self.colors,
                           command=lambda k=key: self.select(k))
            b.pack(side="left", padx=2, pady=3)
            self._btns[key] = b
            self._order.append(key)
        if self._order:
            self.select(self._order[0], fire=False)

    def select(self, key, fire=True):
        """Select segment ``key``; fires on_change(key) unless fire=False."""
        if key not in self._btns:
            return
        self._current = key
        for k, b in self._btns.items():
            b.set_selected(k == key)
        if fire and self.on_change:
            self.on_change(key)

    def current(self):
        return self._current


# --------------------------------------------------------------- self-test --
if __name__ == "__main__":
    root = tk.Tk()
    root.title("rover_ui_layout self-test")
    root.geometry("1000x700")
    c = DEFAULT_COLORS
    root.configure(bg=c["bg"])

    # dark entry style for the ttk.Entry used in the top bar
    style = ttk.Style(root)
    try:
        style.theme_use("clam")
    except tk.TclError:
        pass
    style.configure("TEntry", fieldbackground=c["raised"],
                    foreground=c["text"], background=c["raised"],
                    bordercolor=c["border"], insertcolor=c["text"])

    # ---- top bar -----------------------------------------------------------
    top = TopBar(root, title="Rover Astra")
    top.pack(side="top", fill="x")
    entry = ttk.Entry(top.right, width=18, style="TEntry")
    entry.insert(0, "Rechercher…")
    entry.pack(side="left", padx=(0, 8))
    top_pill = StatusPill(top.right)
    top_pill.pack(side="left")
    top_pill.set("ok", "LINK OK")

    # ---- status bar (packed before main so main gets the remaining space) --
    status = StatusBar(root)
    status.pack(side="bottom", fill="x")
    it_port = status.add_item("COM3")
    it_baud = status.add_item("115200 Bd")
    it_build = status.add_item("BUILD 1397")
    st_pill = status.add_pill()
    st_pill.set("ok", "LINK OK")

    # ---- main area: sidebar + 3 stacked pages ------------------------------
    main = tk.Frame(root, bg=c["bg"])
    main.pack(side="top", fill="both", expand=True)

    pages, cards, segs = {}, {}, {}

    def on_select(key):
        print("sidebar select:", key)
        pages[key].tkraise()

    side = Sidebar(
        main,
        items=[
            ("\U0001F5FA", "Carte", "map"),          # 🗺
            ("\U0001F4E1", "Télémétrie", "telemetry"),  # 📡
            ("\u2699\uFE0F", "Réglages", "settings"),   # ⚙️
        ],
        on_select=on_select,
        width=64,
    )
    side.pack(side="left", fill="y")

    content = tk.Frame(main, bg=c["bg"])
    content.pack(side="left", fill="both", expand=True)
    content.rowconfigure(0, weight=1)
    content.columnconfigure(0, weight=1)

    for key, title, opts in (
        ("map", "CARTE",
         [("sat", "Satellite"), ("plan", "Plan"), ("relief", "Relief")]),
        ("telemetry", "TÉLÉMÉTRIE", [("live", "Live"), ("log", "Historique")]),
        ("settings", "RÉGLAGES",
         [("general", "Général"), ("advanced", "Avancé")]),
    ):
        page = tk.Frame(content, bg=c["bg"])
        page.grid(row=0, column=0, sticky="nsew")
        card = Card(page, title=title)
        card.pack(fill="both", expand=True, padx=12, pady=12)
        tk.Label(card.inner,
                 text=f"Page « {key} » — contenu dans card.inner",
                 bg=c["panel"], fg=c["text"], font=(UI, 11)
                 ).pack(anchor="w", padx=6, pady=(6, 0))
        # exercise the colors= merge on one page (violet accent)
        seg_colors = {"accent": "#7c5cff"} if key == "settings" else None
        seg = SegmentedControl(
            card.inner, options=opts, colors=seg_colors,
            on_change=lambda k, p=key: print("segment", p, "->", k))
        seg.pack(anchor="w", padx=6, pady=8)
        pages[key] = page
        cards[key] = card
        segs[key] = seg

    # ---- exercise the public APIs ------------------------------------------
    side.select("map")                                # fires on_select -> tkraise
    segs["map"].select("sat")                         # fires on_change
    cards["settings"].set_title("RÉGLAGES / AVANCÉ")  # set_title redraw
    cards["settings"].set_title("RÉGLAGES")
    cards["map"].configure(width=600, height=400)     # configure(width,height)
    it_baud.configure(text="115200 Bd ✓")            # status item update
    it_port.configure(text="COM3 · open")
    st_pill.set("warn", "BATT 22%")                   # pill states
    st_pill.set("err", "SONAR KO")
    st_pill.set("off", "IDLE")
    st_pill.set("ok", "LINK OK")
    print("sidebar current:", side.current(),
          "| segment current:", segs["map"].current(),
          "| pill state:", st_pill.state())

    root.update_idletasks()
    print("LAYOUT OK")
    root.destroy()
