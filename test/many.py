"""Many files, long and Arabic names, scrolling, and all the ways to turn the screen."""
import sys, subprocess, pathlib, time, urllib.request; from drive import *
FAKE = pathlib.Path.home() / "Projects/printer-app"; srv = subprocess.Popen([FAKE / "engine/venv/bin/python", "-c", f"""import sys; sys.argv=['x','7142']; s=open('{FAKE}/tools/fake_printer.py').read().replace('async def send', 'for i in range(40): add(["a_very_long_name_of_a_model_that_does_not_fit_0.2mm_PLA_%d.gcode", "مزهرية زرقاء %d.gcode", "part-%d.gcode"][i % 3] % i, b"; estimated printing time (normal mode) = 25m 0s")\\nasync def send', 1); exec(compile(s, 'fake', 'exec'))"""], stderr=subprocess.DEVNULL); time.sleep(1.5); a = []
try:
    u = Ui({"arabic": True, "dark": False, "turn": 0}, port=7142, name="m0"); u.wait(900).tap(170, 450).wait(800).shot("m1").drag(136, 380, 136, 100).drag(136, 380, 136, 100).shot("m2").tap(136, 200).wait(600).shot("m3").end(); a += u.n
    for turn, bits in ((1, 32), (3, 16), (1, 16)): u = Ui({"arabic": True, "dark": True, "turn": turn}, w=480, h=272, bits=bits, port=7142, name=f"r{turn}{bits}"); u.wait(900).tap(170, 450).wait(700).shot(f"r{turn}{bits}").end(); Image.open(O / f"r{turn}{bits}.png").rotate(90 if turn == 1 else -90, expand=True).save(O / f"R{turn}{bits}.png"); a.append(f"R{turn}{bits}")
finally: srv.kill()
sheet(a, "m", 6)
