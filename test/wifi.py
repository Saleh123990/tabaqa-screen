"""The Wi-Fi pages against a pretend wpa_supplicant: right and wrong passwords, odd names, forgetting. wifi.py [port] [command…]"""
import json, os, pathlib, socket, subprocess, sys, tempfile, threading, time; from drive import *
FAKE = pathlib.Path.home() / "Projects/printer-app"; P = int(sys.argv[1]) if len(sys.argv) > 1 else 7161; CMD = sys.argv[2:] or None; D = pathlib.Path(tempfile.mkdtemp())
def esc(b): return "".join(f"\\{chr(c)}" if c in b'"\\' else chr(c) if 32 <= c < 127 else f"\\x{c:02x}" for c in b)
class Wpa:
    AIR = [("Home One", -48, "[WPA2-PSK-CCMP][ESS]", "secret-home"), ("Home One", -70, "[WPA2-PSK-CCMP][ESS]", "secret-home"), ("Work", -61, "[WPA-PSK-CCMP][ESS]", "work-pass"), ('بيت صقر', -55, "[WPA2-PSK-CCMP][ESS]", 'a"B#1 {x}z'), ('He said "hi" \\ bye, a long name', -80, "[WPA2-PSK-CCMP][ESS]", "x" * 8), ("Cafe", -66, "[ESS]", None), ("Office", -72, "[WPA2-EAP-CCMP][ESS]", None), ("", -40, "[WPA2-PSK-CCMP][ESS]", "hidden00")]
    def __init__(s):
        s.nets = {0: dict(ssid=b"Home One", psk="secret-home", priority=1, on=True, bad=False), 1: dict(ssid=b"Work", psk="work-pass", priority=2, on=True, bad=False)}; s.cur, s.up, s.log, s.saved = 0, 0, [], None
        s.s = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM); s.s.bind(str(D / "wpa")); threading.Thread(target=s.run, daemon=True).start()
    def run(s):
        while True: d, a = s.s.recvfrom(4096); r = s.do(d.decode()); s.s.sendto(r.encode("latin1"), a)
    def join(s, i):
        n = s.nets[i]; air = [x for x in s.AIR if x[0].encode() == n["ssid"]]; s.cur = None
        if air and n["on"] and (air[0][3] is None and n.get("open") or air[0][3] and n.get("psk") == air[0][3]): s.cur, s.up = i, time.time() + 1.5
        else: n["bad"] = True
    def do(s, c):
        w = c.split(" ", 3); s.log.append(c)
        if c == "SCAN_RESULTS": return "bssid / frequency / signal level / flags / ssid\n" + "".join(f"02:00:00:00:00:{i:02x}\t2412\t{d}\t{f}\t{esc(n.encode())}\n" for i, (n, d, f, _) in enumerate(s.AIR))
        if c == "LIST_NETWORKS": return "network id / ssid / bssid / flags\n" + "".join(f"{i}\t{esc(n['ssid'])}\tany\t{'[CURRENT]' if i == s.cur and time.time() > s.up else '[DISABLED]' if not n['on'] else '[TEMP-DISABLED]' if n['bad'] else ''}\n" for i, n in s.nets.items())
        if c == "STATUS": return f"bssid=02:00:00:00:00:00\nid={s.cur}\nssid=x\nwpa_state=COMPLETED\n" if s.cur is not None and time.time() > s.up else "wpa_state=SCANNING\n"
        if w[0] == "GET_NETWORK": return str(s.nets[int(w[1])]["priority"])
        if c == "ADD_NETWORK": i = max(s.nets, default=-1) + 1; s.nets[i] = dict(ssid=b"", priority=0, on=False, bad=False); return f"{i}\n"
        if w[0] == "SET_NETWORK":
            n = s.nets[int(w[1])]; k, v = w[2], w[3]
            if k == "ssid": n["ssid"] = bytes.fromhex(v)
            elif k == "psk": n["psk"] = v[1:-1]
            elif k == "key_mgmt": n["open"] = v == "NONE"
            else: n[k] = int(v)
            return "OK\n"
        if w[0] == "SELECT_NETWORK": i = int(w[1]); [n.update(on=k == i, bad=False) for k, n in s.nets.items()]; s.join(i); return "OK\n"
        if c == "ENABLE_NETWORK all": [n.update(on=True) for n in s.nets.values()]; return "OK\n"
        if w[0] == "REMOVE_NETWORK": s.nets.pop(int(w[1])); s.cur = None if s.cur == int(w[1]) else s.cur; return "OK\n"
        if c == "SAVE_CONFIG": s.saved = {k: dict(v) for k, v in s.nets.items()}; return "OK\n"
        return "OK\n"
def tail(up):
    s = socket.socket(socket.AF_UNIX); s.bind(str(D / "ts")); s.listen()
    while True: c, _ = s.accept(); c.recv(4096); b = json.dumps({"BackendState": "Running", "TailscaleIPs": ["100.64.0.7", "fd7a::7"]}).encode(); c.sendall(b"HTTP/1.0 200 OK\r\nContent-Type: application/json\r\n\r\n" + b); c.close()
bad = 0
def want(name, ok, more=""): global bad; bad += not ok; print("ok  " if ok else "BAD ", name, "" if ok else more)
w = Wpa(); threading.Thread(target=tail, args=(0,), daemon=True).start(); os.environ.update(TABAQA_WPA=str(D / "wpa"), TABAQA_TAILSCALE=str(D / "ts"))
srv = subprocess.Popen([FAKE / "engine/venv/bin/python", FAKE / "tools/fake_printer.py", str(P)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); time.sleep(1.5); n = f"w{P}"; AR = "ar" in os.environ.get("LOOK", "")
KEYS = {"low": ["1234567890", "qwertyuiop", "asdfghjkl"], "up": ["1234567890", "QWERTYUIOP", "ASDFGHJKL"], "signs": ["1234567890", "@#$_&-+()/", "*\"':;!?=%,"]}; LAST = {"low": ("zxcvbnm", 3), "up": ("ZXCVBNM", 3), "signs": ("~`|^\\<>.", 0)}
TOP = 168
def row(r): return int(TOP + 26 + r * 52)
def key(u, ch, mode):
    m = next(k for k in KEYS if ch in "".join(KEYS[k]) + LAST[k][0]) if ch != "OK" and ch not in "-. {}[]" else mode
    if ch in "[]{}": m = "signs"
    if m != mode: # switch: ABC/abc sits left of the last letters, 1#/abc at the bottom left
        if "signs" in (m, mode): u.tap(16, row(4)); mode = "low" if mode == "signs" else "signs"
        if m != mode: u.tap(18, row(3))
        mode = m
    for r, k in enumerate(KEYS[mode]):
        if ch in k: u.tap(int(2 + 268 / len(k) * (k.index(ch) + .5)), row(r)); return mode
    if ch in LAST[mode][0]:
        k, lead = LAST[mode]; tot = lead + 2 * len(k) + (3 if lead else 4); u.tap(int(2 + 268 / tot * (lead + 2 * k.index(ch) + 1)), row(3)); return mode
    w_ = {"low": [("1#", 3), ("-", 2), (" ", 8), (".", 2), ("OK", 5)], "signs": [("abc", 3), ("[", 2), ("]", 2), (" ", 4), ("{", 2), ("}", 2), ("OK", 5)]}["signs" if mode == "signs" else "low"]; tot = sum(x[1] for x in w_); at = 0
    for t, z in w_:
        if t == ch: u.tap(int(2 + 268 / tot * (at + z / 2)), row(4)); return mode
        at += z
def write(u, t):
    m = "low"
    for c in t: m = key(u, c, m)
    return m
try:
    u = Ui({"arabic": AR, "dark": not AR, "turn": 0}, port=P, cmd=CMD, name=n); u.wait(1200).tap(34 if AR else 238, 450).wait(200).shot(n + "set").tap(136, 80).wait(600).shot(n + "list")
    L = ["Home One", "Work", "بيت صقر"]
    u.tap(136, 129).wait(200).shot(n + "now").tap(238 if AR else 34, 76)
    u.tap(136, 261).wait(200).shot(n + "pass"); m = write(u, "wrong-1"); u.shot(n + "short"); key(u, "OK", m); want("7 letters are refused", not any(l.startswith("ADD") for l in w.log)); m = key(u, "2", m); key(u, "OK", m); u.wait(300).shot(n + "joining").wait(2500).shot(n + "wrong")
    want("a wrong password leaves nothing behind", len(w.nets) == 2 and all(x["on"] for x in w.nets.values()) and w.saved is None, w.nets); u.wait(2000); want("back on the old network", w.cur == 0, w.cur)
    u.wait(1500).tap(136, 261).wait(200); m = write(u, 'a"B#1 {x}z'); u.shot(n + "typed"); key(u, "OK", m); u.wait(4500).shot(n + "joined")
    new = [x for x in (w.saved or {}).values() if x["ssid"] == "بيت صقر".encode()]; want("a new network is joined and saved", len(new) == 1 and new[0]["psk"] == 'a"B#1 {x}z' and new[0]["priority"] == 3 and all(x["on"] for x in w.saved.values()), (w.saved, w.log[-8:]))
    u.wait(3500).shot(n + "after").tap(136, 195).wait(200).tap(136, 183).wait(4500); want("a saved network, no password asked", w.saved[w.cur]["ssid"] == b"Home One" and w.saved[w.cur]["priority"] == 4 if w.cur is not None else False, (w.cur, w.saved))
    u.wait(3500).shot(n + "l3").tap(136, 195).wait(200).shot(n + "saved").tap(136, 245).wait(200).shot(n + "forget").tap(136, 280).wait(800); want("forgotten", len(w.saved) == 2, w.saved); u.wait(3500).drag(136, 380, 136, 100).shot(n + "l4")
    want("passwords stay out of the log", "secret" not in open(u.err.name).read()); u.end()
finally: srv.kill()
sheet(u.n, n, 8); print("faults", bad); sys.exit(bad > 0)
