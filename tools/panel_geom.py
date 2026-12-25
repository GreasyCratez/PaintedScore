"""panel_geom.py - where everything sits on Painted Score's five pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py) and the skin (make_skin.py) all read this file,
so the art, the hardware and the touch areas cannot drift apart. The house synth panel (Strataz): pale stone between
two walnut cheeks, printed Q-Link columns with header tabs, a knurled knob + name + glass read-out in every cell.

PLAY   the plate behind a black bezel, two columns; scan and follow keys under the glass
DRAW   the plate as large as the panel allows, the map with its window marks, tools, inks and edits; one column
LANES  a drawn curve (loudness, pitch, tone, air, or the waveform) in the same frame; one column
SOUND  sixteen knobs in four columns
"""
import math

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
CT = math.cos(math.radians(TILT))
PANEL_Z = 0.42
CHEEK = 36
KNOB = (0.33, 0.37)
CAP = 0.56
SWEEP = 270.0
HEADER_Y = 32
COL_TOP, COL_BOT = 64, 620
TAB_H = 26
ROW0, PITCH, CELL_H = 98, 129, 124
WIN_H = 42

# page -> (x of the first column, width, gap); captions and the parameters' screen names, with the printed name
LAYOUT = {"PLAY": (782, 223, 8), "DRAW": (1030, 206, 8), "PHOTO": (1030, 206, 8), "LANES": (1030, 206, 8), "SOUND": (44, 292, 8)}
COLUMNS = {
    "PLAY": [("SCAN", [("Volume", "VOLUME"), ("Beats", "BEATS"), ("Start", "START"), ("Length", "LENGTH")]),
             ("LIGHT", [("Tone", "TONE"), ("Blur", "BLUR"), ("Air", "AIR"), ("Space", "SPACE")])],
    "DRAW": [("WINDOW", [("Zoom", "ZOOM"), ("View X", "ACROSS"), ("View Y", "HEIGHT"), ("Brush", "BRUSH")])],
    "PHOTO": [("PHOTOS", [("List", "LIST"), ("Tone", "TONE"), ("Beats", "BEATS"), ("Length", "LENGTH")])],
    "LANES": [("CURVES", [("Wave", "WAVE"), ("Bend", "BEND"), ("Air", "AIR"), ("Beats", "BEATS")])],
    "SOUND": [("PITCH", [("Tuning", "TUNING"), ("Octave", "OCTAVE"), ("Stretch", "STRETCH"), ("Glide", "GLIDE")]),
              ("VOICE", [("Attack", "ATTACK"), ("Release", "RELEASE"), ("Touch", "TOUCH"), ("Volume", "VOLUME")]),
              ("INK", [("Wave", "WAVE"), ("Contrast", "CONTRAST"), ("Drift", "DRIFT"), ("Air", "AIR")]),
              ("SPACE", [("Tone", "TONE"), ("Width", "WIDTH"), ("Echo", "ECHO"), ("Space", "SPACE")])],
}
PAGES = list(COLUMNS)
SUBTITLE = {
    "PLAY": "hold a note and the light reads your drawing",
    "DRAW": "time runs left to right, pitch rises",
    "PHOTO": "tap a folder or a picture",
    "LANES": "curves that every note follows along the plate",
    "SOUND": "pitch, voice, ink and space",
}
BIPOLAR = {"Octave", "Stretch"}
CHOICES = {"Tuning": 11, "Beats": 8, "Wave": 6, "Zoom": 3, "Brush": 7, "Octave": 5}

# ---- the plate -----------------------------------------------------------------------------------------------------
NEEDLE_H = 12                               # the running mark's strip, inside the glass over the cells
BEZEL = 6                                   # the black bezel's width
PLAY_FRAME = (44, COL_TOP, 774, COL_BOT)
PLAY_CELL = (11, 16)
PLAY_GLASS = (57, 99, 57 + 704, 99 + NEEDLE_H + 384)
PLAY_KEYS_Y = (510, 565)                    # two rows of 48: how it scans; what it follows
DRAW_CELL = (15, 14)
DRAW_GLASS = (54, 182, 54 + 960, 182 + NEEDLE_H + 336)
LANE_CAPTION = 26                           # one line of print inside the glass
LANE_GLASS = (54, 131, 54 + 960, 131 + NEEDLE_H + LANE_CAPTION + 360)
PHOTO_GLASS = (430, 158, 430 + 576, 158 + NEEDLE_H + 336)      # the whole plate, 9 x 14 a cell
PHOTO_CELL = (9, 14)
PHOTO_ROWS = tuple((48, 66 + 58 * r, 364, 52) for r in range(8))  # one picture name each
PHOTO_HINT = (("Open folder", 430, 86),)
PHOTO_PLACE = (430, 100, 576, 36)           # where the open folder's name is printed
MAP = (48, 68, 48 + 256, 68 + 96)           # 64 x 24 cells of 4 x 4: the whole plate, tap to move the window
KEYS_X, KEYS_X1 = 322, 1022                 # DRAW's two rows of nine edit keys
KEYS_Y = (66, 118)
TOOLS_Y = 550                               # DRAW's tools and inks, LANES' shapes
KEY_H = 48


def row(x0, x1, n, y, h, gap=8):
    w = (x1 - x0 - gap * (n - 1)) / float(n)
    return [(int(round(x0 + i * (w + gap))), y, int(round(w)), h) for i in range(n)]


# ---- keys -----------------------------------------------------------------------------------------------------------
# pale keys stay chosen (amber while they are), dark keys do one thing and spring back, as on Strataz
SCAN = ("Forward", "Reverse", "Bounce", "Freeze", "Once", "Random")
TOOL = ("Pen", "Line", "Box", "Ring", "Spray")
INK = ("Erase", "Dim", "Mid", "Bright")
LANE = ("Loudness", "Pitch", "Tone", "Air Amount", "Waveform")
READOUT = (934, 554, 1016, 608)             # DRAW: where the pen is, and which photo comes next


def keys(page):
    """name -> (touch box x y w h, printed word, pale or dark, ink swatch or None). An arrow is printed for < > ^ v."""
    k = {}
    if page == "PLAY":
        x0, x1 = PLAY_GLASS[0] - BEZEL, PLAY_GLASS[2] + BEZEL
        for w, b in zip(SCAN, row(x0, x1, 6, PLAY_KEYS_Y[0], KEY_H)):
            k[w] = (b, w, "pale", None)
        for w, b in zip(("On Key", "On Song"), row(x0, x0 + 234, 2, PLAY_KEYS_Y[1], KEY_H)):
            k[w] = (b, w, "pale", None)
    if page == "DRAW":
        top = row(KEYS_X, KEYS_X1, 9, KEYS_Y[0], KEY_H)
        for w, b in zip(("1x", "2x", "4x"), top):
            k[w] = (b, w, "pale", None)
        for w, c, b in zip(("Left", "Up", "Down", "Right", "Undo", "Redo"), "<^v>  ", top[3:]):
            k[w] = (b, c if c != " " else w, "dark", None)
        for w, b in zip(("Mirror", "Flip", "Invert", "Glow", "Copy", "Paste", "Seed"),
                        row(KEYS_X, KEYS_X1, 7, KEYS_Y[1], KEY_H)):
            k[w] = (b, w, "dark", None)
        x0 = DRAW_GLASS[0] - BEZEL
        for w, b in zip(TOOL, row(x0, x0 + 390, 5, TOOLS_Y, 62)):
            k[w] = (b, w, "pale", None)
        for i, (w, b) in enumerate(zip(INK, row(x0 + 402, x0 + 790, 4, TOOLS_Y, 62))):
            k[w] = (b, w, "pale", i)
        k["Clear"] = ((x0 + 802, TOOLS_Y, 72, 62), "Clear", "dark", None)
    if page == "PHOTO":
        for r, b in enumerate(PHOTO_ROWS):
            k["Photo Row %d" % (r + 1)] = (b, " ", "dark", None)
        x0 = PHOTO_GLASS[0] - BEZEL
        # under the list: leave the folder, and the list's own up and down
        lx, lw = PHOTO_ROWS[0][0], PHOTO_ROWS[0][2]
        for w, t, b in zip(("Folder Up", "List Back", "List More", "Drives", "Refresh", "Undo", "Redo"),
                           ("Back", "^", "v", "Drives", "Refresh", "Undo", "Redo"),
                           row(lx, lx + lw, 3, TOOLS_Y, 62) + row(x0, PHOTO_GLASS[2] + BEZEL, 4, TOOLS_Y, 62)):
            k[w] = (b, t, "dark", None)
    if page == "LANES":
        x0, x1 = LANE_GLASS[0] - BEZEL, LANE_GLASS[2] + BEZEL
        for w, b in zip(LANE, row(x0, x1, 5, 66, KEY_H)):
            k[w] = (b, w, "pale", None)
        for w, t, b in zip(("Flat", "Ramp Up", "Ramp Down", "Hill", "Scatter", "Smooth", "Undo", "Redo"),
                           ("Reset", "Rise", "Fall", "Hill", "Random", "Smooth", "Undo", "Redo"), row(x0, x1, 8, TOOLS_Y, 62)):
            k[w] = (b, t, "dark", None)
    return k


def cap(box):
    """The key cap's top inside its well: x0 y0 x1 y1. The well shows round it, and its front edge below."""
    x, y, w, h = box
    return (x + 3, y + 3, x + w - 3, y + h - 6)


def cell_rect(page, c, r):
    x0, w, gap = LAYOUT[page]
    x = x0 + (w + gap) * c
    return (x + 5, ROW0 + PITCH * r, x + w - 5, ROW0 + PITCH * r + CELL_H)


def parts(cell):
    x0, y0, x1, y1 = cell
    return dict(knob=(x0 + 46, y0 + 66), name=(x0 + 96, y0 + 36), window=(x0 + 92, y0 + 56, x1 - 5, y0 + 56 + WIN_H))


def columns(page):
    """[(caption, frame rectangle, [(screen name, printed name, cell rectangle)])]"""
    x0, w, gap = LAYOUT[page]
    return [(cap, (x0 + (w + gap) * c, COL_TOP, x0 + (w + gap) * c + w, COL_BOT),
             [(n, p, cell_rect(page, c, r)) for r, (n, p) in enumerate(ids)]) for c, (cap, ids) in enumerate(COLUMNS[page])]


def cells(page):
    return [q for _, _, col in columns(page) for q in col]


def glass(page):
    return {"PLAY": PLAY_GLASS, "DRAW": DRAW_GLASS, "PHOTO": PHOTO_GLASS, "LANES": LANE_GLASS}.get(page)
