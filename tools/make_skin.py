"""Painted Score's skin: the live parts on top of the rendered panel.

    python tools/make_skin.py            reads build/params.json, writes skins/ and docs/skin-preview/

The pages are 3D plates baked once with Blender (tools/panel_paint.py, tools/render_plates.py -> tools/chassis/, checked
in). This script needs Pillow + NumPy. Positions come from tools/panel_geom.py.

The drawing is film strips on parameters: a Tile holds four cells (256 pictures). DRAW shows the Tiles at 1x, and at 2x
and 4x the 128 View parameters, which the plugin fills from the window on the plate. A film strip stays under 8192 px
(handbook, engineering.md), so the pictures are small and the MPC stretches each to its place.
"""
import json, os, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont
here = Path(__file__).resolve().parent
root = here.parent
sys.path.insert(0, str(Path(os.getenv("MPC_SDK", root.parents[1])) / "tools"))
from gen_ui import Obj, obj, entry, component_definition as comp, action, knob_filmstrip_data, overlay_component, \
    knob_overlay_data, button_data, hit_button, HIT_IMAGE, dump_json
from skin_art import track_edit_icon
import panel_geom as G
import gc_mark                                    # the Greasy.wtf mark is printed by panel_paint.py
from knob_indent_line import indent_line_strip

P = json.loads((root / "build/params.json").read_text())["params"]
ID = {}
for q in P:
    ID.setdefault(q["name"], q["index"])
OUT, SHOW = root / "skins", root / "docs/skin-preview"
CHASSIS = here / "chassis"
PTR = json.loads((CHASSIS / "pointer.json").read_text())
GOLD, IVORY = (255, 206, 128), (226, 230, 234)
WARM, FOCUS = (250, 240, 220), (196, 120, 40)              # the read-outs and the focus outline, as on Strataz
CELLS = [(14, 34, 36), (34, 134, 124), (96, 220, 178), (255, 242, 186)]            # no ink, dim, mid, bright
TILE1, VIEW1, LANE1 = ID["Tile 1"], ID["View 1"], ID["Level Point 1"]
KNOB, FRAMES, VALUE = 72, 101, 28
for d in (OUT, SHOW):
    d.mkdir(parents=True, exist_ok=True)
for old in OUT.glob("*"):
    old.unlink()                                  # skins/ is generated: nothing of the previous look may stay behind

assets, tabs, links = {}, [], []
defs = {"knob overlay": overlay_component("KnobOverlay", knob_overlay_data(False), "ff0f1214")}
ACTS = [action("Mouse Down", "Q-Link", "Data", ""), action("Double Click", "Show Overlay", "Data", "knob overlay"),
        action("Enter Pressed", "Show Overlay", "Data", "knob overlay")]


for param, words in (("Scan", G.SCAN), ("Tool", G.TOOL), ("Ink", G.INK), ("Lane", G.LANE)):
    print("%s keys %s, choices %s" % (param, words, P[ID[param]]["choices"]))
    assert len(words) == len(P[ID[param]]["choices"])


def handle(i): return "Parameter %d" % i
def rect(*v): return " ".join(str(int(round(x))) for x in v)
def argb(c): return "ff%02x%02x%02x" % tuple(c[:3])
def when(name, k, n): return ["IndexedEnabling/%d/%d/%s" % (k, n, handle(ID[name]))]


def font(size, kind="BarlowSemiCondensed-SemiBold"):
    return ImageFont.truetype(str(here / "fonts" / (kind + ".ttf")), size)


def asset(name, make):
    if name not in assets:
        assets[name] = make()
    return name


def film(file, n):
    return obj(("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", file), ("numFrames", n), ("handleName", "Data"))


def picture(name, file, n, i, box, cond=None):
    kids.append(entry(name, "Image", film(file, n), rect(*box), "No", "Hide" if cond else "Show", "Always",
                      remap=[("Data", handle(i))], invalidating=cond))


def pad(name, px, py, box, cond=None):
    asset("clearpen.png", lambda: Image.new("RGBA", (2, 2)))
    kids.append(entry(name, "XYPad", obj(("version", 1), ("xPositionHandle", handle(ID[px])), ("yPositionHandle", handle(ID[py])),
                ("image", "clearpen.png")), rect(*box), "No", "Hide" if cond else "Show", "Always", invalidating=cond))


def label(col, size, just="left"):
    return obj(("version", 1), ("textStyle", obj(("version", 1), ("font", obj(("version", 1), ("name", "Titillium Web"),
               ("style", "SemiBold"), ("height", float(size)))), ("colour", argb(col)),
               ("justification", just + " verticallyCentred"), ("case", "Original"))), ("type", "Value"), ("handleName", "Data"))


# ---- ink --------------------------------------------------------------------------------------------------------------
def cell_strip(w, h, each, frames):
    """`each` cells above one another, two bits a cell, the lowest pair at the bottom. Lit cells glow from the middle."""
    ss = 4
    art = []
    for v, col in enumerate(CELLS):
        im = Image.new("RGB", (w * ss, h * ss), (6, 16, 18))
        d = ImageDraw.Draw(im)
        d.rounded_rectangle((0, 0, w * ss - ss - 1, h * ss - ss - 1), ss * min(w, h) // 6, fill=col)
        if v:
            m = max(ss, min(w, h) * ss // 5)
            d.rounded_rectangle((m, m, w * ss - ss - 1 - m, h * ss - ss - 1 - m), ss * min(w, h) // 8,
                                fill=tuple(min(255, int(c * 1.22 + 10)) for c in col))
        art.append(im.resize((w, h), Image.LANCZOS))
    out = Image.new("RGB", (w, h * each * frames))
    for f in range(frames):
        for k in range(each):
            out.paste(art[(f >> (2 * k)) & 3], (0, (f * each + each - 1 - k) * h))
    assert out.height < 8192
    return out


def plate(gx, gy, cw, ch, name, cond=None):
    small = cw < 8
    file = asset("map.png" if small else "cells.png", lambda: cell_strip(4, 4, 4, 256) if small else cell_strip(14, 7, 4, 256))
    for x in range(64):
        for j in range(6):
            picture("%s %d" % (name, x * 6 + j), file, 256, TILE1 + x * 6 + j, (gx + cw * x, gy + (5 - j) * 4 * ch, cw, 4 * ch), cond)


def needle(w):
    im = Image.new("RGBA", (w, G.NEEDLE_H * 65))
    d = ImageDraw.Draw(im)
    for f in range(1, 65):
        x, y = (f - .5) * w / 64, G.NEEDLE_H * f
        d.polygon([(x - 7, y), (x + 7, y), (x, y + 10)], fill=GOLD)
    return im


# ---- keys: cut from the two bakes, at rest and with the pale caps lit amber ----------------------------------------------
def button(name, i, k=1, n=1):
    x, y, w, h = keyset[name][0]
    base = "key_%s_%s" % (page_name.lower(), name.lower().replace(" ", "_"))
    cut = lambda tag: Image.open(CHASSIS / ("plate_%s%s.png" % (page_name.lower(), tag))).convert("RGB").crop((x, y, x + w, y + h))
    off = asset(base + ".png", lambda: cut(""))
    on = asset(base + "_on.png", lambda: cut("_on")) if n > 1 else off
    unused.discard(name)
    kids.append(entry(name, "Button", button_data(on, off, k, n), rect(x, y, w, h), "No", "Show", "Always", remap=[("Data", handle(i))]))


# ---- knobs and read-outs -------------------------------------------------------------------------------------------------
def pointer_strip():
    c = KNOB / 2.0
    return indent_line_strip(KNOB, FRAMES, (c, c + PTR["dy"]), (PTR["rx"], 0), (0, -PTR["ry"]), sweep=G.SWEEP,
                             rho=(0.16, 0.95), width=0.19, depth=1.0, paint=(250, 250, 246))


def cell(name, q):
    x0, y0, x1, y1 = q
    w, h, p = x1 - x0, y1 - y0, G.parts(q)
    kx, ky = p["knob"]
    a, b, c, e = p["window"]
    asset("pointer.png", pointer_strip)
    key = "cell %d %d" % (w, h)
    if key not in defs:
        defs[key] = comp(ACTS, [
            entry("focus", "Focus", obj(("version", 1), ("backgroundColour", "1cffffff"), ("outlineColour", argb(FOCUS)),
                  ("backgroundInset", 1.), ("outlineThickness", 2.)), rect(0, 0, w, h), "No", "Show", "WhenFocussed"),
            entry("knob", "Knob", knob_filmstrip_data("pointer.png", FRAMES), rect(kx - x0 - KNOB / 2, ky - y0 - KNOB / 2, KNOB, KNOB),
                  "No", "Show", "Always"),
            entry("value", "Label", label(WARM, VALUE), rect(a - x0 + 7, b - y0, c - a - 9, e - b), "No", "Show", "Always")], "00000000")
    kids.append(entry(name, key, obj(("version", 1), ("handleName", "Data")), rect(x0, y0, w, h), "Yes", "Hide", "Always",
                      remap=[("Data", handle(ID[name]))]))


# ---- pages ---------------------------------------------------------------------------------------------------------------
def qmap(groups):
    q = {13 + c - 4 * r: ID[n] for c, col in enumerate(groups) for r, n in enumerate(col)}
    return Obj(("Q-Link %d" % n, q.get(n, -1)) for n in range(1, 17))


def bed(q):
    """Dark behind the picture, with the ruler's ticks: every eighth column a long one."""
    x0, y0, x1, y1 = q
    ImageDraw.Draw(bg).rectangle((x0, y0, x1 - 1, y1 - 1), fill=(5, 12, 14, 255))
    d = ImageDraw.Draw(bg)
    for k in range(0, 65):
        x = x0 + min(x1 - x0 - 1, k * (x1 - x0) // 64)
        if k % 4 == 0:
            d.line((x, y0 + (2 if k % 8 == 0 else 7), x, y0 + G.NEEDLE_H - 2), fill=(92, 142, 128, 255) if k % 8 == 0 else (48, 84, 78, 255))


def page(name):
    global bg, kids, keyset, unused, page_name
    page_name, keyset = name, G.keys(name)
    unused = set(keyset)
    bg = Image.open(CHASSIS / ("plate_%s.png" % name.lower())).convert("RGBA")
    kids = []
    num = len(tabs)
    if G.glass(name):
        gx0, gy0, gx1, gy1 = G.glass(name)
        gw, top = gx1 - gx0, gy0 + G.NEEDLE_H
        bed(G.glass(name))
        strip = asset("needle_%d.png" % gw, lambda: needle(gw))
    if name == "PLAY":
        cw, ch = G.PLAY_CELL
        plate(gx0, top, cw, ch, "ink")
        picture("reading", strip, 65, ID["Cursor"], (gx0, gy0, gw, G.NEEDLE_H))
        pad("scrub", "Start", "Tone", (gx0, top, gw, gy1 - top))
        for param, names in (("Scan", G.SCAN), ("Follow", ("On Key", "On Song"))):
            for k, n in enumerate(names):
                button(n, ID[param], k, len(names))
    if name == "PHOTO":
        cw, ch = G.PHOTO_CELL
        plate(gx0, top, cw, ch, "ink")
        picture("reading", strip, 65, ID["Cursor"], (gx0, gy0, gw, G.NEEDLE_H))
        # each name is printed on its key; the tap target lies over both, or the text would swallow the touch
        asset(HIT_IMAGE, lambda: Image.new("RGBA", (8, 8)))
        for r, (x, y, w, h) in enumerate(G.PHOTO_ROWS):
            key, n = "Photo Row %d" % (r + 1), "Row Name %d" % (r + 1)
            unused.discard(key)
            defs["row"] = comp([], [entry("value", "Label", label(WARM, 24), rect(0, 0, w - 32, h - 10), "No", "Show", "Always")], "00000000")
            kids.append(entry(n, "row", obj(("version", 1), ("handleName", "Data")), rect(x + 18, y + 4, w - 32, h - 10), "No",
                              "Show", "Always", remap=[("Data", handle(ID[n]))]))
            kids.append(hit_button(key, 1, 1, rect(x, y, w, h), remap=[("Data", handle(ID[key]))]))
        for n in sorted(unused, key=list(keyset).index):
            button(n, ID[n])
        x, y, w, h = G.PHOTO_PLACE
        defs["place"] = comp([], [entry("value", "Label", label((38, 34, 32), 26), rect(0, 0, w, h), "No", "Show", "Always")], "00000000")
        kids.append(entry("open folder", "place", obj(("version", 1), ("handleName", "Data")), rect(x, y, w, h), "No", "Show",
                          "Always", remap=[("Data", handle(ID["Folder Name"]))]))
        # the chosen picture's name, printed in the header
        defs["name"] = comp([], [entry("value", "Label", label((38, 34, 32), 22, "right"), rect(0, 0, 300, 32), "No", "Show", "Always")], "00000000")
        kids.append(entry("picture name", "name", obj(("version", 1), ("handleName", "Data")), rect(770, 17, 300, 32), "No", "Show",
                          "Always", remap=[("Data", handle(ID["Picture Name"]))]))
    if name == "DRAW":
        cw, ch = G.DRAW_CELL
        plate(gx0, top, cw, ch, "ink", when("Zoom", 0, 3))
        for z, each, h in ((1, 3, 28), (2, 2, 42)):
            n = 64 >> z
            file = asset("zoom%d.png" % (2 ** z), lambda: cell_strip((30, 60)[z - 1], h, each, 64))
            for x in range(n):
                for j in range(4):
                    picture("zoom%d %d" % (z, x * 4 + j), file, 64, VIEW1 + x * 4 + j,
                            (gx0 + x * gw // n, top + (3 - j) * each * h, gw // n, each * h), when("Zoom", z, 3))
        picture("reading", strip, 65, ID["Cursor"], (gx0, gy0, gw, G.NEEDLE_H), when("Zoom", 0, 3))
        picture("reading close", strip, 65, ID["View Cursor"], (gx0, gy0, gw, G.NEEDLE_H),
                ["RangedEnabling/1/2/3/" + handle(ID["Zoom"])])
        pad("pen", "Pen X", "Pen Y", (gx0, top, gw, gy1 - top))
        # the map: the whole plate in small, two marks for the window, a touch moves it
        mx, my, mx1, my1 = G.MAP
        plate(mx, my, 4, 4, "map")
        for z in (1, 2):
            sx, sy = 256 >> z, (48, 32)[z - 1]
            def across(sx=sx):
                im = Image.new("RGBA", (256, 6 * 49)); d = ImageDraw.Draw(im)
                for f in range(49):
                    x = f / 48 * (256 - sx)
                    d.rectangle((x, f * 6, x + sx - 1, f * 6 + 5), fill=GOLD)
                return im
            def height(sy=sy):
                im = Image.new("RGBA", (6, 96 * 17)); d = ImageDraw.Draw(im)
                for f in range(17):
                    y = (1 - f / 16) * (96 - sy)
                    d.rectangle((0, f * 96 + y, 5, f * 96 + y + sy - 1), fill=GOLD)
                return im
            picture("window across %d" % z, asset("across%d.png" % z, across), 49, ID["View X"], (mx, my1 - 5, 256, 6), when("Zoom", z, 3))
            picture("window height %d" % z, asset("height%d.png" % z, height), 17, ID["View Y"], (mx1 - 5, my, 6, 96), when("Zoom", z, 3))
        pad("map touch", "View X", "View Y", (mx, my, 256, 96))
        for param, names in (("Zoom", ("1x", "2x", "4x")), ("Tool", G.TOOL), ("Ink", G.INK)):
            for k, n in enumerate(names):
                button(n, ID[param], k, len(names))
        for n in sorted(unused, key=list(keyset).index):
            button(n, ID[n])
        # where the pen is
        x0, y0, x1, y1 = G.READOUT
        w, h = x1 - x0, (y1 - y0) // 2
        defs["note"] = comp([], [entry("value", "Label", label(WARM, 24, "horizontallyCentred"), rect(0, 0, w, h), "No", "Show", "Always")], "00000000")
        kids.append(entry("Spot reading", "note", obj(("version", 1), ("handleName", "Data")), rect(x0, y0 + h // 2, w, h), "No", "Show",
                          "Always", remap=[("Data", handle(ID["Spot"]))]))
    if name == "LANES":
        for k, n in enumerate(G.LANE):
            button(n, ID["Lane"], k, 5)
        hints = ["how loud the plate plays at each place", "bends every note: the middle is in tune, Bend sets how far",
                 "how open the upper rows are", "how much of the Air knob gets through",
                 "one turn of the wave every row plays; drawing it switches Wave to Drawn"]
        y0, bw = top + G.LANE_CAPTION, gw // 32
        def bars(two):
            h, ss = 160, 2
            im = Image.new("RGB", (bw * ss, h * 49), CELLS[0]); d = ImageDraw.Draw(im)
            for f in range(49):
                y = f * h
                d.rectangle((bw * ss - 3, y, bw * ss, y + h), fill=(6, 16, 18))
                if two:
                    d.line((0, y + h // 2, bw * ss, y + h // 2), fill=(52, 98, 90))
                a, b = sorted((h - 1 - f / 48 * (h - 1), (h - 1) / 2 if two else h))
                d.rectangle((1, y + a, bw * ss - 5, y + min(h - 1, b)), fill=(40, 146, 128) if not two else (70, 176, 146))
                t = h - 1 - f / 48 * (h - 1)
                d.rectangle((1, y + max(0, t - 2), bw * ss - 5, y + min(h - 1, t + 2)), fill=CELLS[3])
            return im
        for l in range(5):
            two = l in (1, 4)
            file = asset("bar_%s.png" % ("middle" if two else "low"), lambda: bars(two))
            def hint(l=l):
                im = Image.new("RGBA", (gw, G.LANE_CAPTION))
                ImageDraw.Draw(im).text((12, G.LANE_CAPTION / 2), hints[l], font=font(22), fill=(128, 190, 174), anchor="lm")
                return im
            kids.append(entry("hint %d" % l, "Image", obj(("version", 2), ("imageType", "Regular"), ("colour", "0"),
                        ("image", asset("hint%d.png" % l, hint))), rect(gx0, top, gw, G.LANE_CAPTION), "No", "Hide", "Always",
                        invalidating=when("Lane", l, 5)))
            for i in range(32):
                picture("lane%d %d" % (l, i), file, 49, LANE1 + 32 * l + i, (gx0 + bw * i, y0, bw, gy1 - y0), when("Lane", l, 5))
        picture("reading", strip, 65, ID["Cursor"], (gx0, gy0, gw, G.NEEDLE_H), ["RangedEnabling/0/3/5/" + handle(ID["Lane"])])
        pad("curve", "Lane X", "Lane Y", (gx0, y0, gw, gy1 - y0))
        for n in sorted(unused, key=list(keyset).index):
            button(n, ID[n])
    assert not unused, unused
    groups, boxes = [], []
    for _, (fx0, _, fx1, _), col in G.columns(name):
        for n, _, q in col:
            cell(n, q)
        groups.append([n for n, _, _ in col])
        boxes.append(rect(fx0 + 3, G.ROW0 - 3, fx1 - fx0 - 6, G.PITCH * 3 + G.CELL_H + 6))
    file = "page_%d.png" % num
    assets[file] = bg.convert("RGB")
    tabs.append(obj(("version", 1), ("tabName", name), ("fnKeyIndex", num), ("fnKeySubIndex", 0),
                    ("componentDefinition", comp([], kids, "ffbdb5a6", bg_image=file)), ("qlinkBoundsData", boxes)))
    if name == "PHOTO":   # Bank heads the Q-Links (all a host without a touch screen has); Length moves to column 2
        groups = [["Bank"] + groups[0][:3], groups[0][3:]]
    links.append(obj(("Tab", num + 1), ("SubTab", 1), ("Bank Direction", "Column"), ("Q-Links", qmap(groups))))


for name in G.PAGES:
    page(name)
strings = [obj(("key", handle(p["index"])), ("value", p["choices"])) for p in P if p["kind"] == "choice"]
info = obj(("version", 1), ("type", "CompleteDescription"))
tui = obj(("pageData", obj(("version", 1), ("componentDefinitions", obj(("version", 2), ("importFiles", []), ("localComponentDefinitions",
          [obj(("key", k), ("value", v)) for k, v in defs.items()]))), ("replacementStrings", strings), ("info", info), ("tabs", tabs))))
program = [[n for n, _ in ids] for _, ids in G.COLUMNS["PLAY"] + G.COLUMNS["SOUND"][:2]]
ql = obj(("version", 4), ("info", info), ("Screen Mode Q-Links", obj(("version", 4), ("map", links))), ("Program Mode Q-Links", qmap(program)))
def compact(text):                                # 1400 pictures: indentation alone would be most of the file
    return "\n".join(line.strip() for line in text.splitlines()) + "\n"
(OUT / "TUI.json").write_text(compact(dump_json(tui)), encoding="utf8")
(OUT / "Q-Links.json").write_text(dump_json(ql) + "\n", encoding="utf8")
total = 0
for name, im in assets.items():
    im.save(OUT / name, optimize=True)
    total += 0 if name.startswith("page_") else im.width * im.height * 4
print("skin: %d images, strips unpack to %.1f MB, TUI.json %.2f MB" % (len(assets), total / 1e6, (OUT / "TUI.json").stat().st_size / 1e6))

# ---- Sounds mode tile and Track Edit icon: the lit drawing; on the tile, over the pale panel with the name in ink ------------
def score(w, h, y0, y1, back):
    art = Image.new("RGBA", (w, h), back)
    d = ImageDraw.Draw(art, "RGBA")
    cw, ch = w / 64, h / (y1 - y0)
    for x in range(64):
        for y in range(y0, y1):
            ink = (round(P[TILE1 + x * 6 + y // 4]["default"] * 255) >> (2 * (y % 4))) & 3
            if ink:
                d.rounded_rectangle((cw * x + 1, ch * (y1 - 1 - y) + 1, cw * (x + 1) - 2, ch * (y1 - y) - 2), 3, fill=CELLS[ink])
    return art


yy, xx = np.mgrid[:384, :896].astype(np.float32)
u, v = (xx / 896)[:, :, None], (yy / 384)[:, :, None]
wash = np.array((24, 150, 132)) * (1 - u) + np.array((30, 62, 150)) * u
icon = Image.fromarray(np.uint8(np.clip(wash * (1.05 - .45 * v), 0, 255))).convert("RGBA")
icon.alpha_composite(score(896, 384, 0, 24, (0, 0, 0, 0)))
dest = root / "browser_images"
track_edit_icon(icon, str(dest / "trackedit.png"))
stone = Image.open(CHASSIS / "print_sound.png").convert("RGB")            # the panel's own stone, away from any print
patch = stone.crop((60, 600, 100, 660))
art = patch.resize((810, 330), Image.BILINEAR).convert("RGBA")
d = ImageDraw.Draw(art)
d.rounded_rectangle((18, 18, 791, 178), 12, fill=(18, 17, 18))
pic = score(748, 136, 6, 22, (6, 16, 18, 255))
art.paste(pic.convert("RGB"), (31, 30))
d.text((405, 250), "PAINTED SCORE", font=font(104, "TitilliumWeb-Black"), fill=(38, 34, 32), anchor="mm")
art.resize((270, 110), Image.LANCZOS).convert("RGB").save(dest / "soundsmode.png")
