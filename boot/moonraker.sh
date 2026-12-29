#!/bin/sh
# moonraker.sh: puts Moonraker on an Ender-3 V3 KE that has none. setup.sh calls it; it runs on the printer.
# Nothing of it is in Tabaqa: the printer fetches Moonraker (https://github.com/Arksine/moonraker, GPL-3.0) as packed for these
# printers by Creality Helper Script (https://github.com/Guilouz/Creality-Helper-Script, GPL-3.0), at one fixed version, and checks
# the fingerprint of every file. The files end up where Helper Script puts them, so it can update or remove them later.
# Prints "step=<word>[ percent]" while it works; the last line is "end=<word>". On any failure what it added is taken away again.
R=$ROOT; U=$R/usr/data; T=$U/tabaqa-moonraker; P=$U/printer_data; NAP=${NAP:-1}; PORT=${MOON:-7125}
SRC=${SRC:-https://raw.githubusercontent.com/Guilouz/Creality-Helper-Script/b46787a61b3ce2f04ec04d115a73a46c26814057/files}
GIT=${GIT:-https://github.com/Arksine/moonraker.git}; AT=${AT:-1ed102edfb34906115bfeb02712d4c839b93a7a9}
end() { rm -rf $T; sync; echo "end=$1"; exit 0; }
answers() { wget -qO- "http://127.0.0.1:$PORT/server/info" 2>/dev/null | grep -q klippy_state; }
wait_for() { n=0; while [ $n -lt $1 ]; do answers && return 0; sleep $NAP; n=$((n + 1)); done; return 1; }
answers && end ready
if [ -e $U/moonraker ] || [ -e $R/etc/init.d/S56moonraker_service ]; then # there, but silent: start it, never replace it
    echo "step=start"; [ -x $R/etc/init.d/S56moonraker_service ] && $R/etc/init.d/S56moonraker_service restart >/dev/null 2>&1; wait_for 120 && end ready; end silent
fi
# What Klipper itself is doing, as there is no Moonraker to ask. A printer whose Klipper does not run is not printing.
[ -e ${KLIPPY:=$R/tmp/klippy_uds} ] && case $(python3 - $KLIPPY <<'PY'
import json, socket, sys
try:
    s = socket.socket(socket.AF_UNIX); s.settimeout(8); s.connect(sys.argv[1]); s.sendall(json.dumps({"id": 1, "method": "objects/query", "params": {"objects": {"print_stats": ["state"]}}}).encode() + b"\x03"); b = b""
    while b"\x03" not in b:
        d = s.recv(4096)
        if not d: break
        b += d
    print(json.loads(b.split(b"\x03")[0]).get("result", {}).get("status", {}).get("print_stats", {}).get("state", "none"))
except ConnectionRefusedError: print("none")
except Exception: print("unknown")
PY
) in standby|complete|cancelled|error|none) ;; *) end busy ;; esac
[ "$(df -k $U | tail -1 | awk '{print $4}')" -gt 300000 ] || end space
# A printer that was never online thinks it is 2020, and then no secure address works. The phone says what time it is.
[ -n "$NOW" ] && [ $(($(date +%s) + 86400)) -lt $NOW ] && date -s "@$NOW" >/dev/null 2>&1
rm -rf $T; mkdir -p $T || end write; cd $T; echo "step=download 0"
python3 - $SRC $NAP <<'PY' || end internet
import hashlib, sys, time, urllib.request
F = """ca22e35a2773b3159b5023ace15e9abe305f1e5d01a01eef8fa1b6a3f9ce918a 24281134 moonraker/moonraker.tar.gz
586d69ee2b61bf0a6b65e77bcd91bbee28e2b457019a7bcac65898f6f8d7f9f1 278773 moonraker/nginx.tar.gz
3afb03f6bf647b8d9a0ea0c899018f09fcecb737f96d6fb0c69160829512295a 2448 moonraker/moonraker.conf
277c4c132356a94e463117f99729015417614f2d98d8d1c85e71634d525434d7 183 moonraker/moonraker.asvc
30f0736edb6facdea07202436fa337f78aba22d3d1859b511b6e60e48f9e0064 600 services/S50nginx
56134acab1e229f42c1ddf377fe07ccdda4f65507d70a6c533bf085e5cdec828 1122 services/S56moonraker_service
03ad09c21c3298b4902741d0003cdf4ef005af36ef7d2bbe52e72c257895c70b 3720 fixes/supervisorctl
ed49e312aa6fa6a783a4b72f7005b662594c1e5b9bbb644294b8bcb4eaa7c241 17 fixes/sudo
e854d849d53870c00bc9fca55be1a904b3aef50425fd08e0fec6154210e87466 109 fixes/systemctl"""
F = [l.split() for l in F.splitlines()]; total = sum(int(f[1]) for f in F); before = 0; told = 0
for want, size, name in F:
    size = int(size); path = name.split("/")[1]; fails = 0; have = 0; h = hashlib.sha256(); out = open(path, "wb")
    while have < size:
        try:
            q = urllib.request.Request(sys.argv[1] + "/" + name, headers={"Range": "bytes=%d-" % have} if have else {})
            with urllib.request.urlopen(q, timeout=20) as r:
                if have and r.status != 206: have = 0; h = hashlib.sha256(); out.seek(0); out.truncate()
                while have < size:
                    d = r.read(min(65536, size - have))
                    if not d: raise OSError("cut off")
                    out.write(d); h.update(d); have += len(d); fails = 0; p = (before + have) * 100 // total
                    if p > told: told = p; print("step=download %d" % p, flush=True)
        except Exception as e: # a weak Wi-Fi: go on from where it broke
            fails += 1; print("note=%s %s" % (path, type(e).__name__), flush=True)
            if fails > 6: sys.exit(1)
            time.sleep(2 * fails * float(sys.argv[2]))
    out.close(); before += size
    if h.hexdigest() != want: print("note=%s is not the expected file" % path, flush=True); sys.exit(1)
PY
echo "step=unpack"; mkdir x; tar xzf moonraker.tar.gz -C x && tar xzf nginx.tar.gz -C x || end write
rm -f moonraker.tar.gz nginx.tar.gz
echo "step=update"; cd x/moonraker/moonraker || end write; ok=; for n in 1 2 3; do git fetch -q $GIT +refs/heads/master:refs/remotes/origin/master >/dev/null 2>&1 && ok=1 && break; sleep $NAP; sleep $NAP; done; [ -n "$ok" ] || end internet
git checkout -q -f -B master $AT >/dev/null 2>&1 && [ "$(git rev-parse HEAD)" = $AT ] || end internet # the version Tabaqa was tried with
git branch -q --set-upstream-to=origin/master master >/dev/null 2>&1; cd $T
[ -d $U/helper-script ] || sed -i '/^\[update_manager Creality-Helper-Script\]/,/^managed_services: klipper/d' moonraker.conf
echo "step=place"; B=$R/usr/bin; I=$R/etc/init.d; C=$P/config/moonraker.conf; new=
put() { [ -e $2 ] || { cp $1 $2 && chmod $3 $2 && new="$new $2"; }; } # only what is not there yet
undo() { [ -x $I/S56moonraker_service ] && $I/S56moonraker_service stop >/dev/null 2>&1; [ -x $I/S50nginx ] && $I/S50nginx stop >/dev/null 2>&1; sleep $NAP; rm -rf $new; [ -e $C.before-tabaqa ] && mv $C.before-tabaqa $C; end "$1"; }
mkdir -p $P/config; [ -e $C ] && mv $C $C.before-tabaqa
mv x/moonraker $U/moonraker && new=$U/moonraker || undo write; [ -e $U/nginx ] || { mv x/nginx $U/nginx && new="$new $U/nginx" || undo write; }
put moonraker.conf $C 644 && put moonraker.asvc $P/moonraker.asvc 644 && put supervisorctl $B/supervisorctl 755 && put sudo $B/sudo 755 && put systemctl $B/systemctl 755 || undo write
sync; put S50nginx $I/S50nginx 755 && put S56moonraker_service $I/S56moonraker_service 755 || undo write; sync # the start files last
echo "step=start"; $I/S50nginx start >/dev/null 2>&1; $I/S56moonraker_service start >/dev/null 2>&1; wait_for 180 || undo silent
end ready
