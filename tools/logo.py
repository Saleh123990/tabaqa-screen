#!/usr/bin/env python3
"""The Tabaqa logo, once: the letter ط printed by a nozzle. Writes the SVGs, the Android icons and the screen's own copy.   venv/bin/python tools/logo.py"""
import pathlib, subprocess, sys
R = pathlib.Path(__file__).resolve().parent.parent; A = R.parent / "printer-app/app/src/main/res"; O = R / "docs/logo"
BROWN, YELLOW, ORANGE = "#3A2114", "#FFD046", "#FF9F45"
STEM = "M76 72V152"; LETTER = "M34 152H128C158 152 170 138 166 120C160 96 118 98 76 152"; NOZZLE = "M56 24h40v16l-13 18h-14l-13 -18z"; W = 20
mark = lambda a=ORANGE, b=YELLOW: f'<g fill="none" stroke-width="{W}" stroke-linecap="round" stroke-linejoin="round"><path d="{STEM}" stroke="{b}"/><path d="{LETTER}" stroke="{a}"/></g><path d="{NOZZLE}" fill="{a}" stroke="{a}" stroke-width="5" stroke-linejoin="round"/>'
svg = lambda b, v="0 0 200 200": f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{v}">{b}</svg>\n'
place = lambda k, x=100, y=100, **c: f'<g transform="translate({x - 100 * k:g} {y - 92 * k:g}) scale({k})">{mark(**c)}</g>'
O.mkdir(parents=True, exist_ok=True)
app = f'<rect width="200" height="200" rx="46" fill="{BROWN}"/>' + place(.86)
# the printer's screen: the same letter inside an upright glass
screen = f'<rect width="200" height="200" rx="46" fill="{ORANGE}"/><rect x="44" y="20" width="112" height="160" rx="18" fill="{BROWN}"/><rect x="86" y="164" width="28" height="6" rx="3" fill="{ORANGE}"/>' + place(.58, 100, 92)
(O / "app.svg").write_text(svg(app)); (O / "screen.svg").write_text(svg(screen)); (O / "mark.svg").write_text(svg(mark())); (O / "play-512.svg").write_text(svg(f'<rect width="200" height="200" fill="{BROWN}"/>' + place(.8)))
def vector(a, b, note):
    k = .32; p = lambda d, c: f'    <path android:pathData="{d}" android:strokeColor="{c}" android:strokeWidth="{W}" android:strokeLineCap="round" android:strokeLineJoin="round"/>\n'
    return f'<!-- {note} -->\n<vector xmlns:android="http://schemas.android.com/apk/res/android" android:width="108dp" android:height="108dp" android:viewportWidth="108" android:viewportHeight="108">\n  <group android:scaleX="{k}" android:scaleY="{k}" android:translateX="{54 - 100 * k:g}" android:translateY="{54 - 92 * k:g}">\n' + p(STEM, b) + p(LETTER, a) + f'    <path android:pathData="{NOZZLE}" android:fillColor="{a}" android:strokeColor="{a}" android:strokeWidth="5" android:strokeLineJoin="round"/>\n  </group>\n</vector>\n'
if A.exists():
    (A / "drawable/icon.xml").write_text(vector(ORANGE, YELLOW, "made by tabaqa-screen/tools/logo.py")); small = vector("#FFFFFF", "#FFFFFF", "one colour, for the status bar and themed icons").replace('viewportWidth="108" android:viewportHeight="108"', 'viewportWidth="108" android:viewportHeight="108"')
    (A / "drawable/icon_flat.xml").write_text(small)
# for LVGL: two masks, coloured by the theme
from PIL import Image
def mask(part, n, w=120):
    s = O / f".{n}.svg"; g = O / f".{n}.png"; s.write_text(svg(part, "14 14 172 156")); h = round(w * 156 / 172); subprocess.run(["rsvg-convert", "-w", str(w), "-h", str(h), "-o", g, s], check=True); d = Image.open(g).getchannel("A").tobytes(); s.unlink(); g.unlink()
    return f"static const uint8_t {n}_px[] = {{{','.join(map(str, d))}}};\nconst lv_image_dsc_t {n} = {{.header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .w = {w}, .h = {h}, .stride = {w}}}, .data_size = {len(d)}, .data = {n}_px}};\n"
none = "#00000000"
(R / "src/logo.c").write_text('// made by tools/logo.py\n#include "lvgl.h"\n' + mask(mark(b="none"), "logo_letter") + mask(mark(a="none"), "logo_thread"))
