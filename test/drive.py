#!/usr/bin/env python3
"""Runs the screen without a screen and takes pictures of it. Used by the tests: Ui(...).tap(x, y).shot("name"); sheet() joins the pictures."""
import json, pathlib, subprocess, os
from PIL import Image
R = pathlib.Path(__file__).resolve().parent.parent; O = R / "test/run"; O.mkdir(parents=True, exist_ok=True)
class Ui:
    def __init__(s, conf=None, w=272, h=480, bits=32, port=7125, cmd=None, name="ui"):
        s.w, s.h, s.bits, s.n = w, h, bits, []; s.fb = O / f"{name}.fb"; s.conf = O / f"{name}.json"
        s.fb.unlink(missing_ok=True); s.conf.unlink(missing_ok=True)
        if conf is not None: s.conf.write_text(json.dumps(conf))
        s.err = open(O / f"{name}.log", "w"); s.p = subprocess.Popen([*(cmd or [R / "build/pc/tabaqa-screen"]), "--conf", s.conf, "--fb", s.fb, "--test", f"{w}x{h}x{bits}", "--port", str(port)], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=s.err, text=True)
    def do(s, t):
        s.p.stdin.write(t + "\n"); s.p.stdin.flush()
        while (l := s.p.stdout.readline()) and l != "ok\n": print(l, end="")
        if not l: raise SystemExit("it died: " + open(s.err.name).read()[:3000])
        return s
    def tap(s, x, y): return s.do(f"tap {x} {y}")
    def drag(s, *a): return s.do("drag %d %d %d %d" % a)
    def wait(s, ms): return s.do(f"wait {ms}")
    def shot(s, name):
        d = s.fb.read_bytes(); im = Image.frombytes("RGB", (s.w, s.h), d, "raw", "BGRX") if s.bits == 32 else Image.frombytes("RGB", (s.w, s.h), d, "raw", "BGR;16"); im.save(O / f"{name}.png"); s.n.append(name); return s
    def end(s): s.p.stdin.close(); r = s.p.wait(10); s.err.close(); t = open(s.err.name).read(); print("exit", r, t[:1500]); return s
def sheet(names, out="s", cols=5):
    a = [Image.open(O / f"{n}.png") for n in names]; w = max(i.width for i in a) + 10; h = max(i.height for i in a) + 10; rows = -(-len(a) // cols)
    s = Image.new("RGB", (w * min(cols, len(a)), h * rows), (90, 90, 90)); [s.paste(i, (k % cols * w + 5, k // cols * h + 5)) for k, i in enumerate(a)]; s.save(O / f"{out}.png")
