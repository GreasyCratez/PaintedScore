"""Render every page as the MPC should show it, with the transparent touch pads left out (the SDK's preview paints a pad's
puck as an opaque placeholder), and DRAW also at 2x and 4x and LANES with each curve, into docs/skin-preview/."""
import json, sys
from pathlib import Path
p = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(p.parents[1] / "tools"))
import preview_ui
original = preview_ui.Renderer.draw_widget
def render(self, canvas, ctype, data, *args, **kwargs):
    if ctype == "XYPad" and data.get("image") == "clearpen.png":
        return
    return original(self, canvas, ctype, data, *args, **kwargs)
preview_ui.Renderer.draw_widget = render
out = p / "docs/skin-preview"
data = json.loads((p / "build/params.json").read_text())
P = data["params"]
ID = {}
for q in P:
    ID.setdefault(q["name"], q["index"])
def put(name, norm, shown=None):
    q = P[ID[name]]
    q["default"] = norm
    if shown is not None:
        q["display"] = shown
def shoot(tag, keep):
    file = p / "build/preview_params.json"
    file.write_text(json.dumps(data))
    tmp = p / "build/preview_tmp"
    tmp.mkdir(exist_ok=True)
    for f in tmp.glob("*.png"):
        f.unlink()
    code = preview_ui.main([str(p), "--params", str(file), "--file", "TUI.json", "--out", str(tmp)])
    if code:
        raise SystemExit(code)
    for f in tmp.glob("*.png"):
        for k in keep:
            if k in f.name:
                f.replace(out / ("%s%s.png" % (k, tag)))
                break
for f in out.glob("*.png"):
    f.unlink()                                                    # previews are generated
tiles = [round(P[ID["Tile 1"] + i]["default"] * 255) for i in range(384)]
at = lambda x, y: (tiles[x * 6 + y // 4] >> (2 * (y % 4))) & 3
put("Cursor", 20 / 64); put("Spot", .5, "18 : +7 st")
for r, n in enumerate(("Beach >", "Family and friends >", "cat.jpg", "* mountains.png", "my drawing.bmp")):
    P[ID["Row Name %d" % (r + 1)]]["display"] = n
for r in range(5, 8):
    P[ID["Row Name %d" % (r + 1)]]["display"] = ""
put("List", 0, "1/1"); put("Folder Name", 0, "USB STICK/Holiday 2026"); put("Picture Name", 0, "mountains.png")
shoot("", ["PLAY", "DRAW", "PHOTO", "SOUND", "LANES"])
for z, each, vx, vy in ((1, 3, 12, 4), (2, 2, 14, 5)):
    n, rows = 64 >> z, (12, 8)[z - 1]
    x0, y0 = round(vx / 48 * (64 - n)), round(vy / 16 * (24 - rows))
    for x in range(n):
        for j in range(4):
            v = sum(at(x0 + x, y0 + j * each + k) << (2 * k) for k in range(each))
            P[ID["View 1"] + x * 4 + j]["default"] = v / 63
    put("Zoom", z / 2, "%dx" % 2 ** z); put("View X", vx / 48, str(x0 + 1)); put("View Y", vy / 16, str(y0 + 1)); put("View Cursor", .4)
    shoot("-%dx" % 2 ** z, ["DRAW"])
import math
shape = {0: lambda t: .72 - .28 * math.cos(6.283 * t), 1: lambda t: .5 + .3 * math.sin(9 * t), 4: lambda t: .5 + .36 * math.sin(6.283 * t) + .12 * math.sin(18.85 * t)}
for l, f in shape.items():
    for i in range(32):
        P[ID["Level Point 1"] + 32 * l + i]["default"] = round(f(i / 31) * 48) / 48
    put("Lane", l / 4)
    shoot("-" + ("LOUDNESS", "PITCH", "", "", "WAVEFORM")[l], ["LANES"])
