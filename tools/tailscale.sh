#!/usr/bin/env bash
# HOST=<printer address> tools/tailscale.sh <folder>   puts Tailscale on the printer; the folder holds the official "mipsle" files tailscale and tailscaled
# HOST=<printer address> tools/tailscale.sh remove     takes it off again
# Adds /usr/data/tailscale and /etc/init.d/S99tailscale. Signing in is yours to do: the link is printed at the end.
set -e; cd "$(dirname "$0")/.."; KE=${KE:-ssh root@$HOST}; D=/usr/data/tailscale; T="$D/tailscale --socket=/var/run/tailscaled.sock"
$KE 'curl "http://127.0.0.1:7125/printer/objects/query?print_stats=state"' | grep -qE '"state": ?"(standby|complete|cancelled|error)"' || { echo "The printer is busy or does not answer: not now."; exit 1; }
if [[ $1 == remove ]]; then $KE "$T logout; /etc/init.d/S99tailscale stop; rm -f /etc/init.d/S99tailscale; rm -rf $D"; echo Removed.; exit; fi
sum() { sha256sum < "$1" | cut -d' ' -f1; }
$KE "mkdir -p $D && chmod 700 $D"
for f in tailscaled tailscale; do $KE "sha256sum $D/$f" | grep -q "$(sum "$1/$f")" || { gzip -9 -c "$1/$f" | $KE "gzip -dc > $D/$f.new && chmod 755 $D/$f.new && mv $D/$f.new $D/$f"; $KE "sha256sum $D/$f" | grep -q "$(sum "$1/$f")"; } || { echo "copying $f failed"; exit 1; }; done
$KE "cat > /etc/init.d/S99tailscale.new && chmod 755 /etc/init.d/S99tailscale.new && mv /etc/init.d/S99tailscale.new /etc/init.d/S99tailscale; sync; /etc/init.d/S99tailscale start" < boot/S99tailscale
$KE "for i in 1 2 3 4 5 6 7 8 9 10; do [ -S /var/run/tailscaled.sock ] && break; sleep 2; done; ($T up --hostname=tabaqa-printer --accept-dns=false --timeout=600s </dev/null >/tmp/tailscale-up.log 2>&1 &); for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do grep -q https /tmp/tailscale-up.log && break; sleep 2; done; cat /tmp/tailscale-up.log"
echo "After signing in, for the camera in the Tabaqa app (port 7126), run on the printer: $T serve --bg --tcp 7126 tcp://localhost:8080"
