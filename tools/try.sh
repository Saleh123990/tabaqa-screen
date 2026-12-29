#!/usr/bin/env bash
# try.sh [minutes]: shows Tabaqa on the printer's screen for a while (10 minutes), then Creality's interface comes back by itself.
# try.sh back: brings it back now.
# Nothing is installed: the program goes to the printer's memory (/tmp), and switching the printer off and on undoes everything.
# KE = a command that runs its arguments on the printer as root, by default: ssh root@$HOST
set -e; cd "$(dirname "$0")/.."; KE=${KE:-ssh root@$HOST}; M=${1:-10}
if [[ $M == back ]]; then $KE 'touch /tmp/tabaqa/stop; sleep 4; pidof display-server >/dev/null && echo "Creality interface is running"'; exit; fi
[[ $M =~ ^[0-9]+$ ]] || exit 2
$KE 'curl -s "http://127.0.0.1:7125/printer/objects/query?print_stats=state"' | grep -qE '"state": ?"(standby|complete|cancelled|error)"' || { echo "The printer is busy or does not answer: not now."; exit 1; }
$KE 'pidof tabaqa-screen >/dev/null && { echo "already running"; exit 1; }; rm -rf /tmp/tabaqa; mkdir -p /tmp/tabaqa; cat > /tmp/tabaqa/tabaqa-screen; chmod 755 /tmp/tabaqa/tabaqa-screen' < out/tabaqa-screen
[[ $($KE 'sha256sum /tmp/tabaqa/tabaqa-screen' | cut -d' ' -f1) == $(sha256sum out/tabaqa-screen | cut -d' ' -f1) ]] || { echo "the copy is damaged"; exit 1; }
$KE 'cat > /tmp/tabaqa/run.sh' <<'R'
#!/bin/sh
# runs on the printer, on its own: it brings Creality's interface back whatever happens to the connection
cd /tmp/tabaqa; LEFT=$(($1 * 60 / 2)); PID=
back() { trap - EXIT TERM INT HUP; [ -n "$PID" ] && kill $PID 2>/dev/null; sleep 1
    export HOME=/root TSLIB_CONFFILE=/etc/ts.conf TSLIB_TSDEVICE=/dev/input/event0 TSLIB_FBDEVICE=/dev/fb0 TSLIB_PLUGINDIR=/usr/lib/ts # as /etc/init.d/S99start_app
    cd /; pidof display-server >/dev/null || setsid /usr/bin/display-server </dev/null >/dev/null 2>&1 &
    sleep 2; pidof Monitor >/dev/null || setsid /usr/bin/Monitor </dev/null >/dev/null 2>&1 &
    sleep 1; echo "back" >> /tmp/tabaqa/log; exit 0; }
trap back EXIT TERM INT HUP
killall Monitor; killall display-server; sleep 1; killall -9 display-server 2>/dev/null # Monitor first: it would start the other again
./tabaqa-screen --conf /tmp/tabaqa/conf.json >> log 2>&1 & PID=$!
while [ $LEFT -gt 0 ] && kill -0 $PID 2>/dev/null && [ ! -e stop ]; do sleep 2; LEFT=$((LEFT - 1)); done
R
$KE "chmod 755 /tmp/tabaqa/run.sh; setsid /tmp/tabaqa/run.sh $M </dev/null >/dev/null 2>&1 &"; sleep 4; $KE 'cat /tmp/tabaqa/log; pidof tabaqa-screen >/dev/null && echo "running"; grep VmRSS /proc/$(pidof tabaqa-screen)/status'
