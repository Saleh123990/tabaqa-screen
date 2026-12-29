"""SSH is started with Tabaqa, can be switched off, and stays off. ssh.py [port] [command…]"""
import json, os, pathlib, sys, tempfile; from drive import *
D = pathlib.Path(tempfile.mkdtemp()); (D / "s").write_text(f"#!/bin/sh\necho $1 >> {D}/log\n"); (D / "s").chmod(0o755); os.environ["TABAQA_SSH"] = str(D / "s"); P = int(sys.argv[1]); CMD = sys.argv[2:] or None; bad = 0
def want(n, *l):
    global bad; g = (D / "log").read_text().split() if (D / "log").exists() else []; ok = g == list(l); bad += not ok; print("ok  " if ok else "BAD ", n, g); (D / "log").unlink(missing_ok=True)
def ui(c): return Ui(c, port=P, cmd=CMD, name=f"ssh{P}").wait(600)
c = {"arabic": True, "dark": True, "turn": 0}; u = ui(c); want("started when nothing was chosen", "restart")
u.tap(34, 450).drag(136, 400, 136, 60).drag(136, 400, 136, 60).shot(f"ssh{P}"); u.tap(70, 345).wait(300).shot(f"ssh{P}b"); want("switched off", "stop"); c = json.loads(u.conf.read_text()); u.end()
u = ui(c); want("stays off"); u.end(); sheet([f"ssh{P}", f"ssh{P}b"], f"ssh{P}s"); print("faults", bad); sys.exit(bad > 0)
