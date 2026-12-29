#!/bin/sh
# Keeps Tabaqa on the printer's screen. Creality's interface comes back when Tabaqa asks for it (exit 10), when it fails three times
# in a row, or on "stop". Creality's Monitor has to rest meanwhile: it would start their interface again.
D=${TABAQA_DIR:-/usr/data/tabaqa-screen}; BIN=${STOCK_BIN:-/usr/bin}; LOG=/tmp/tabaqa-screen.log; PID=; bad=0
rest() { for n in Monitor display-server boot_display; do pidof $n >/dev/null && killall $n 2>/dev/null; done; }
stock() { trap - TERM INT; [ -n "$PID" ] && kill "$PID" 2>/dev/null; sleep 1
    export HOME=/root TSLIB_CONFFILE=/etc/ts.conf TSLIB_TSDEVICE=/dev/input/event0 TSLIB_FBDEVICE=/dev/fb0 TSLIB_PLUGINDIR=/usr/lib/ts # as in S99start_app
    cd /; pidof display-server >/dev/null || setsid $BIN/display-server </dev/null >/dev/null 2>&1 &
    sleep 2; pidof Monitor >/dev/null || setsid $BIN/Monitor </dev/null >/dev/null 2>&1 &
    sleep 1; echo "Creality's interface: $1" >> $LOG; exit 0; }
trap 'stock stopped' TERM INT
echo "start" > $LOG; rest; sleep 1; rest
while :; do
    t=$(cut -d. -f1 /proc/uptime); "$D/tabaqa-screen" --conf "$D/conf.json" >> $LOG 2>&1 & PID=$!
    while kill -0 $PID 2>/dev/null; do sleep 2; rest; done
    wait $PID; code=$?; PID=; echo "ended with $code" >> $LOG
    [ $code = 10 ] && stock "asked for"
    [ $(($(cut -d. -f1 /proc/uptime) - t)) -gt 60 ] && bad=0; bad=$((bad + 1)); [ $bad -ge 3 ] && stock "Tabaqa failed three times"
    sleep 1; done
