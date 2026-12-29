#!/usr/bin/env python3
"""Turns Alexandria (OFL) into LVGL fonts. LVGL joins Arabic letters through Unicode's old "presentation forms", which the font only has as glyph
variants, so those code points are pointed at the right variants first."""
import pathlib, subprocess, unicodedata
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
R = pathlib.Path(__file__).resolve().parent.parent; (R / "build").mkdir(exist_ok=True)
def forms(f):
    cm = f.getBestCmap(); gs = f["GSUB"].table; sub = {}; lig = {}
    for fr in gs.FeatureList.FeatureRecord:
        for li in fr.Feature.LookupListIndex:
            for st in gs.LookupList.Lookup[li].SubTable:
                st = getattr(st, "ExtSubTable", st)
                if fr.FeatureTag in ("init", "medi", "fina") and hasattr(st, "mapping"): sub.setdefault(fr.FeatureTag, {}).update(st.mapping)
                if fr.FeatureTag in ("rlig", "liga", "calt") and hasattr(st, "ligatures"):
                    for a, ls in st.ligatures.items():
                        for l in ls: lig[(a, *l.Component)] = l.LigGlyph
    add, missing = {}, []
    for c in range(0xFE80, 0xFEFD):
        d = unicodedata.decomposition(chr(c)).split()
        if not d: continue
        tag = {"<isolated>": None, "<initial>": "init", "<medial>": "medi", "<final>": "fina"}[d[0]]; b = [cm.get(int(x, 16)) for x in d[1:]]; g = None
        if None in b: missing.append(hex(c)); continue
        if len(b) == 1: g = sub[tag].get(b[0]) if tag else b[0]
        else:
            m = lambda t, x: sub[t].get(x, x)
            for k in ((m("medi" if tag else "init", b[0]), m("fina", b[1])), tuple(b)): g = g or lig.get(k)
        if g: add[c] = g
        else: missing.append(hex(c))
    return add, missing
for name, size, w, digits in (("small", 13, 500, 0), ("body", 16, 500, 0), ("bold", 16, 700, 0), ("title", 22, 700, 0), ("huge", 58, 700, 1)):
    f = instantiateVariableFont(TTFont(R / "fonts/alexandria.ttf"), {"wght": w}); add, missing = forms(f)
    for t in f["cmap"].tables:
        if t.isUnicode() and t.format in (4, 12): t.cmap.update(add)
    p = R / f"build/{name}.ttf"; f.save(p)
    r = ["-r", "0x25,0x2D,0x2E,0x30-0x3A,0x2013"] if digits else ["-r", "0x20-0x7E,0xA0-0xFF,0x2013,0x2026,0x60C,0x61B,0x61F,0x621-0x63A,0x640-0x64A,0x660-0x669," + ",".join(hex(c) for c in add)]
    subprocess.run(["npx", "-y", "lv_font_conv", "--font", p, *r, "--size", str(size), "--bpp", "4", "--format", "lvgl", "--no-compress", "--lv-include", "lvgl.h", "--force-fast-kern-format", "-o", R / f"src/font_{name}.c", "--lv-font-name", f"font_{name}", *([] if digits else ["--lv-fallback", "lv_font_montserrat_16" if size < 20 else "lv_font_montserrat_22"])], check=True)
    c = R / f"src/font_{name}.c"; c.write_text(c.read_text().replace(f"{R}/", "")) # its first comment repeats the command, paths and all
    print(name, "missing", missing)
