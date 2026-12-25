"""panel_paint.py - the silver print on Painted Score's panel, one picture per page, drawn from code.

    python tools/panel_paint.py          writes tools/chassis/print_<page>.png and keys_<page>_off / _on.png (3 x screen pixels)

The house synth print (Strataz, handbook references/synth-panel.md): dark ink on pale stone, the Greasy.wtf mark and the
name in the header, a thin frame with a dark tab round every Q-Link column, scale marks round every knob. The only
colours are the inks of the drawing and the amber of a chosen key.
"""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
STONE = (226, 219, 203)
INK = (38, 34, 32)
SOFT = (92, 84, 76)
RULE = (150, 141, 127)
CREAM = (244, 238, 226)
CELLS = [(14, 34, 36), (34, 134, 124), (96, 220, 178), (255, 242, 186)]            # the drawing's four inks
KEY = {"pale": ((228, 220, 204), (12, 10, 9)), "dark": ((44, 42, 42), (250, 244, 232)), "on": ((246, 172, 66), (14, 8, 3))}
OUT = os.path.join(HERE, "chassis")


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def text(d, x, y, s, size, fill=INK, anchor="lm", track=0.0, kind="semi"):
    f = font(size, kind)
    if not track:
        d.text((x * S, y * S), s, font=f, fill=fill, anchor=anchor)
        return f.getlength(s) / S
    w = sum(f.getlength(c) for c in s) / S + track * (len(s) - 1)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def frame(d, box, title):
    x0, y0, x1, y1 = box
    d.rounded_rectangle([x0 * S, y0 * S, x1 * S, y1 * S], radius=9 * S, outline=SOFT, width=int(1.4 * S))
    f = font(19)
    w = sum(f.getlength(c) for c in title) / S + 1.8 * (len(title) - 1)
    d.rounded_rectangle([x0 * S, y0 * S, (x0 + w + 30) * S, (y0 + G.TAB_H) * S], radius=9 * S, fill=INK)
    d.rectangle([x0 * S, (y0 + 12) * S, (x0 + 12) * S, (y0 + G.TAB_H) * S], fill=INK)
    d.rectangle([(x0 + w + 18) * S, y0 * S, (x0 + w + 30) * S, (y0 + 12) * S], fill=INK)
    text(d, x0 + 15, y0 + G.TAB_H / 2.0 - 0.5, title, 19, CREAM, "lm", 1.8)


def scale(d, x, y, bipolar, steps=0):
    r = G.KNOB[0] * G.PPU
    n = steps if 2 <= steps <= 9 else 11
    for i in range(n):
        a = math.radians(-G.SWEEP / 2 + G.SWEEP * i / (n - 1))
        major = i in (0, n - 1) or (n % 2 == 1 and i == n // 2) or steps
        r0, r1 = r + 5, r + (12 if major else 9.5)
        p = [(x + q * math.sin(a), y - q * math.cos(a)) for q in (r0, r1)]
        centre = bipolar and n % 2 == 1 and i == n // 2
        d.line([(p[0][0] * S, p[0][1] * S), (p[1][0] * S, p[1][1] * S)], fill=INK if major else SOFT, width=int((3.2 if centre else 2.2 if major else 1.5) * S))


def stone():
    """limestone: a fine grain and a few bedding planes that wander across the panel"""
    rng = np.random.default_rng(8)
    h, w = G.H * S, G.W * S
    y = np.arange(h)[:, None] / h
    x = np.arange(w)[None, :] / w
    wave = 0.018 * np.sin(5.1 * x + 1) + 0.008 * np.sin(13.7 * x + 2) + 0.05 * x
    v = np.zeros((h, w), np.float32)
    for c, width, a in ((.08, .03, -3), (.21, .012, 4), (.34, .05, -4), (.47, .01, -5), (.58, .04, 4), (.71, .014, -4), (.83, .05, 3), (.95, .02, -5)):
        v += a * np.exp(-((y - c + wave) / width) ** 2)
    speck = Image.fromarray((rng.random((h // 2, w // 2)) * 255).astype(np.uint8)).resize((w, h), Image.BILINEAR).filter(ImageFilter.GaussianBlur(1.2))
    v += (np.asarray(speck, np.float32) - 127) * .055
    dots = np.asarray(Image.fromarray(((rng.random((h // 4, w // 4)) > .9988) * 255).astype(np.uint8)).resize((w, h), Image.BILINEAR).filter(ImageFilter.GaussianBlur(1.5)), np.float32)
    v -= dots * .09
    im = np.array(STONE, np.float32)[None, None] + v[..., None] * np.array([1, .97, .88], np.float32)
    return Image.fromarray(np.clip(im, 0, 255).astype(np.uint8))


def header(im, d, page):
    gc_mark.stamp(im, 64 * S, int((G.HEADER_Y - 100 / gc_mark.ASPECT / 2) * S), 100 * S, INK)
    x = 182 + text(d, 182, G.HEADER_Y - 1, "PAINTED SCORE", 31, INK, "lm", 5.0, "black") + 22
    d.line([x * S, (G.HEADER_Y - 14) * S, x * S, (G.HEADER_Y + 14) * S], fill=SOFT, width=int(1.4 * S))
    text(d, x + 20, G.HEADER_Y, G.SUBTITLE[page], 22, SOFT, "lm", 0.4, "medium")
    w = text(d, G.W - 74, G.HEADER_Y, page, 22, INK, "rm", 3.2)
    x1 = G.W - 74 - w - 16                                     # a drawing in miniature: a line that rises, in the three inks
    for k in range(4):
        d.rectangle([(x1 - 28 + 7 * k) * S, (G.HEADER_Y - 12) * S, (x1 - 22 + 7 * k) * S, (G.HEADER_Y + 12) * S], fill=CELLS[0])
        y = G.HEADER_Y + 5 - 5 * k
        d.rectangle([(x1 - 28 + 7 * k) * S, y * S, (x1 - 22 + 7 * k) * S, (y + 5) * S], fill=CELLS[1 + min(2, k)])
    d.line([44 * S, 57 * S, (G.W - 44) * S, 57 * S], fill=RULE, width=int(1.2 * S))


def paint(page, ground):
    im = ground.copy()
    d = ImageDraw.Draw(im)
    header(im, d, page)
    for caption, box, _ in G.columns(page):
        frame(d, box, caption)
    if page == "PLAY":
        frame(d, G.PLAY_FRAME, "THE SCORE")
        x = text(d, 312, G.PLAY_KEYS_Y[1] + G.KEY_H / 2, "TOUCH", 22, INK, "lm", 1.6) + 324
        d.line([x * S, (G.PLAY_KEYS_Y[1] + 24) * S, (x + 14) * S, (G.PLAY_KEYS_Y[1] + 24) * S], fill=SOFT, width=int(1.6 * S))
        text(d, x + 24, G.PLAY_KEYS_Y[1] + G.KEY_H / 2, "across: Start    up and down: Tone", 22, SOFT, "lm", 0.4, "medium")
    if page == "PHOTO":
        for words, x, y in G.PHOTO_HINT:
            text(d, x, y, words, 24, INK, "lm", 0.4, "medium")
    for name, printed, cell in G.cells(page):
        p = G.parts(cell)
        scale(d, *p["knob"], name in G.BIPOLAR, G.CHOICES.get(name, 0))
        room, track = cell[2] - 5 - p["name"][0], 1.5
        f = font(22)
        while sum(f.getlength(c) for c in printed) / S + track * (len(printed) - 1) > room and track > 0.3:
            track -= 0.3
        assert text(d, *p["name"], printed, 22, INK, "lm", track) <= room + 1, "name too long: " + printed
    im.save(os.path.join(OUT, "print_%s.png" % page.lower()))


def caps(page, on):
    """Every key cap of the page where it stands, as projected onto the caps by the bake."""
    im = Image.new("RGB", (G.W * S, G.H * S), (0, 0, 0))
    d = ImageDraw.Draw(im)
    for name, (box, word, kind, swatch) in G.keys(page).items():
        x0, y0, x1, y1 = G.cap(box)
        base, ink = KEY["on" if on and kind == "pale" else kind]
        d.rectangle([(x0 - 2) * S, (y0 - 2) * S, (x1 + 2) * S, (y1 + 2) * S], fill=base)
        cx, cy, r = (x0 + x1) / 2.0, (y0 + y1) / 2.0, 9
        if word in "<>^v":
            pts = {"^": [(0, -1), (1, .8), (-1, .8)], "v": [(0, 1), (1, -.8), (-1, -.8)], "<": [(-1, 0), (.8, -1), (.8, 1)],
                   ">": [(1, 0), (-.8, -1), (-.8, 1)]}[word]
            d.polygon([((cx + r * a) * S, (cy + r * b) * S) for a, b in pts], fill=ink)
            continue
        size = 23
        if font(size).getlength(word) / S + (22 if swatch is not None else 0) > x1 - x0 - 12:
            size = 22
        w = font(size).getlength(word) / S + (22 if swatch is not None else 0)
        assert w < x1 - x0 - 4, "key too narrow: " + word
        x = cx - w / 2
        if swatch is not None:
            d.rounded_rectangle([x * S, (cy - 8) * S, (x + 16) * S, (cy + 8) * S], radius=3 * S, fill=CELLS[swatch], outline=(8, 12, 12), width=S)
            x += 22
        text(d, x, cy, word, size, ink, "lm")
    im.save(os.path.join(OUT, "keys_%s_%s.png" % (page.lower(), "on" if on else "off")))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    ground = stone()
    for page in G.PAGES:
        paint(page, ground)
        if G.keys(page):
            caps(page, False)
            caps(page, True)
    print("print: %d pages" % len(G.PAGES))
