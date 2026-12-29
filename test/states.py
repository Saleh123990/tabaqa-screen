import sys, urllib.request, urllib.parse, json; from drive import *
P = 7125
def ctl(k, f, v): urllib.request.urlopen(f"http://127.0.0.1:{P}/ctl?" + urllib.parse.urlencode({"k": k, "f": f, "v": json.dumps(v)})).read()
def log(): return json.loads(urllib.request.urlopen(f"http://127.0.0.1:{P}/ctl").read())
if __name__ == "__main__":
    n0 = len(log()); u = Ui({"arabic": True, "dark": True, "turn": 0}, name="st")
    u.wait(800).tap(170, 450).wait(500).tap(136, 146).wait(900).shot("p1").tap(136, 388).wait(2500).shot("p2").wait(4500).shot("p3")   # vase file, start
    u.tap(200, 385).wait(500).shot("p4").tap(48, 137).tap(108, 432 - 80).wait(300).shot("p5").tap(238, 450)                                # adjust: speed +, height -
    u.tap(136, 328).wait(1500).shot("p6").tap(136, 328).wait(4000).tap(72, 385).wait(300).shot("p7").tap(136, 250).wait(1200).shot("p8")   # pause, resume, cancel
    ctl("print_stats", "state", "complete"); u.wait(400).shot("p9"); ctl("webhooks", "state_message", "MCU 'mcu' shutdown: Timer too close\nThis often indicates the host computer is overloaded."); ctl("webhooks", "state", "shutdown"); u.wait(400).shot("p10").tap(136, 330).wait(800); ctl("webhooks", "state_message", "Printer is ready"); ctl("print_stats", "state", "standby")
    u.end(); print(log()[n0:]); sheet(u.n)
