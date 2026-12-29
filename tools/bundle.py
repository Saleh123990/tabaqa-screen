#!/usr/bin/env python3
"""bundle.py -> out/tabaqa-screen.tar: everything that goes to the printer, for tools/install.sh and for the Tabaqa app."""
import hashlib, io, pathlib, re, tarfile
R = pathlib.Path(__file__).resolve().parent.parent; F = {n: (R / p).read_bytes() for n, p in (("tabaqa-screen", "out/tabaqa-screen"), ("run.sh", "boot/run.sh"), ("setup.sh", "boot/setup.sh"), ("moonraker.sh", "boot/moonraker.sh"), ("S99tabaqa", "boot/S99tabaqa"), ("LICENSE", "LICENSE"), ("THIRD-PARTY.txt", "THIRD-PARTY.txt"))}
F["VERSION"] = (re.search(r'#define VERSION "([^"]+)"', (R / "src/ui.c").read_text())[1] + "\n").encode(); F["SUMS"] = "".join(f"{hashlib.sha256(d).hexdigest()}  {n}\n" for n, d in F.items()).encode()
with tarfile.open(R / "out/tabaqa-screen.tar", "w", format=tarfile.USTAR_FORMAT) as t:
    for n, d in F.items(): i = tarfile.TarInfo("tabaqa/" + n); i.size = len(d); i.mode = 0o755 if n in ("tabaqa-screen", "run.sh", "setup.sh", "moonraker.sh", "S99tabaqa") else 0o644; t.addfile(i, io.BytesIO(d))
print("out/tabaqa-screen.tar", F["VERSION"].decode().strip(), sum(map(len, F.values())) // 1024, "KB")
