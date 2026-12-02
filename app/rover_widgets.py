"""rover_widgets.py — reusable custom dark-theme tkinter widgets for the rover dashboard.

Standalone module: imports only tkinter/ttk (plus stdlib math/time).
It does NOT import rover_app or rover_ui_theme.

Every widget accepts an optional ``colors`` dict; any missing key falls back
to DEFAULT_COLORS:

    bg #0d1117, panel #161b27, text #e6edf3, accent #4cc2ff,
    ok #3ddc84, warn #ffb454, err #ff5c6c, muted #8b98a9

Widgets:
    HeadingDial   compass with needle + digital readout      set_heading(deg)
    BatteryGauge  voltage bar + "x.x V / yy%"                set_voltage(v, vmin, vmax), set_low(bool)
    LogPane       dark mono log with colored tags              log(kind, msg), clear()
    StatCard      muted title over big mono value              set(value, state=None|ok|warn|err)
    DirectionPad  3x3 hold-to-drive buttons                    set_active(key, bool), on_press/on_release
    ScanPlot      polar ultrasonic plot, orange rays           set_points([(angle_deg, cm), ...])

Run directly (``py -3.12 rover_widgets.py``) for a self-test that builds one
of every widget in a Tk window, calls update_idletasks() and prints WIDGETS OK.
"""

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
    "ScanPlot",
]

DEFAULT_COLORS = {
    "bg": "#0d1117",
    "panel": "#161b27",
    "text": "#e6edf3",
    "accent": "#4cc2ff",
    "ok": "#3ddc84",
    "warn": "#ffb454",
    "err": "#ff5c6c",
    "muted": "#8b98a9",
}

MONO = "Consolas"          # monospaced font used across the widgets
SONAR_ORANGE = "#ff9f43"   # ray color for ScanPlot


def _colors(colors=None):
    """Merge a user-supplied colors dict over DEFAULT_COLORS."""
    merged = dict(DEFAULT_COLORS)
    if colors:
        merged.update(colors)
    return merged


class HeadingDial(tk.Canvas):
    """Compass dial. ``set_heading(deg)`` redraws the needle + digital readout.

    0 deg points up (north), 90 deg right (east). Ring with ticks every
    30 deg, N/E/S/W letters, accent needle, center hub, readout below hub.
    """

    def __init__(self, parent, size=180, colors=None, **kw):
        self.colors = _colors(colors)
        self.size = size
        self._heading = 0.0
        super().__init__(parent, width=size, height=size,
                         bg=self.colors["bg"], highlightthickness=0, **kw)
        self.set_heading(0.0)

    def set_heading(self, deg):
        """Redraw with the needle at ``deg`` degrees (0 = up, clockwise)."""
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
        # outer ring
        self.create_oval(cx - r - 3, cy - r - 3, cx + r + 3, cy + r + 3,
                         outline=c["muted"], width=1)
        self.create_oval(cx - r, cy - r, cx + r, cy + r,
                         outline=c["panel"], width=8)
        # ticks every 30 deg (majors every 90 deg)
        for i in range(12):
            a = math.radians(i * 30.0 - 90.0)          # 0 deg = up
            major = (i % 3 == 0)
            r1 = r - (9 if major else 5)
            r2 = r - 1
            self.create_line(cx + r1 * math.cos(a), cy + r1 * math.sin(a),
                             cx + r2 * math.cos(a), cy + r2 * math.sin(a),
                             fill=c["text"] if major else c["muted"],
                             width=2 if major else 1)
        # cardinal letters N E S W
        for deg, letter in ((0, "N"), (90, "E"), (180, "S"), (270, "W")):
            a = math.radians(deg - 90.0)
            rr = r - 18
            self.create_text(cx + rr * math.cos(a), cy + rr * math.sin(a),
                             text=letter, font=(MONO, 11, "bold"),
                             fill=c["accent"] if deg == 0 else c["text"])
        # needle (accent), 0 deg = up
        a = math.radians(self._heading - 90.0)
        nl = r - 24
        self.create_line(cx, cy,
                         cx + nl * math.cos(a), cy + nl * math.sin(a),
                         fill=c["accent"], width=3,
                         arrow=tk.LAST, arrowshape=(10, 12, 4))
        # center hub
        self.create_oval(cx - 5, cy - 5, cx + 5, cy + 5,
                         fill=c["accent"], outline=c["bg"], width=1)
        # digital readout below the hub
        self.create_text(cx, cy + r * 0.52, text=f"{self._heading:03.0f}\u00b0",
                         fill=c["text"], font=(MONO, 13, "bold"))


class BatteryGauge(tk.Canvas):
    """Battery bar. ``set_voltage(v, vmin=6.0, vmax=8.4)`` redraws bar +
    "x.x V / yy%" text. Color: ok >= 7.4, warn >= 6.6, err below.
    ``set_low(True)`` makes the bar blink red."""

    def __init__(self, parent, width=150, height=64, colors=None, **kw):
        self.colors = _colors(colors)
        self.width = width
        self.height = height
        self._v = None
        self._vmin = 6.0
        self._vmax = 8.4
        self._low = False
        self._blink_phase = True
        self._blink_job = None
        super().__init__(parent, width=width, height=height,
                         bg=self.colors["panel"], highlightthickness=0, **kw)
        self._redraw()

    def set_voltage(self, v, vmin=6.0, vmax=8.4):
        self._v = float(v)
        self._vmin = float(vmin)
        self._vmax = float(vmax)
        self._redraw()

    def set_low(self, low):
        """Start/stop the red low-battery blink."""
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
        pad = 10
        bar_h = 16
        bar_y = 12
        bw = w - 2 * pad - 8                       # leave room for the nub
        if self._v is None:
            frac, txt, col = 0.0, "--.- V / --%", c["muted"]
        else:
            span = (self._vmax - self._vmin) or 1.0
            frac = max(0.0, min(1.0, (self._v - self._vmin) / span))
            txt = f"{self._v:.1f} V / {int(round(frac * 100))}%"
            col = self._color_for(self._v)
        if self._low:
            if self._blink_phase:
                bar_col, txt_col = c["err"], c["err"]
            else:
                bar_col, txt_col = c["bg"], c["muted"]
        else:
            bar_col = txt_col = col
        # bar background + fill
        self.create_rectangle(pad, bar_y, pad + bw, bar_y + bar_h,
                              fill=c["bg"], outline=c["muted"], width=1)
        fw = int(bw * frac)
        if fw > 0:
            self.create_rectangle(pad, bar_y, pad + fw, bar_y + bar_h,
                                  fill=bar_col, outline="")
        # battery nub
        self.create_rectangle(pad + bw + 2, bar_y + 4, pad + bw + 6,
                              bar_y + bar_h - 4, fill=c["muted"], outline="")
        # readout text
        self.create_text(w / 2, bar_y + bar_h + 14, text=txt,
                         fill=txt_col, font=(MONO, 12, "bold"))


class LogPane(tk.Frame):
    """Dark mono log view. Tags: tx/rx/err/warn/ok/info.

    ``log(kind, msg)`` appends "[HH:MM:SS] msg" (autoscroll, max 2000 lines
    by default). ``clear()`` empties the pane.
    """

    TAGS = ("tx", "rx", "err", "warn", "ok", "info")

    def __init__(self, parent, colors=None, max_lines=2000, **kw):
        self.colors = _colors(colors)
        super().__init__(parent, bg=self.colors["panel"], **kw)
        self.max_lines = max_lines
        self.text = tk.Text(
            self, bg=self.colors["bg"], fg=self.colors["text"],
            font=(MONO, 10), wrap=tk.WORD, relief="flat",
            padx=8, pady=6, insertbackground=self.colors["text"],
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
    """Stat tile: muted small title over a big mono value.

    ``set(value, state=None)`` — state in None/ok/warn/err colors the value.
    """

    def __init__(self, parent, title, unit="", colors=None, **kw):
        self.colors = _colors(colors)
        style = ttk.Style(parent)
        base = f"RoverCard.{id(self)}"
        self._style = style
        frame_style = base + ".TFrame"
        self._title_style = base + ".Title.TLabel"
        self._value_style = base + ".Value.TLabel"
        style.configure(frame_style, background=self.colors["panel"])
        style.configure(self._title_style, background=self.colors["panel"],
                        foreground=self.colors["muted"], font=(MONO, 9))
        style.configure(self._value_style, background=self.colors["panel"],
                        foreground=self.colors["text"], font=(MONO, 22, "bold"))
        super().__init__(parent, style=frame_style, padding=(10, 6), **kw)
        self.unit = unit
        self.title_label = ttk.Label(self, text=title.upper(),
                                     style=self._title_style)
        self.title_label.pack(anchor="w")
        self.value_label = ttk.Label(self, text="--", style=self._value_style)
        self.value_label.pack(anchor="w")

    def set(self, value, state=None):
        col = self.colors[state] if state in ("ok", "warn", "err") \
            else self.colors["text"]
        self._style.configure(self._value_style, foreground=col)
        txt = str(value)
        if self.unit:
            txt = f"{txt} {self.unit}"
        self.value_label.configure(text=txt)


class DirectionPad(tk.Frame):
    """3x3 hold-to-drive pad.

    Layout (key -> label):
        a=A rot-left    z=Z up    e=E rot-right
        q=Q left        space=STOP   d=D right
        -               s=S down     -
    ``on_press(key)`` / ``on_release(key)`` callbacks fire from
    ButtonPress-1 / ButtonRelease-1; buttons highlight while held.
    ``set_active(key, active)`` highlights programmatically (no callback).
    """

    LAYOUT = (
        (("a", "A"), ("z", "Z"), ("e", "E")),
        (("q", "Q"), ("space", "STOP"), ("d", "D")),
        ((None, ""), ("s", "S"), (None, "")),
    )

    def __init__(self, parent, colors=None, on_press=None, on_release=None, **kw):
        self.colors = _colors(colors)
        super().__init__(parent, bg=self.colors["bg"], **kw)
        self.on_press = on_press
        self.on_release = on_release
        self.buttons = {}
        self._held = set()
        for row, cells in enumerate(self.LAYOUT):
            for col, (key, label) in enumerate(cells):
                if key is None:
                    tk.Label(self, text="", bg=self.colors["bg"],
                             width=6).grid(row=row, column=col,
                                           padx=3, pady=3)
                    continue
                b = tk.Button(
                    self, text=label, font=(MONO, 16, "bold"),
                    width=5, relief="flat", bd=0, cursor="hand2",
                    bg=self.colors["panel"], fg=self.colors["text"],
                    activebackground=self.colors["accent"],
                    activeforeground=self.colors["bg"],
                )
                b.grid(row=row, column=col, padx=3, pady=3, ipadx=10, ipady=8)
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
        """Highlight (or clear) a pad button without firing callbacks."""
        b = self.buttons.get(key)
        if b is None:
            return
        if active:
            b.configure(bg=self.colors["accent"], fg=self.colors["bg"])
        else:
            b.configure(bg=self.colors["panel"], fg=self.colors["text"])


class ScanPlot(tk.Canvas):
    """Polar ultrasonic plot.

    ``set_points([(angle_deg, cm), ...])`` draws orange rays from the
    bottom-center origin (0 deg = straight ahead/up). Grid circles every
    100 cm up to ``max_cm`` (default 300) on a dark background.
    """

    def __init__(self, parent, width=700, height=200, colors=None,
                 max_cm=300, **kw):
        self.colors = _colors(colors)
        self.plot_w = width
        self.plot_h = height
        self.max_cm = max_cm
        self._points = []
        super().__init__(parent, width=width, height=height,
                         bg=self.colors["bg"], highlightthickness=0, **kw)
        self.set_points([])

    def set_points(self, points):
        self._points = [(float(a), float(d)) for a, d in points]
        self._redraw()

    def _redraw(self):
        c = self.colors
        self.delete("all")
        w, h = self.plot_w, self.plot_h
        cx = w / 2.0
        cy = h - 12.0                                # origin: bottom-center
        max_r = min(h - 24.0, w / 2.0 - 24.0)
        # grid circles every 100 cm up to max_cm
        for cm in range(100, int(self.max_cm) + 1, 100):
            r = max_r * cm / self.max_cm
            self.create_oval(cx - r, cy - r, cx + r, cy + r,
                             outline=c["panel"], width=1)
            self.create_text(cx + 4, cy - r + 8, text=str(cm),
                             fill=c["muted"], font=(MONO, 8), anchor="w")
        # baseline + centerline
        self.create_line(cx - max_r, cy, cx + max_r, cy, fill=c["panel"])
        self.create_line(cx, cy - max_r, cx, cy, fill=c["panel"])
        # orange rays
        for angle_deg, cm in self._points:
            a = math.radians(angle_deg - 90.0)       # 0 deg = up
            dist = max(0.0, min(cm, self.max_cm))
            r = max_r * dist / self.max_cm
            x = cx + r * math.cos(a)
            y = cy + r * math.sin(a)
            self.create_line(cx, cy, x, y, fill=SONAR_ORANGE, width=2)
            self.create_oval(x - 3, y - 3, x + 3, y + 3,
                             fill=SONAR_ORANGE, outline="")


class RoundButton(tk.Button):
    """Bouton PLAT natif (tk.Button, relief flat) : rendu anti-aliasing natif,
    aucun canvas -> pas d'effet pixellise. API inchangee.

    Usage: b = RoundButton(parent, text="▶ Go", command=cb, kind="accent")
           b.pack(...)
    kinds: "accent" (fond accent), "danger" (fond err), "ghost" (fond page,
    texte seul), "panel" (fond raised). set_text(), set_enabled(),
    set_active(bool), set_kind(). configure(text=...)/cget('text') natifs.
    Hold: on_press/on_release optionnels (sinon command au clic).
    """

    KINDS = ("accent", "danger", "ghost", "panel")

    def __init__(self, parent, text="", command=None, kind="panel",
                 colors=None, radius=14, padx=14, pady=6, font=None,
                 on_press=None, on_release=None, enabled=True, **kw):
        self.colors = _colors(colors)
        self._kind = kind if kind in self.KINDS else "panel"
        self._font = font or ("Segoe UI", 10, "bold")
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

    # -- API publique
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

    # -- internals
    def _hover(self, on):
        if str(self.cget("state")) == "disabled":
            return
        if not self._active:
            self.configure(bg=_shade(self._base, 0.12) if on else self._base)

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
    """Indicateur de puissance du lien WiFi (RSSI) : 4 barres + texte dBm.

    set_dbm(v) : v en dBm (ex. -52) ; 0 = inconnu/AP -> barres eteintes.
    Couleur : >= -50 excellent (ok), -60..-50 bon, -70..-60 moyen (warn),
    < -70 faible (err).
    """

    def __init__(self, parent, colors=None, width=92, height=22, **kw):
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
        txt = "—" if lv == 0 else "%d dBm" % self._dbm
        self.create_text(34, h / 2, text=txt, anchor="w", fill=c["text"],
                         font=("Segoe UI", 8, "bold"))


class MotorBars(tk.Canvas):
    """4 barres horizontales M1..M4 pour les consignes moteurs (-3600..3600).

    set_levels([c0, c1, c2, c3]) ; 0 = neutre, positif = un sens (vert),
    negatif = l'autre (accent), |v| proportionnel a la largeur.
    """

    LIMIT = 3600

    def __init__(self, parent, colors=None, width=240, height=96, **kw):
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
                             fill=c["muted"], font=("Segoe UI", 8, "bold"))
            self.create_line(30, y + row_h - 3, w - 4, y + row_h - 3,
                             fill=c.get("border", c["muted"]))
            v = self._v[i]
            frac = abs(v) / self.LIMIT
            bw = frac * (mid - 34)
            col = c["ok"] if v >= 0 else c["accent"]
            if v == 0:
                col = c.get("border", c["muted"])
            if v >= 0:
                self.create_rectangle(mid, y + 3, mid + bw, y + row_h - 6, fill=col, outline="")
            else:
                self.create_rectangle(mid - bw, y + 3, mid, y + row_h - 6, fill=col, outline="")
            self.create_text(w - 6, y + row_h / 2, text="%d" % v, anchor="e",
                             fill=c["text"], font=("Consolas", 8))


def _shade(hexcol, f):
    """Eclaircit (f>0) ou assombrit (f<0) une couleur #rrggbb."""
    hexcol = hexcol.lstrip("#")
    r, g, b = (int(hexcol[i:i + 2], 16) for i in (0, 2, 4))
    if f >= 0:
        r += (255 - r) * f; g += (255 - g) * f; b += (255 - b) * f
    else:
        r *= 1 + f; g *= 1 + f; b *= 1 + f
    return "#%02x%02x%02x" % (int(r), int(g), int(b))


if __name__ == "__main__":
    root = tk.Tk()
    root.title("rover_widgets self-test")
    root.configure(bg=DEFAULT_COLORS["bg"])

    dial = HeadingDial(root, size=180)
    dial.grid(row=0, column=0, padx=10, pady=10)
    dial.set_heading(42.0)

    batt = BatteryGauge(root, width=150, height=64)
    batt.grid(row=0, column=1, padx=10, pady=10)
    batt.set_voltage(7.9)
    batt.set_low(True)                              # exercise blink scheduling
    root.update_idletasks()
    batt.set_low(False)
    batt.set_voltage(6.1, vmin=6.0, vmax=8.4)      # err color

    card = StatCard(root, "Battery", unit="V")
    card.grid(row=1, column=0, padx=10, pady=10, sticky="w")
    card.set(7.92, state="ok")

    card2 = StatCard(root, "Sonar", unit="cm",
                     colors={"accent": "#ff00ff", "text": "#ffffff"})
    card2.grid(row=1, column=1, padx=10, pady=10, sticky="w")
    card2.set(87)
    card2.set("ERR", state="err")

    log = LogPane(root)
    log.grid(row=0, column=2, rowspan=2, padx=10, pady=10, sticky="nsew")
    for kind, msg in (("tx", "cmd forward"), ("rx", "ack"),
                      ("info", "scan start"), ("ok", "waypoint reached"),
                      ("warn", "battery low"), ("err", "sonar timeout")):
        log.log(kind, msg)
    log.clear()
    log.log("info", "log pane ready")

    pad = DirectionPad(
        root,
        on_press=lambda k: log.log("tx", f"press {k}"),
        on_release=lambda k: log.log("rx", f"release {k}"),
    )
    pad.grid(row=2, column=0, columnspan=2, padx=10, pady=10)
    pad.set_active("z", True)
    pad.set_active("space", True)
    pad.set_active("z", False)

    scan = ScanPlot(root, width=700, height=200)
    scan.grid(row=2, column=2, padx=10, pady=10)
    scan.set_points([(0, 120), (30, 250), (90, 80), (150, 300),
                     (210, 45), (270, 190), (330, 60)])

    rb = RoundButton(root, text="▶ Démarrer", command=lambda: None, kind="accent")
    rb.grid(row=3, column=0, padx=10, pady=10)
    rb2 = RoundButton(root, text="STOP", command=lambda: None, kind="danger")
    rb2.grid(row=3, column=1, padx=10, pady=10)
    rb3 = RoundButton(root, text="Fantôme", command=lambda: None, kind="ghost")
    rb3.grid(row=3, column=2, padx=10, pady=10)
    rb.set_text("▶ Envoi…")
    rb.set_active(True)
    rb.set_active(False)
    rb.set_enabled(False)
    rb.set_enabled(True)

    root.update_idletasks()
    print("WIDGETS OK")
    root.destroy()
