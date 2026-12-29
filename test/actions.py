"""Every button against a pretend printer; the commands that reach it must be exactly these. English, so that x and y are easy to follow."""
import sys, urllib.request, urllib.parse, json, subprocess, time, pathlib; from drive import *
FAKE = pathlib.Path.home() / "Projects/printer-app"; P = int(sys.argv[1]) if len(sys.argv) > 1 else 7141; CMD = sys.argv[2:] or None
def fake(): p = subprocess.Popen([FAKE / "engine/venv/bin/python", FAKE / "tools/fake_printer.py", str(P)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); time.sleep(1.5); return p
def ctl(k=None, f=None, v=None): return json.loads(urllib.request.urlopen(f"http://127.0.0.1:{P}/ctl" + ("?" + urllib.parse.urlencode({"k": k, "f": f, "v": json.dumps(v)}) if k else "")).read())
bad = 0
def want(name, *lines):
    global bad, seen; l = ctl(); got = l[seen:]; seen = len(l); ok = got == list(lines); bad += not ok; print("ok  " if ok else "BAD ", name, "" if ok else f"got {got}")
srv = fake(); seen = 0; n = f"a{P}"; G = lambda s: "SAVE_GCODE_STATE NAME=tabaqa_ui\n" + s + "\nRESTORE_GCODE_STATE NAME=tabaqa_ui"
try:
    u = Ui({"arabic": False, "dark": True, "turn": 0}, port=P, cmd=CMD, name=n); u.wait(1500)
    u.tap(170, 450).tap(70, 95); u.tap(41, 249); want("move before homing is refused"); u.tap(102, 249).wait(300); want("home", "G28")
    u.tap(52, 126).tap(163, 249).tap(41, 249).tap(231, 187).tap(231, 311); want("move 1 mm", *[G(f"G91\nG1 {a} F{f}") for a, f in (("X1", 6000), ("X-1", 6000), ("Z1", 600), ("Z-1", 600))])
    u.tap(220, 126).tap(102, 187).tap(102, 311); want("move 50 mm", G("G91\nG1 Y50 F6000"), G("G91\nG1 Y-50 F6000")); u.shot(n + "move")
    H = "SET_HEATER_TEMPERATURE HEATER=%s TARGET=%d"; u.tap(170, 450).tap(200, 95).tap(231, 137).tap(231, 137).tap(231, 211).tap(171, 211); want("heat", H % ("extruder", 200), H % ("extruder", 205), H % ("heater_bed", 50), H % ("heater_bed", 45))
    u.tap(136, 304).wait(200); want("PETG", H % ("extruder", 240), H % ("heater_bed", 75)); u.shot(n + "heat").tap(136, 363); want("cool", H % ("extruder", 0), H % ("heater_bed", 0))
    u.tap(170, 450).tap(70, 200).tap(70, 317); want("no feeding while cold"); u.tap(52, 155).wait(200); want("PLA, nozzle only", H % ("extruder", 220)); ctl("extruder", "temperature", 219.0); u.wait(300).tap(70, 317).tap(200, 317); u.shot(n + "fil"); want("load and unload", G("M83\nG1 E25 F240\nG1 E25 F240\nG1 E20 F180"), G("M83\nG1 E8 F240\nG1 E-25 F1800\nG1 E-25 F1200\nG1 E-25 F1200"))
    u.tap(170, 450).tap(70, 300).wait(100).shot(n + "level").tap(136, 278).wait(100)
    want("level", "G28\nBED_MESH_CALIBRATE"); u.tap(170, 450).tap(200, 300); want("motors", "M84")
    u.tap(200, 200); [u.tap(x, y).wait(120) for y in (137, 211, 285, 359) for x in (231, 171)]; want("adjust", "M220 S110", "M220 S100", "M106 S26", "M106 S0", "M221 S102", "M221 S100", "SET_GCODE_OFFSET Z_ADJUST=0.02 MOVE=0", "SET_GCODE_OFFSET Z_ADJUST=-0.02 MOVE=0"); u.shot(n + "adj")
    u.tap(238, 22).wait(100).shot(n + "halt").tap(136, 280).wait(600).shot(n + "down"); u.tap(136, 330).wait(600).shot(n + "up"); want("halt and restart send no G-code")
    srv.kill(); srv.wait(); u.wait(700).tap(238, 22).tap(136, 280).wait(200).shot(n + "off"); srv = fake(); seen = 0; u.wait(4500).shot(n + "back")
    u.tap(238, 450).tap(70, 130).wait(100); u.shot(n + "ar"); print("saved", u.conf.read_text().strip()); u.tap(170, 450)
    u.end()
finally: srv.kill()
sheet(u.n, n); print("faults", bad); sys.exit(bad > 0)
