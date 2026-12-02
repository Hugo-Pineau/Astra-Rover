"""rover_ui_theme -- modern DARK theme module for the tkinter rover dashboard.

Intended to be imported by rover_app.py (this module never imports rover_app
and never creates a window at import time):

    import rover_ui_theme as theme

    root = tk.Tk()
    theme.apply_theme(root)

    card, body = theme.make_card(parent, title="Motors")
    ttk.Button(body, text="Stop", style="Danger.TButton")
    theme.set_status(status_label, "ok")      # ok | warn | err | off

Only tkinter / tkinter.ttk are imported.
"""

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

# --------------------------------------------------------------- palette ---
COLORS = {
    "bg":        "#0d1117",  # window background
    "panel":     "#161b27",  # panels / cards
    "raised":    "#1f2637",  # raised controls: buttons, entry fields, tabs
    "border":    "#2d3648",  # hairlines / outlines
    "text":      "#e6edf3",  # primary text
    "muted":     "#8b98a9",  # secondary text
    "accent":    "#4cc2ff",  # blue  (primary actions, focus, caret)
    "accent2":   "#7c5cff",  # violet (selection)
    "ok":        "#3ddc84",  # green  (status ok)
    "warn":      "#ffb454",  # orange (status warn)
    "err":       "#ff5c6c",  # red    (status err / danger)
    "on_accent": "#0d1117",  # dark text painted on accent/ok/warn/err fills
}

# ----------------------------------------------------------------- fonts ---
# Preferred families; apply_theme() falls back to TkDefaultFont / TkFixedFont
# when the preferred family is not installed.
FONT_UI = ("Segoe UI", 10)
FONT_MONO = ("Consolas", 10)
FONT_BIG = ("Segoe UI", 14, "bold")

_STATUS_COLORS = {
    "ok": COLORS["ok"],
    "warn": COLORS["warn"],
    "err": COLORS["err"],
    "off": COLORS["muted"],
}


# ------------------------------------------------------------- internals ---
def _family_or_fallback(root, preferred, fallback_named_font):
    """Return `preferred` if installed, else the family of a named Tk font."""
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
    """FONT_UI / FONT_MONO / FONT_BIG with TkDefaultFont / TkFixedFont fallback."""
    ui_fam = _family_or_fallback(root, FONT_UI[0], "TkDefaultFont")
    mono_fam = _family_or_fallback(root, FONT_MONO[0], "TkFixedFont")
    ui = (ui_fam,) + tuple(FONT_UI[1:])
    mono = (mono_fam,) + tuple(FONT_MONO[1:])
    big = (ui_fam,) + tuple(FONT_BIG[1:])
    return ui, mono, big


# ------------------------------------------------------------ public API ---
def apply_theme(root):
    """Apply the dark theme to `root` (a tk.Tk / tk.Toplevel).

    Uses the 'clam' ttk theme, paints the window background, styles every
    ttk widget class used by the dashboard, and pushes bg/fg/insert/select
    defaults for classic tk Canvas/Text widgets through the option database.
    Returns the ttk.Style for further tweaking.
    """
    C = COLORS
    root.configure(bg=C["bg"])

    style = ttk.Style(root)
    try:
        style.theme_use("clam")
    except tk.TclError:
        pass  # clam unavailable -- keep current theme

    ui, mono, big = _resolved_fonts(root)
    small = (ui[0], 9, "bold")

    # ---- classic tk widgets: defaults via the option database -------------
    root.option_add("*Font", ui)  # default font for tk (non-ttk) widgets
    for cls in ("Canvas", "Text"):
        root.option_add("*" + cls + ".background", C["panel"])
        root.option_add("*" + cls + ".foreground", C["text"])
        root.option_add("*" + cls + ".insertBackground", C["accent"])
        root.option_add("*" + cls + ".selectBackground", C["accent2"])
        root.option_add("*" + cls + ".selectForeground", C["on_accent"])
    root.option_add("*Text.font", mono)  # console/log text in mono
    # combobox popdown listbox (a classic tk Listbox)
    root.option_add("*TCombobox*Listbox.background", C["raised"])
    root.option_add("*TCombobox*Listbox.foreground", C["text"])
    root.option_add("*TCombobox*Listbox.selectBackground", C["accent"])
    root.option_add("*TCombobox*Listbox.selectForeground", C["on_accent"])
    root.option_add("*TCombobox*Listbox.font", ui)

    # ---- ttk base --------------------------------------------------------
    style.configure("TFrame", background=C["panel"])
    style.configure("TLabel", background=C["panel"], foreground=C["text"], font=ui)

    # card building blocks (see make_card)
    style.configure("Card.TFrame", background=C["panel"], bordercolor=C["border"],
                    lightcolor=C["border"], darkcolor=C["border"],
                    borderwidth=1, relief="solid")
    style.configure("CardTitle.TLabel", background=C["panel"],
                    foreground=C["muted"], font=small)

    # ---- buttons: flat dark, accent when active ---------------------------
    btn = dict(background=C["raised"], foreground=C["text"], bordercolor=C["border"],
               focuscolor=C["accent"], relief="flat", padding=(10, 4), font=ui)
    style.configure("TButton", **btn)
    # NOTE: in ttk maps the FIRST matching state wins -> order: disabled, pressed, active
    style.map("TButton",
              background=[("disabled", C["panel"]), ("pressed", C["accent2"]), ("active", C["accent"])],
              foreground=[("disabled", C["muted"]), ("pressed", C["on_accent"]), ("active", C["on_accent"])],
              bordercolor=[("disabled", C["border"]), ("pressed", C["accent2"]), ("active", C["accent"])])

    style.configure("Accent.TButton", **dict(btn, background=C["accent"],
                                             foreground=C["on_accent"], bordercolor=C["accent"],
                                             focuscolor=C["accent2"]))
    style.map("Accent.TButton",
              background=[("disabled", C["panel"]), ("pressed", C["accent2"]), ("active", C["accent2"])],
              foreground=[("disabled", C["muted"]), ("pressed", C["on_accent"]), ("active", C["on_accent"])],
              bordercolor=[("disabled", C["border"]), ("pressed", C["accent2"]), ("active", C["accent2"])])

    style.configure("Danger.TButton", **dict(btn, background=C["err"],
                                             foreground=C["on_accent"], bordercolor=C["err"],
                                             focuscolor=C["warn"]))
    style.map("Danger.TButton",
              background=[("disabled", C["panel"]), ("pressed", C["err"]), ("active", C["err"])],
              foreground=[("disabled", C["muted"]), ("pressed", C["on_accent"]), ("active", C["on_accent"])],
              bordercolor=[("disabled", C["border"]), ("pressed", C["warn"]), ("active", C["err"])])

    style.configure("Ghost.TButton", **dict(btn, background=C["panel"],
                                            foreground=C["muted"], bordercolor=C["panel"],
                                            focuscolor=C["panel"]))
    style.map("Ghost.TButton",
              background=[("disabled", C["panel"]), ("pressed", C["raised"]), ("active", C["raised"])],
              foreground=[("disabled", C["border"]), ("pressed", C["text"]), ("active", C["text"])],
              bordercolor=[("disabled", C["panel"]), ("pressed", C["border"]), ("active", C["border"])])

    # ---- notebook ---------------------------------------------------------
    style.configure("TNotebook", background=C["panel"], bordercolor=C["border"],
                    darkcolor=C["border"], lightcolor=C["panel"],
                    tabmargins=(2, 2, 2, 0))
    style.configure("TNotebook.Tab", background=C["raised"], foreground=C["muted"],
                    bordercolor=C["border"], focuscolor=C["accent"],
                    padding=(12, 6), font=ui)
    style.map("TNotebook.Tab",
              background=[("selected", C["panel"]), ("active", C["raised"]), ("disabled", C["panel"])],
              foreground=[("selected", C["text"]), ("active", C["text"]), ("disabled", C["muted"])],
              bordercolor=[("selected", C["accent"]), ("active", C["border"])])

    # ---- scale ------------------------------------------------------------
    style.configure("TScale", background=C["panel"], troughcolor=C["bg"],
                    bordercolor=C["border"], relief="flat",
                    lightcolor=C["accent"], darkcolor=C["accent2"])
    style.map("TScale",
              background=[("disabled", C["panel"]), ("active", C["panel"])],
              troughcolor=[("disabled", C["bg"])])

    # ---- entry / spinbox ---------------------------------------------------
    field = dict(fieldbackground=C["raised"], foreground=C["text"], bordercolor=C["border"],
                 insertcolor=C["accent"], selectbackground=C["accent2"],
                 selectforeground=C["on_accent"], padding=4, font=ui)
    style.configure("TEntry", **field)
    style.map("TEntry",
              bordercolor=[("disabled", C["border"]), ("focus", C["accent"])],
              fieldbackground=[("disabled", C["bg"])],
              foreground=[("disabled", C["muted"])])

    try:  # ttk.Spinbox exists on Tk >= 8.6.10
        style.configure("TSpinbox", background=C["raised"], arrowcolor=C["muted"], **field)
        style.map("TSpinbox",
                  bordercolor=[("disabled", C["border"]), ("focus", C["accent"])],
                  fieldbackground=[("disabled", C["bg"])],
                  foreground=[("disabled", C["muted"])],
                  arrowcolor=[("disabled", C["border"]), ("active", C["accent"])])
    except tk.TclError:
        pass

    # ---- checkbutton / radiobutton -----------------------------------------
    for st in ("TCheckbutton", "TRadiobutton"):
        style.configure(st, background=C["panel"], foreground=C["text"],
                        focuscolor=C["panel"], indicatorcolor=C["bg"], font=ui)
        style.map(st,
                  indicatorcolor=[("disabled", C["border"]), ("selected", C["accent"])],
                  foreground=[("disabled", C["muted"]), ("active", C["text"])],
                  background=[("active", C["panel"])])

    # ---- combobox -----------------------------------------------------------
    style.configure("TCombobox", **dict(field, background=C["raised"], arrowcolor=C["accent"],
                                        lightcolor=C["raised"], darkcolor=C["border"]))
    style.map("TCombobox",
              fieldbackground=[("disabled", C["bg"]), ("readonly", C["raised"])],
              foreground=[("disabled", C["muted"])],
              bordercolor=[("disabled", C["border"]), ("focus", C["accent"])],
              arrowcolor=[("disabled", C["border"]), ("active", C["text"])],
              selectbackground=[("readonly", C["accent2"])])

    # ---- labelframe (canonical style name is "TLabelframe") -----------------
    for st in ("TLabelframe", "TLabelFrame"):  # both casings, harmless
        style.configure(st, background=C["panel"], bordercolor=C["border"],
                        lightcolor=C["border"], darkcolor=C["border"],
                        borderwidth=1, relief="solid")
        style.configure(st + ".Label", background=C["panel"],
                        foreground=C["muted"], font=small)

    # ---- separator / scrollbar ----------------------------------------------
    style.configure("TSeparator", background=C["border"])
    style.configure("TScrollbar", background=C["raised"], troughcolor=C["bg"],
                    bordercolor=C["bg"], arrowcolor=C["muted"],
                    relief="flat", borderwidth=0)
    style.map("TScrollbar",
              background=[("disabled", C["bg"]), ("pressed", C["accent"]), ("active", C["border"])],
              arrowcolor=[("disabled", C["border"]), ("pressed", C["on_accent"]), ("active", C["text"])])

    # ---- status label styles (fallback used by set_status for ttk widgets) --
    for state, color in _STATUS_COLORS.items():
        style.configure("Status." + state + ".TLabel",
                        background=C["panel"], foreground=color, font=ui)

    return style


def make_card(parent, title=""):
    """Create a panel card inside `parent`.

    Returns (card_frame, content_frame): `card_frame` is the bordered panel,
    `content_frame` is the padded interior to pack widgets into.  When
    `title` is given, a small muted caption label is placed at the top.
    """
    style = ttk.Style(parent)
    if not style.lookup("Card.TFrame", "background"):
        # allow make_card() to work even if apply_theme() has not run yet
        style.configure("Card.TFrame", background=COLORS["panel"],
                        bordercolor=COLORS["border"], borderwidth=1, relief="solid")
        style.configure("CardTitle.TLabel", background=COLORS["panel"],
                        foreground=COLORS["muted"])

    card = ttk.Frame(parent, style="Card.TFrame", padding=10)
    if title:
        ttk.Label(card, text=title, style="CardTitle.TLabel").pack(anchor="w", pady=(0, 6))
    content = ttk.Frame(card)
    content.pack(fill="both", expand=True)
    return card, content


def set_status(widget, state):
    """Recolor `widget`'s text for a status state: ok | warn | err | off.

    Works for tk widgets (Label/Text/...) and ttk widgets.  Unknown states
    fall back to "off" (muted).  Returns the color that was applied.
    """
    key = str(state).lower()
    if key not in _STATUS_COLORS:
        key = "off"
    color = _STATUS_COLORS[key]
    try:
        widget.configure(foreground=color)
    except tk.TclError:
        # ttk widget that refuses a direct -foreground: switch its style
        try:
            ttk.Style(widget).configure("Status." + key + ".TLabel", foreground=color)
            widget.configure(style="Status." + key + ".TLabel")
        except tk.TclError:
            pass
    return color


# -------------------------------------------------------------- self-test ---
def _self_test():
    root = tk.Tk()
    root.title("rover_ui_theme self-test")
    root.geometry("780x600")
    apply_theme(root)

    # card 1: buttons + separator + status label
    card, body = make_card(root, "Controls")
    card.pack(fill="x", padx=8, pady=6)
    row = ttk.Frame(body)
    row.pack(anchor="w")
    ttk.Button(row, text="Plain").pack(side="left", padx=3)
    ttk.Button(row, text="Accent", style="Accent.TButton").pack(side="left", padx=3)
    ttk.Button(row, text="Danger", style="Danger.TButton").pack(side="left", padx=3)
    ttk.Button(row, text="Ghost", style="Ghost.TButton").pack(side="left", padx=3)
    ttk.Separator(body, orient="horizontal").pack(fill="x", pady=6)
    status = ttk.Label(body, text="status label")
    status.pack(anchor="w")
    for st in ("ok", "warn", "err", "off"):
        set_status(status, st)
    set_status(status, "ok")
    ttk.Label(body, text="big label", font=FONT_BIG).pack(anchor="w")

    # card 2: input widgets
    card2, body2 = make_card(root, "Inputs")
    card2.pack(fill="x", padx=8, pady=6)
    ttk.Label(body2, text="IP:").grid(row=0, column=0, sticky="w")
    ttk.Entry(body2).grid(row=0, column=1, padx=4, pady=2)
    ttk.Spinbox(body2, from_=0, to=100).grid(row=0, column=2, padx=4)
    ttk.Combobox(body2, values=["auto", "manual", "idle"], state="readonly").grid(
        row=0, column=3, padx=4)
    ttk.Checkbutton(body2, text="LED on").grid(row=1, column=0, sticky="w", pady=2)
    ttk.Radiobutton(body2, text="mode A").grid(row=1, column=1, sticky="w")
    ttk.Radiobutton(body2, text="mode B").grid(row=1, column=2, sticky="w")
    ttk.Scale(body2, from_=0, to=100, orient="horizontal", length=220).grid(
        row=2, column=0, columnspan=4, sticky="ew", pady=4)

    # card 3: notebook with labelframe, text, canvas, scrollbar
    card3, body3 = make_card(root, "Tabs")
    card3.pack(fill="both", expand=True, padx=8, pady=6)
    nb = ttk.Notebook(body3)
    nb.pack(fill="both", expand=True)
    for name in ("Drive", "Map", "CLI"):
        tab = ttk.Frame(nb)
        nb.add(tab, text=name)
        lf = ttk.LabelFrame(tab, text="panel")
        lf.pack(fill="both", expand=True, padx=6, pady=6)
        txt = tk.Text(lf, height=4, wrap="word")
        txt.pack(side="left", fill="both", expand=True)
        sb = ttk.Scrollbar(lf, orient="vertical", command=txt.yview)
        sb.pack(side="right", fill="y")
        txt.configure(yscrollcommand=sb.set)
        cv = tk.Canvas(tab, height=40)
        cv.pack(fill="x", padx=6, pady=4)
        cv.create_text(70, 20, text="canvas widget", fill=COLORS["muted"])

    root.update_idletasks()
    print("THEME OK")
    root.destroy()


if __name__ == "__main__":
    _self_test()
