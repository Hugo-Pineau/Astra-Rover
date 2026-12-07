"""rover_ui_theme -- modern DARK theme module for the tkinter rover dashboard."""

import tkinter as tk
from tkinter import font as tkfont
from tkinter import ttk

__all__ = [
    "COLORS",
    "FONT_UI",
    "FONT_MONO",
    "FONT_BIG",
    "apply_theme",
    "make_card",
    "set_status",
]

COLORS = {
    "bg":        "#090c10",  # fond principal profond
    "sidebar":   "#0d1117",  # barre laterale / topbar / statusbar
    "panel":     "#131924",  # cartes / panneaux
    "raised":    "#1c2434",  # controles sureleves : boutons, champs
    "border":    "#283244",  # bordures fines
    "text":      "#f0f6fc",  # texte principal haute lisibilite
    "muted":     "#8b949e",  # texte secondaire
    "accent":    "#38bdf8",  # cyan electrique (actions principales)
    "accent2":   "#818cf8",  # indigo doux (selection)
    "ok":        "#34d399",  # vert emeraude
    "warn":      "#fbbf24",  # ambre
    "err":       "#f87171",  # rouge corail
    "on_accent": "#090c10",  # texte sombre sur fond accent
}

FONT_UI = ("Segoe UI", 10)
FONT_MONO = ("Consolas", 10)
FONT_BIG = ("Segoe UI", 13, "bold")

_STATUS_COLORS = {
    "ok": COLORS["ok"],
    "warn": COLORS["warn"],
    "err": COLORS["err"],
    "off": COLORS["muted"],
}


def _family_or_fallback(root, preferred, fallback_named_font):
    try:
        if preferred in tkfont.families(root):
            return preferred
    except tk.TclError:
        return preferred
    try:
        return str(tkfont.nametofont(fallback_named_font).cget("family"))
    except tk.TclError:
        return preferred


def _resolved_fonts(root):
    ui_fam = _family_or_fallback(root, FONT_UI[0], "TkDefaultFont")
    mono_fam = _family_or_fallback(root, FONT_MONO[0], "TkFixedFont")
    ui = (ui_fam,) + tuple(FONT_UI[1:])
    mono = (mono_fam,) + tuple(FONT_MONO[1:])
    big = (ui_fam,) + tuple(FONT_BIG[1:])
    return ui, mono, big


def apply_theme(root):
    C = COLORS
    root.configure(bg=C["bg"])

    style = ttk.Style(root)
    try:
        style.theme_use("clam")
    except tk.TclError:
        pass

    ui, mono, big = _resolved_fonts(root)
    small = (ui[0], 9, "bold")

    root.option_add("*Font", ui)
    for cls in ("Canvas", "Text"):
        root.option_add("*" + cls + ".background", C["panel"])
        root.option_add("*" + cls + ".foreground", C["text"])
        root.option_add("*" + cls + ".insertBackground", C["accent"])
        root.option_add("*" + cls + ".selectBackground", C["accent2"])
        root.option_add("*" + cls + ".selectForeground", C["on_accent"])
    root.option_add("*Text.font", mono)
    root.option_add("*TCombobox*Listbox.background", C["raised"])
    root.option_add("*TCombobox*Listbox.foreground", C["text"])
    root.option_add("*TCombobox*Listbox.selectBackground", C["accent"])
    root.option_add("*TCombobox*Listbox.selectForeground", C["on_accent"])
    root.option_add("*TCombobox*Listbox.font", ui)

    style.configure("TFrame", background=C["panel"])
    style.configure("TLabel", background=C["panel"], foreground=C["text"], font=ui)

    style.configure("Card.TFrame", background=C["panel"], bordercolor=C["border"],
                    lightcolor=C["border"], darkcolor=C["border"],
                    borderwidth=1, relief="solid")
    style.configure("CardTitle.TLabel", background=C["panel"],
                    foreground=C["muted"], font=small)

    btn = dict(background=C["raised"], foreground=C["text"], bordercolor=C["border"],
               focuscolor=C["accent"], relief="flat", padding=(12, 5), font=ui)
    style.configure("TButton", **btn)
    style.map("TButton",
              background=[("disabled", C["panel"]), ("pressed", C["accent2"]), ("active", C["accent"])],
              foreground=[("disabled", C["muted"]), ("pressed", C["on_accent"]), ("active", C["on_accent"])],
              bordercolor=[("disabled", C["border"]), ("pressed", C["accent2"]), ("active", C["accent"])])

    style.configure("Accent.TButton", **dict(btn, background=C["accent"],
                                             foreground=C["on_accent"], bordercolor=C["accent"],
                                             focuscolor=C["accent2"]))
    style.map("Accent.TButton",
              background=[("disabled", C["panel"]), ("pressed", C["accent2"]), ("active", C["accent2"])],
              foreground=[("disabled", C["muted"]), ("pressed", C["on_accent"]), ("active", C["on_accent"])])

    style.configure("Danger.TButton", **dict(btn, background=C["err"],
                                             foreground=C["on_accent"], bordercolor=C["err"]))
    style.configure("Ghost.TButton", **dict(btn, background=C["panel"],
                                            foreground=C["muted"], bordercolor=C["panel"]))
    style.map("Ghost.TButton",
              background=[("disabled", C["panel"]), ("pressed", C["raised"]), ("active", C["raised"])],
              foreground=[("disabled", C["border"]), ("pressed", C["text"]), ("active", C["text"])])

    style.configure("TNotebook", background=C["bg"], bordercolor=C["border"], tabmargins=(2, 2, 2, 0))
    style.configure("TNotebook.Tab", background=C["raised"], foreground=C["muted"],
                    bordercolor=C["border"], padding=(14, 7), font=ui)
    style.map("TNotebook.Tab",
              background=[("selected", C["panel"]), ("active", C["raised"])],
              foreground=[("selected", C["text"]), ("active", C["text"])],
              bordercolor=[("selected", C["accent"])])

    style.configure("TScale", background=C["panel"], troughcolor=C["bg"],
                    bordercolor=C["border"], relief="flat",
                    lightcolor=C["accent"], darkcolor=C["accent2"])

    field = dict(fieldbackground=C["raised"], foreground=C["text"], bordercolor=C["border"],
                 insertcolor=C["accent"], selectbackground=C["accent2"],
                 selectforeground=C["on_accent"], padding=5, font=ui)
    style.configure("TEntry", **field)
    style.map("TEntry", bordercolor=[("disabled", C["border"]), ("focus", C["accent"])])

    try:
        style.configure("TSpinbox", background=C["raised"], arrowcolor=C["muted"], **field)
        style.map("TSpinbox",
                  bordercolor=[("disabled", C["border"]), ("focus", C["accent"])],
                  arrowcolor=[("active", C["accent"])])
    except tk.TclError:
        pass

    for st in ("TCheckbutton", "TRadiobutton"):
        style.configure(st, background=C["bg"], foreground=C["text"],
                        focuscolor=C["bg"], indicatorcolor=C["raised"], font=ui)
        style.map(st,
                  indicatorcolor=[("disabled", C["border"]), ("selected", C["accent"])],
                  foreground=[("active", C["text"])],
                  background=[("active", C["bg"])])

    style.configure("TCombobox", **dict(field, background=C["raised"], arrowcolor=C["accent"],
                                        lightcolor=C["raised"], darkcolor=C["border"]))
    style.map("TCombobox",
              fieldbackground=[("readonly", C["raised"])],
              bordercolor=[("focus", C["accent"])],
              arrowcolor=[("active", C["text"])])

    for st in ("TLabelframe", "TLabelFrame"):
        style.configure(st, background=C["panel"], bordercolor=C["border"],
                        borderwidth=1, relief="solid")
        style.configure(st + ".Label", background=C["panel"],
                        foreground=C["muted"], font=small)

    style.configure("TSeparator", background=C["border"])
    style.configure("TScrollbar", background=C["raised"], troughcolor=C["bg"],
                    bordercolor=C["bg"], arrowcolor=C["muted"], relief="flat")

    for state, color in _STATUS_COLORS.items():
        style.configure("Status." + state + ".TLabel",
                        background=C["panel"], foreground=color, font=ui)

    return style


def make_card(parent, title=""):
    style = ttk.Style(parent)
    if not style.lookup("Card.TFrame", "background"):
        style.configure("Card.TFrame", background=COLORS["panel"],
                        bordercolor=COLORS["border"], borderwidth=1, relief="solid")
        style.configure("CardTitle.TLabel", background=COLORS["panel"],
                        foreground=COLORS["muted"])

    card = ttk.Frame(parent, style="Card.TFrame", padding=12)
    if title:
        ttk.Label(card, text=title, style="CardTitle.TLabel").pack(anchor="w", pady=(0, 8))
    content = ttk.Frame(card)
    content.pack(fill="both", expand=True)
    return card, content


def set_status(widget, state):
    key = str(state).lower()
    if key not in _STATUS_COLORS:
        key = "off"
    color = _STATUS_COLORS[key]
    try:
        widget.configure(foreground=color)
    except tk.TclError:
        try:
            ttk.Style(widget).configure("Status." + key + ".TLabel", foreground=color)
            widget.configure(style="Status." + key + ".TLabel")
        except tk.TclError:
            pass
    return color