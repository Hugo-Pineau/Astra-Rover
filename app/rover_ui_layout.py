"""rover_ui_layout.py — app-shell layout widgets (VS Code / Linear style)."""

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
    "bg": "#090c10",
    "sidebar": "#0d1117",
    "panel": "#131924",
    "raised": "#1c2434",
    "border": "#283244",
    "text": "#f0f6fc",
    "muted": "#8b949e",
    "accent": "#38bdf8",
    "ok": "#34d399",
    "warn": "#fbbf24",
    "err": "#f87171",
}

UI = "Segoe UI"


def _colors(colors=None):
    merged = dict(DEFAULT_COLORS)
    if colors:
        merged.update(colors)
    return merged


def _shade(hexcol, f):
    hexcol = hexcol.lstrip("#")
    r, g, b = (int(hexcol[i:i + 2], 16) for i in (0, 2, 4))
    if f >= 0:
        r += (255 - r) * f; g += (255 - g) * f; b += (255 - b) * f
    else:
        r *= 1 + f; g *= 1 + f; b *= 1 + f
    return "#%02x%02x%02x" % (int(r), int(g), int(b))


def _round_rect(canvas, x0, y0, x1, y1, r, **kw):
    r = max(0.0, min(float(r), (x1 - x0) / 2.0, (y1 - y0) / 2.0))
    pts = [x0 + r, y0, x1 - r, y0,
           x1, y0, x1, y0 + r,
           x1, y1 - r, x1, y1,
           x1 - r, y1, x0 + r, y1,
           x0, y1, x0, y1 - r,
           x0, y0 + r, x0, y0]
    return canvas.create_polygon(pts, smooth=True, **kw)


class Card(tk.Canvas):
    """Carte moderne a coins arrondis avec separateur de titre."""

    TITLE_FONT = (UI, 8, "bold")
    TITLE_H = 24

    def __init__(self, parent, title="", colors=None, radius=10, pad=14,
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

    def set_title(self, t):
        self._title = t
        self._place_inner()
        self._redraw()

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
        self.delete("bg")
        self.delete("title")
        if w < 6 or h < 6:
            return
        _round_rect(self, 1, 1, w - 2, h - 2, self._radius,
                    fill=c["panel"], outline=c["border"], width=1, tags="bg")
        th = self._title_h()
        if self._title:
            self.create_text(self._pad, self._pad + 6,
                             text=self._title.upper(), anchor="w",
                             fill=c["muted"], font=self.TITLE_FONT, tags="title")
            self.create_line(self._pad, self._pad + th - 4,
                             w - self._pad, self._pad + th - 4,
                             fill=c["border"], tags="title")


class Sidebar(tk.Frame):
    """Barre de navigation verticale epuree facon Linear / VS Code."""

    ITEM_H = 62

    def __init__(self, parent, items=(), on_select=None, colors=None,
                 width=74, **kw):
        self.colors = _colors(colors)
        c = self.colors
        opts = dict(bg=c["sidebar"], width=width)
        opts.update(kw)
        super().__init__(parent, **opts)
        self.pack_propagate(False)
        self.grid_propagate(False)
        tk.Frame(self, bg=c["border"], width=1).pack(side="right", fill="y")
        self._width = width
        self.on_select = on_select
        self._items = {}
        self._order = []
        self._current = None
        for icon, label, key in items:
            self._add(icon, label, key)
        if self._order:
            self.select(self._order[0], fire=False)

    def select(self, key, fire=True):
        if key not in self._items:
            return
        self._current = key
        c = self.colors
        for k, it in self._items.items():
            active = (k == key)
            bg = c["raised"] if active else c["sidebar"]
            ic_fg = c["accent"] if active else c["muted"]
            cap_fg = c["text"] if active else c["muted"]
            it["frame"].configure(bg=bg)
            it["icon"].configure(bg=bg, fg=ic_fg)
            it["cap"].configure(bg=bg, fg=cap_fg,
                               font=(UI, 8, "bold") if active else (UI, 8))
            if active:
                it["bar"].pack(side="left", fill="y")
            else:
                it["bar"].pack_forget()
        if fire and self.on_select:
            self.on_select(key)

    def current(self):
        return self._current

    def _add(self, icon, label, key):
        c = self.colors
        f = tk.Frame(self, bg=c["sidebar"], height=self.ITEM_H, cursor="hand2")
        bar = tk.Frame(f, bg=c["accent"], width=3)
        ic = tk.Label(f, text=icon, font=(UI, 18), bg=c["sidebar"],
                      fg=c["muted"], cursor="hand2")
        ic.place(relx=0.5, y=8, anchor="n")
        cap = tk.Label(f, text=label, font=(UI, 8), bg=c["sidebar"],
                       fg=c["muted"], cursor="hand2")
        cap.place(relx=0.5, rely=1.0, y=-6, anchor="s")
        f.pack(fill="x", pady=1)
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
        bg = _shade(c["sidebar"], 0.14) if on else c["sidebar"]
        it = self._items[key]
        it["frame"].configure(bg=bg)
        it["icon"].configure(bg=bg)
        it["cap"].configure(bg=bg)


class TopBar(tk.Frame):
    def __init__(self, parent, title="Rover Astra", colors=None, height=54,
                 **kw):
        self.colors = _colors(colors)
        c = self.colors
        opts = dict(bg=c["sidebar"], height=height)
        opts.update(kw)
        super().__init__(parent, **opts)
        self.pack_propagate(False)
        self.grid_propagate(False)
        self._height = height
        tk.Frame(self, bg=c["border"], height=1).pack(side="bottom", fill="x")
        self.right = tk.Frame(self, bg=c["sidebar"])
        self.right.pack(side="right", padx=14, fill="y")
        left = tk.Frame(self, bg=c["sidebar"])
        left.pack(side="left", padx=16, fill="y")
        self.dot = tk.Canvas(left, width=10, height=10, bg=c["sidebar"],
                             highlightthickness=0)
        self.dot.create_oval(0, 0, 10, 10, fill=c["accent"], outline="")
        self.dot.pack(side="left", padx=(0, 10))
        self.title_label = tk.Label(left, text=title, font=(UI, 14, "bold"),
                                    bg=c["sidebar"], fg=c["text"])
        self.title_label.pack(side="left")


class StatusPill(tk.Label):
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
    def __init__(self, parent, colors=None, height=30, **kw):
        self.colors = _colors(colors)
        c = self.colors
        opts = dict(bg=c["sidebar"], height=height)
        opts.update(kw)
        super().__init__(parent, **opts)
        self.pack_propagate(False)
        self.grid_propagate(False)
        self._height = height
        tk.Frame(self, bg=c["border"], height=1).pack(side="top", fill="x")
        self._row = tk.Frame(self, bg=c["sidebar"])
        self._row.pack(side="left", fill="both", expand=True, padx=12)
        self._count = 0

    def add_item(self, text=""):
        self._sep()
        self._count += 1
        lbl = tk.Label(self._row, text=text, font=(UI, 9),
                       fg=self.colors["muted"], bg=self.colors["sidebar"])
        lbl.pack(side="left", anchor="w")
        return lbl

    def add_pill(self):
        self._sep()
        self._count += 1
        pill = StatusPill(self._row, colors=self.colors)
        pill.pack(side="left", anchor="w")
        return pill

    def _sep(self):
        if self._count:
            tk.Label(self._row, text="│", font=(UI, 9),
                     fg=self.colors["border"],
                     bg=self.colors["sidebar"]).pack(side="left", padx=8,
                                                     anchor="w")


class _SegButton(tk.Button):
    FONT = (UI, 9, "bold")

    def __init__(self, parent, text, track, colors, command=None):
        self.colors = colors
        self._command = command
        self._selected = False
        self._track = track
        super().__init__(parent, text=text, font=self.FONT, relief="flat", bd=0,
                         highlightthickness=0, cursor="hand2",
                         bg=track, fg=colors["muted"],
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
            self.configure(bg=self._track, fg=c["muted"],
                           activebackground=_shade(self._track, 0.14),
                           activeforeground=c["text"])

    def _set_hover(self, h):
        if self._selected:
            return
        self.configure(bg=_shade(self._track, 0.14) if h else self._track,
                       fg=self.colors["text"] if h else self.colors["muted"])

    def _click(self):
        if self._command:
            self._command()


class SegmentedControl(tk.Frame):
    def __init__(self, parent, options=(), on_change=None, colors=None, **kw):
        self.colors = _colors(colors)
        c = self.colors
        self._track = _shade(c["panel"], -0.25)
        opts = dict(bg=self._track, highlightbackground=c["border"], highlightthickness=1)
        opts.update(kw)
        super().__init__(parent, **opts)
        self.on_change = on_change
        self._btns = {}
        self._order = []
        self._current = None
        for key, label in options:
            b = _SegButton(self, label, self._track, self.colors,
                           command=lambda k=key: self.select(k))
            b.pack(side="left", padx=2, pady=2)
            self._btns[key] = b
            self._order.append(key)
        if self._order:
            self.select(self._order[0], fire=False)

    def select(self, key, fire=True):
        if key not in self._btns:
            return
        self._current = key
        for k, b in self._btns.items():
            b.set_selected(k == key)
        if fire and self.on_change:
            self.on_change(key)

    def current(self):
        return self._current