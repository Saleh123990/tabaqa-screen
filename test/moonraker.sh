#!/usr/bin/env bash
# boot/moonraker.sh against a pretend new printer in a folder, with the real files served from this computer. Needs tools/bundle.py first.
# The real files are fetched once into $CACHE.
cd "$(dirname "$0")/.."; CACHE=${CACHE:-$HOME/.cache/tabaqa-moonraker}; U=https://raw.githubusercontent.com/Guilouz/Creality-Helper-Script/b46787a61b3ce2f04ec04d115a73a46c26814057/files
for f in $(grep -oE '[a-z]+/[A-Za-z0-9_.]+(""")?$' boot/moonraker.sh | tr -d '"' | grep -E '^(moonraker|services|fixes)/'); do [ -s $CACHE/files/$f ] || { mkdir -p $CACHE/files/${f%/*}; curl -sSfL -o $CACHE/files/$f $U/$f; }; done; [ -d $CACHE/git ] || git clone -q --bare https://github.com/Arksine/moonraker.git $CACHE/git
T=$(mktemp -d); bad=0; export ROOT=$T/p NAP=0.05 MOON=$((20000 + RANDOM % 9000)) W=$T GIT=$CACHE/git; HTTP=$((30000 + RANDOM % 9000)); trap 'kill $S $K 2>/dev/null; rm -rf $T' EXIT
cat > $T/serve.py <<'PY'
import http.server, os, sys, time
class H(http.server.SimpleHTTPRequestHandler): # knows Range, and breaks off now and then
    def log_message(self, *a): pass
    def do_GET(self):
        f = sys.argv[2] + self.path
        if os.path.exists(sys.argv[3] + "/offline") or not os.path.isfile(f): return self.send_error(404)
        d = open(f, "rb").read(); r = self.headers.get("Range"); a = int(r[6:].split("-")[0]) if r else 0
        if os.path.exists(sys.argv[3] + "/other"): d = d[:-1] + bytes([d[-1] ^ 1])
        time.sleep(.3 if r else 0); self.send_response(206 if r else 200); self.send_header("Content-Length", str(len(d) - a)); self.end_headers()
        self.wfile.write(d[a:a + 9000000]) # the big file needs three goes
http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[1])), H).serve_forever()
PY
cat > $T/klippy.py <<'PY'
import json, os, socket, sys
s = socket.socket(socket.AF_UNIX); s.bind(sys.argv[1]); s.listen()
while 1:
    c, _ = s.accept(); c.recv(4096); st = open(sys.argv[2]).read().strip()
    c.sendall(json.dumps({"id": 1, "result": {"status": {"print_stats": {"state": st}}}} if st != "shut" else {"id": 1, "error": {"message": "not ready"}}).encode() + b"\x03"); c.close()
PY
python3 $T/serve.py $HTTP $CACHE/files $T & S=$!; export SRC=http://127.0.0.1:$HTTP; echo standby > $T/klipper; python3 $T/klippy.py $T/uds $T/klipper & K=$!; export KLIPPY=$T/uds; mkdir $T/bin
printf '#!/bin/sh\n[ -e $W/up ]\n' > $T/bin/pidof; printf '#!/bin/sh\n[ -e $W/moon ] && echo "{\\"klippy_state\\": 1}"\n' > $T/bin/wget; printf '#!/bin/sh\n[ -e $W/moon ] && printf "{\\"state\\": \\"standby\\"}"\n' > $T/bin/curl; printf '#!/bin/sh\ncase "$*" in *moonraker*) case $1 in -S) [ -e $W/dead ] || touch $W/moon ;; -K) rm -f $W/moon ;; esac ;; esac\n' > $T/bin/start-stop-daemon; chmod +x $T/bin/*; export PATH=$T/bin:$PATH
new() { rm -rf $T/p $T/b $T/up $T/moon $T/dead $T/offline $T/other; echo standby > $T/klipper; mkdir -p $T/p/{usr/bin,usr/data/printer_data/config,etc/init.d,sys/class/graphics/fb0} $T/b; echo "echo F005" > $T/p/usr/bin/get_sn_mac.sh; echo 480,544 > $T/p/sys/class/graphics/fb0/virtual_size; echo x > $T/p/etc/pointercal; echo ota_version=1.1.0.17 > $T/p/etc/ota_info; printf '#!/bin/sh\n' > $T/p/usr/bin/display-server; chmod +x $T/p/usr/bin/display-server; tar xf out/tabaqa-screen.tar -C $T/b
    printf '#!/bin/sh\ncase $1 in start) touch %s/up ;; stop) rm -f %s/up ;; esac\n' $T $T > $T/b/tabaqa/S99tabaqa; (cd $T/b/tabaqa; sha256sum $(cut -d' ' -f3 SUMS) > S; mv S SUMS); (cd $T/p; find . | sort) > $T/before; }
run() { sh $T/b/tabaqa/setup.sh "$@" > $T/log 2>&1; tail -1 $T/log; }; is() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "BAD  $1: $2"; tail -5 $T/log; bad=$((bad + 1)); fi; }; also() { if eval "$2"; then echo "ok   $1"; else echo "BAD  $1"; bad=$((bad + 1)); fi; }; same() { (cd $T/p; find . | sort) | cmp -s - $T/before; }
D=$T/p/usr/data; new; is "check, new printer" "$(run check)" end=moonraker; also "check changes nothing" same
is "one install does both" "$(run install ar)" end=installed; also "steps are told" "grep -q 'step=download [1-9]' $T/log && grep -q step=tabaqa $T/log"; also "the tried version, on master" "[ \$(git -C $D/moonraker/moonraker rev-parse HEAD) = 1ed102edfb34906115bfeb02712d4c839b93a7a9 ] && [ \$(git -C $D/moonraker/moonraker branch --show-current) = master ]"
also "everything in its place" "[ -x $T/p/etc/init.d/S56moonraker_service ] && [ -x $T/p/etc/init.d/S50nginx ] && [ -x $D/nginx/sbin/nginx ] && [ -x $T/p/usr/bin/supervisorctl ] && [ -e $D/printer_data/moonraker.asvc ] && [ ! -e $D/tabaqa-moonraker ]"; also "no Helper Script, no section for it" "! grep -q 'update_manager Creality' $D/printer_data/config/moonraker.conf && grep -q '^\[update_manager\]' $D/printer_data/config/moonraker.conf && grep -q klippy_uds $D/printer_data/config/moonraker.conf"
new; is "only Moonraker" "$(run moonraker)" end=ready; also "no Tabaqa on the screen" "[ ! -e $T/up ] && [ ! -e $D/tabaqa-screen ]"; is "again: nothing to do" "$(run moonraker)" end=ready
rm -f $T/moon $T/up; m=$(stat -c %i $D/moonraker); is "there but stopped: it is started" "$(run install ar)" end=installed; also "and not replaced" "[ $m = \$(stat -c %i $D/moonraker) ]"
rm -f $T/moon; touch $T/dead; is "there but broken: told, not touched" "$(run install ar)" end=silent; also "still there" "[ -d $D/moonraker/moonraker ]"
new; echo printing > $T/klipper; is "refuses while Klipper prints" "$(run install ar)" end=busy; also "changes nothing" same; echo paused > $T/klipper; is "refuses while paused" "$(run install ar)" end=busy
new; touch $T/other; is "a file that is not the expected one" "$(run install ar)" end=internet; also "changes nothing" same
new; touch $T/dead; echo mine > $D/printer_data/config/moonraker.conf; (cd $T/p; find . | sort) > $T/before; is "Moonraker does not come up" "$(run install ar)" end=silent; also "all taken away again" same; also "a settings file that was there is back" "grep -q mine $D/printer_data/config/moonraker.conf"
new; echo shut > $T/klipper; is "Klipper not ready is not printing" "$(run install ar)" end=installed
new; touch $T/offline; is "no internet" "$(run install ar)" end=internet; also "changes nothing" same
echo "faults $bad"; exit $((bad > 0))
