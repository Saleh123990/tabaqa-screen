#!/usr/bin/env python3
"""build.py pc    -> build/pc/tabaqa-screen, for this computer
build.py ke    -> out/tabaqa-screen, one static file for the printer (MIPS, needs nothing from the printer's own libraries)"""
import pathlib, subprocess, sys
R = pathlib.Path(__file__).resolve().parent.parent; T = sys.argv[1]; B = R / "build" / T; B.mkdir(parents=True, exist_ok=True)
cc = "gcc" if T == "pc" else f"{R}/venv/bin/python -m ziglang cc -target mipsel-linux-musleabi -mcpu=mips32r2"
flags = f"-O2 -g0 -ffile-prefix-map={R}=. -ffunction-sections -fdata-sections -std=gnu11 -I{R}/src -I{R}/lvgl -I{R}/cjson -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE" + (" -fsanitize=address,undefined -g" if T == "pc" else "")
own = sorted((R / "src").glob("*.c")); src = own + sorted((R / "lvgl/src").rglob("*.c")) + [R / "cjson/cJSON.c"]
n = [f"rule cc\n  command = {cc} {flags} $x -MD -MF $out.d -c $in -o $out\n  depfile = $out.d\n  deps = gcc\nrule ld\n  command = {cc} {'-fsanitize=address,undefined' if T == 'pc' else '-static -s'} -Wl,--gc-sections $in -lm -lpthread -o $out\n"]; o = []
for s in src: x = B / (str(s.relative_to(R)).replace("/", "_") + ".o"); o.append(str(x)); n.append(f"build {x}: cc {s}\n  x = {'-Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations' if s in own and 'font' not in s.name else '-w'}")
out = B / "tabaqa-screen" if T == "pc" else R / "out/tabaqa-screen"; out.parent.mkdir(exist_ok=True); n.append(f"build {out}: ld {' '.join(o)}\n")
(B / "build.ninja").write_text("\n".join(n)); sys.exit(subprocess.run(["ninja", "-C", B, "--quiet"]).returncode)
