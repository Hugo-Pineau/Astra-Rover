"""rover_widgets.py — reusable custom dark-theme tkinter widgets for the rover dashboard."""

import math
import time
import tkinter as tk
from tkinter import ttk

__all__ = [
    "DEFAULT_COLORS",
    "HeadingDial",
    "BatteryGauge",
    "LogPane",
    "StatCard",
    "DirectionPad",
    "RoundButton",
    "RssiGauge",
    "MotorBars",
]

DEFAULT_COLORS = {
    "bg": "#090c10",
    "sidebar": "#0d1117",
    "panel": "#131924",
    "raised": "#1c2434",
    "border": "#283244",
    "text": "#f0f6fc",
    "accent": "#38bdf8",
    "ok": "#34d399",
    "warn": "#fbbf24",
    "err": "#f87171",
    "muted": "#8b949e",
    "on_accent": "#090c10",
}

MONO = "Consolas"
UI = "Segoe UI"
SONAR_ORANGE = "#fb923c"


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


class HeadingDial(tk.Canvas):
    """Compas haute lisibilite avec graduations fines et lecture centrale."""

    def __init__(self, parent, size=190, colors=None, **kw):
        self.colors = _colors(colors)
        self.size = size
        self._heading = 0.0
        super().__init__(parent, width=size, height=size,
                         bg=self.colors["panel"], highlightthickness=0, **kw)
        self.set_heading(0.0)

    def set_heading(self, deg):
        self._heading = float(deg) % 360.0
        self._redraw()

    def get_heading(self):
        return self._heading

    def _redraw(self):
        c = self.colors
        self.delete("all")
        s = self.size
        cx = cy = s / 2.0
        r = s / 2.0 - 12.0
        self.create_oval(cx - r - 3, cy - r - 3, cx + r + 3, cy + r + 3,
                         fill=c["bg"], outline=c["border"], width=1)
        self.create_oval(cx - r + 2, cy - r + 2, cx + r - 2, cy + r - 2,
                         outline=c["raised"], width=6)
        for i in range(36):
            deg = i * 10.0
            a = math.radians(deg - 90.0)
            major = (i % 9 == 0)
            med = (i % 3 == 0)
            r1 = r - (10 if major else (6 if med else 3))
            r2 = r - 1
            col = c["text"] if major else (c["muted"] if med else c["border"])
            self.create_line(cx + r1 * math.cos(a), cy + r1 * math.sin(a),
                             cx + r2 * math.cos(a), cy + r2 * math.sin(a),
                             fill=col, width=2 if major else 1)
        for deg, letter in ((0, "N"), (90, "E"), (180, "S"), (270, "W")):
            a = math.radians(deg - 90.0)
            rr = r - 20
            self.create_text(cx + rr * math.cos(a), cy + rr * math.sin(a),
                             text=letter, font=(UI, 10, "bold"),
                             fill=c["err"] if deg == 0 else c["muted"])
        a = math.radians(self._heading - 90.0)
        nl = r - 28
        # aiguille arriere + aiguille avant accent
        self.create_line(cx, cy, cx - (nl * 0.45) * math.cos(a), cy - (nl * 0.45) * math.sin(a),
                         fill=c["muted"], width=2)
        self.create_line(cx, cy, cx + nl * math.cos(a), cy + nl * math.sin(a),
                         fill=c["accent"], width=3,
                         arrow=tk.LAST, arrowshape=(10, 12, 4))
        self.create_oval(cx - 5, cy - 5, cx + 5, cy + 5,
                         fill=c["accent"], outline=c["bg"], width=1)
        # badge numerique
        self.create_rectangle(cx - 26, cy + r * 0.36, cx + 26, cy + r * 0.66,
                              fill=c["raised"], outline=c["border"])
        self.create_text(cx, cy + r * 0.51, text=f"{self._heading:03.0f}\u00b0",
                         fill=c["text"], font=(MONO, 11, "bold"))


class BatteryGauge(tk.Canvas):
    """Jauge batterie adaptative (mode compact horizontal si height <= 42)."""

    def __init__(self, parent, width=148, height=34, colors=None, **kw):
        self.colors = _colors(colors)
        self.width = width
        self.height = height
        self._v = None
        self._vmin = 6.0
        self._vmax = 8.4
        self._low = False
        self._blink_phase = True
        self._blink_job = None
        bg = kw.pop("bg", self.colors["sidebar"] if height <= 42 else self.colors["panel"])
        super().__init__(parent, width=width, height=height,
                         bg=bg, highlightthickness=0, **kw)
        self._redraw()

    def set_voltage(self, v, vmin=6.0, vmax=8.4):
        self._v = float(v)
        self._vmin = float(vmin)
        self._vmax = float(vmax)
        self._redraw()

    def set_low(self, low):
        low = bool(low)
        if low == self._low:
            return
        self._low = low
        if self._blink_job is not None:
            try:
                self.after_cancel(self._blink_job)
            except tk.TclError:
                pass
            self._blink_job = None
        if low:
            self._blink_phase = True
            self._blink_tick()
        else:
            self._redraw()

    def _blink_tick(self):
        if not self._low:
            return
        self._blink_phase = not self._blink_phase
        self._redraw()
        self._blink_job = self.after(450, self._blink_tick)

    def _color_for(self, v):
        if v >= 7.4:
            return self.colors["ok"]
        if v >= 6.6:
            return self.colors["warn"]
        return self.colors["err"]

    def _redraw(self):
        c = self.colors
        self.delete("all")
        w, h = self.width, self.height
        if self._v is None:
            frac, txt, col = 0.0, "--.- V", c["muted"]
        else:
            span = (self._vmax - self._vmin) or 1.0
            frac = max(0.0, min(1.0, (self._v - self._vmin) / span))
            pct = int(round(frac * 100))
            txt = f"{self._v:.1f}V ({pct}%)" if h <= 42 else f"{self._v:.1f} V / {pct}%"
            col = self._color_for(self._v)
        if self._low:
            bar_col, txt_col = (c["err"], c["err"]) if self._blink_phase else (c["bg"], c["muted"])
        else:
            bar_col = txt_col = col

        if h <= 42:
            # Mode compact horizontal (TopBar)
            bw, bh = 34, 16
            bx, by = 4, (h - bh) // 2
            self.create_rectangle(bx, by, bx + bw, by + bh,
                                  fill=c["bg"], outline=c["muted"], width=1)
            fw = int((bw - 4) * frac)
            if fw > 0:
                self.create_rectangle(bx + 2, by + 2, bx + 2 + fw, by + bh - 2,
                                      fill=bar_col, outline="")
            self.create_rectangle(bx + bw + 1, by + 4, bx + bw + 4, by + bh - 4,
                                  fill=c["muted"], outline="")
            self.create_text(bx + bw + 10, h / 2, text=txt, anchor="w",
                             fill=txt_col, font=(MONO, 9, "bold"))
        else:
            pad, bar_h, bar_y = 10, 16, 10
            bw = w - 2 * pad - 8
            self.create_rectangle(pad, bar_y, pad + bw, bar_y + bar_h,
                                  fill=c["bg"], outline=c["muted"], width=1)
            fw = int(bw * frac)
            if fw > 0:
                self.create_rectangle(pad, bar_y, pad + fw, bar_y + bar_h,
                                      fill=bar_col, outline="")
            self.create_rectangle(pad + bw + 2, bar_y + 4, pad + bw + 6,
                                  bar_y + bar_h - 4, fill=c["muted"], outline="")
            self.create_text(w / 2, bar_y + bar_h + 14, text=txt,
                             fill=txt_col, font=(MONO, 11, "bold"))


class LogPane(tk.Frame):
    TAGS = ("tx", "rx", "err", "warn", "ok", "info")

    def __init__(self, parent, colors=None, max_lines=2000, **kw):
        self.colors = _colors(colors)
        super().__init__(parent, bg=self.colors["panel"], **kw)
        self.max_lines = max_lines
        self.text = tk.Text(
            self, bg=self.colors["bg"], fg=self.colors["text"],
            font=(MONO, 10), wrap=tk.WORD, relief="flat",
            padx=10, pady=8, insertbackground=self.colors["text"],
            selectbackground=self.colors["accent"],
        )
        sb = ttk.Scrollbar(self, command=self.text.yview)
        self.text.configure(yscrollcommand=sb.set)
        self.text.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        sb.pack(side=tk.RIGHT, fill=tk.Y)
        self.text.tag_configure("ts", foreground=self.colors["muted"])
        tag_colors = {
            "tx": self.colors["accent"],
            "rx": self.colors["text"],
            "err": self.colors["err"],
            "warn": self.colors["warn"],
            "ok": self.colors["ok"],
            "info": self.colors["muted"],
        }
        for tag, col in tag_colors.items():
            self.text.tag_configure(tag, foreground=col)

    def log(self, kind, msg):
        if kind not in self.TAGS:
            kind = "info"
        ts = time.strftime("%H:%M:%S")
        self.text.insert(tk.END, f"[{ts}] ", "ts")
        self.text.insert(tk.END, f"{msg}\n", kind)
        line = int(self.text.index("end-1c").split(".")[0])
        if line > self.max_lines:
            self.text.delete("1.0", f"{line - self.max_lines + 1}.0")
        self.text.see(tk.END)

    def clear(self):
        self.text.delete("1.0", tk.END)


class StatCard(ttk.Frame):
    def __init__(self, parent, title, unit="", colors=None, value_size=16, **kw):
        self.colors = _colors(colors)
        style = ttk.Style(parent)
        base = f"RoverCard.{id(self)}"
        self._style = style
        frame_style = base + ".TFrame"
        self._title_style = base + ".Title.TLabel"
        self._value_style = base + ".Value.TLabel"
        style.configure(frame_style, background=self.colors["raised"])
        style.configure(self._title_style, background=self.colors["raised"],
                        foreground=self.colors["muted"], font=(UI, 8, "bold"))
        style.configure(self._value_style, background=self.colors["raised"],
                        foreground=self.colors["text"], font=(MONO, value_size, "bold"))
        super().__init__(parent, style=frame_style, padding=(12, 8), **kw)
        self.unit = unit
        self.title_label = ttk.Label(self, text=title.upper(),
                                     style=self._title_style)
        self.title_label.pack(anchor="w")
        self.value_label = ttk.Label(self, text="—", style=self._value_style)
        self.value_label.pack(anchor="w", pady=(2, 0))

    def set(self, value, state=None):
        col = self.colors[state] if state in ("ok", "warn", "err") \
            else self.colors["text"]
        self._style.configure(self._value_style, foreground=col)
        txt = str(value)
        if self.unit:
            txt = f"{txt} {self.unit}"
        self.value_label.configure(text=txt)


class DirectionPad(tk.Frame):
    """Pave 3x3 hold-to-drive avec sous-titres directionnels et retour actif."""

    LAYOUT = (
        (("a", "A\n⟲ Rot G"), ("z", "Z\n▲ Avant"), ("e", "E\n⟳ Rot D")),
        (("q", "Q\n◀ Gauche"), ("space", "STOP\n■ Espace"), ("d", "D\n▶ Droite")),
        ((None, ""), ("s", "S\n▼ Recul"), (None, "")),
    )

    def __init__(self, parent, colors=None, on_press=None, on_release=None, **kw):
        self.colors = _colors(colors)
        super().__init__(parent, bg=self.colors["panel"], **kw)
        self.on_press = on_press
        self.on_release = on_release
        self.buttons = {}
        self._held = set()
        for row, cells in enumerate(self.LAYOUT):
            for col, (key, label) in enumerate(cells):
                if key is None:
                    tk.Label(self, text="", bg=self.colors["panel"],
                             width=7).grid(row=row, column=col, padx=4, pady=4)
                    continue
                is_stop = (key == "space")
                bg = _shade(self.colors["err"], -0.55) if is_stop else self.colors["raised"]
                fg = self.colors["err"] if is_stop else self.colors["text"]
                b = tk.Button(
                    self, text=label, font=(UI, 10, "bold"),
                    width=8, height=2, relief="flat", bd=0, cursor="hand2",
                    bg=bg, fg=fg,
                    activebackground=self.colors["err"] if is_stop else self.colors["accent"],
                    activeforeground=self.colors["bg"],
                )
                b.grid(row=row, column=col, padx=4, pady=4, ipadx=6, ipady=4)
                b.bind("<ButtonPress-1>", lambda e, k=key: self._press(k))
                b.bind("<ButtonRelease-1>", lambda e, k=key: self._release(k))
                self.buttons[key] = b

    def _press(self, key):
        if key in self._held:
            return
        self._held.add(key)
        self.set_active(key, True)
        if self.on_press:
            self.on_press(key)

    def _release(self, key):
        if key not in self._held:
            return
        self._held.discard(key)
        self.set_active(key, False)
        if self.on_release:
            self.on_release(key)

    def set_active(self, key, active):
        if key == " ":
            key = "space"
        b = self.buttons.get(key)
        if b is None:
            return
        is_stop = (key == "space")
        if active:
            b.configure(bg=self.colors["err"] if is_stop else self.colors["accent"],
                        fg=self.colors["bg"])
        else:
            b.configure(bg=_shade(self.colors["err"], -0.55) if is_stop else self.colors["raised"],
                        fg=self.colors["err"] if is_stop else self.colors["text"])


class RoundButton(tk.Button):
    KINDS = ("accent", "danger", "ghost", "panel")

    def __init__(self, parent, text="", command=None, kind="panel",
                 colors=None, radius=14, padx=14, pady=6, font=None,
                 on_press=None, on_release=None, enabled=True, **kw):
        self.colors = _colors(colors)
        self._kind = kind if kind in self.KINDS else "panel"
        self._font = font or (UI, 9, "bold")
        self._on_press = on_press
        self._on_release = on_release
        self._active = False
        self._cmd = command
        c = self.colors
        raised = c.get("raised", c["panel"])
        self._base = {"accent": c["accent"], "danger": c["err"],
                      "panel": raised, "ghost": c["bg"]}[self._kind]
        self._fg = c.get("on_accent", c["bg"]) if self._kind in ("accent", "danger") else c["text"]
        super().__init__(parent, text=text,
                         command=(self._fire if on_press is None else None),
                         font=self._font, relief="flat", bd=0,
                         highlightthickness=0, cursor="hand2",
                         bg=self._base, fg=self._fg,
                         activebackground=_shade(self._base, -0.22),
                         activeforeground=self._fg,
                         padx=padx, pady=pady,
                         state="normal" if enabled else "disabled", **kw)
        self.bind("<Enter>", lambda e: self._hover(True))
        self.bind("<Leave>", lambda e: self._hover(False))
        if on_press is not None:
            self.bind("<ButtonPress-1>", self._press)
            self.bind("<ButtonRelease-1>", self._release)

    def set_text(self, text):
        self.configure(text=text)

    def set_enabled(self, enabled):
        self.configure(state="normal" if enabled else "disabled")

    def set_active(self, active):
        self._active = active
        if str(self.cget("state")) == "disabled":
            return
        self.configure(bg=_shade(self._base, -0.22) if active else self._base)

    def set_kind(self, kind):
        if kind not in self.KINDS:
            return
        self._kind = kind
        c = self.colors
        raised = c.get("raised", c["panel"])
        self._base = {"accent": c["accent"], "danger": c["err"],
                      "panel": raised, "ghost": c["bg"]}[kind]
        self._fg = c.get("on_accent", c["bg"]) if kind in ("accent", "danger") else c["text"]
        self.configure(bg=self._base, fg=self._fg,
                       activebackground=_shade(self._base, -0.22),
                       activeforeground=self._fg)

    def _hover(self, on):
        if str(self.cget("state")) == "disabled":
            return
        if not self._active:
            self.configure(bg=_shade(self._base, 0.14) if on else self._base)

    def _press(self, e):
        if self._on_press:
            self._on_press()
        elif self._cmd:
            self._cmd()

    def _release(self, e):
        if self._on_release:
            self._on_release()

    def _fire(self):
        if self._cmd:
            self._cmd()


class RssiGauge(tk.Canvas):
    def __init__(self, parent, colors=None, width=96, height=22, **kw):
        self.colors = _colors(colors)
        self._dbm = 0
        bg = self.colors.get("sidebar", self.colors["bg"])
        super().__init__(parent, width=width, height=height, bg=bg,
                         highlightthickness=0, **kw)
        self._draw()

    def set_dbm(self, v):
        try:
            self._dbm = int(v)
        except (TypeError, ValueError):
            self._dbm = 0
        self._draw()

    def _level(self):
        v = self._dbm
        if v == 0:
            return 0
        if v >= -50:
            return 4
        if v >= -60:
            return 3
        if v >= -70:
            return 2
        return 1

    def _color(self):
        c = self.colors
        lv = self._level()
        if lv == 0:
            return c["muted"]
        if lv >= 3:
            return c["ok"]
        if lv == 2:
            return c["warn"]
        return c["err"]

    def _draw(self):
        self.delete("all")
        c = self.colors
        lv = self._level()
        col = self._color()
        h = int(self.cget("height"))
        for i in range(4):
            x0 = 3 + i * 7
            bh = 5 + i * 4
            y0 = h - 3 - bh
            fill = col if i < lv else c.get("border", c["muted"])
            self.create_rectangle(x0, y0, x0 + 5, h - 3, fill=fill, outline="")
        txt = "WiFi —" if lv == 0 else "%d dBm" % self._dbm
        self.create_text(34, h / 2, text=txt, anchor="w", fill=c["text"],
                         font=(UI, 8, "bold"))


class MotorBars(tk.Canvas):
    LIMIT = 3600

    def __init__(self, parent, colors=None, width=300, height=104, **kw):
        self.colors = _colors(colors)
        self._v = [0, 0, 0, 0]
        super().__init__(parent, width=width, height=height,
                         bg=self.colors.get("panel", self.colors["bg"]),
                         highlightthickness=0, **kw)
        self._draw()

    def set_levels(self, v):
        self._v = [max(-self.LIMIT, min(self.LIMIT, int(x))) for x in v[:4]]
        self._draw()

    def _draw(self):
        self.delete("all")
        c = self.colors
        w = int(self.cget("width"))
        h = int(self.cget("height"))
        mid = w // 2
        row_h = h // 4
        for i in range(4):
            y = i * row_h
            self.create_text(4, y + row_h / 2, text="M%d" % (i + 1), anchor="w",
                             fill=c["muted"], font=(UI, 9, "bold"))
            self.create_line(34, y + row_h - 3, w - 44, y + row_h - 3,
                             fill=c.get("border", c["muted"]))
            v = self._v[i]
            frac = abs(v) / self.LIMIT
            bw = frac * (mid - 42)
            col = c["ok"] if v > 0 else (c["accent"] if v < 0 else c["border"])
            if v > 0:
                self.create_rectangle(mid, y + 4, mid + bw, y + row_h - 6, fill=col, outline="")
            elif v < 0:
                self.create_rectangle(mid - bw, y + 4, mid, y + row_h - 6, fill=col, outline="")
            self.create_text(w - 4, y + row_h / 2, text="%+d" % v if v else "0", anchor="e",
                             fill=c["text"] if v else c["muted"], font=(MONO, 8, "bold"))