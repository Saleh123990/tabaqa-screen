#!/bin/sh
# Runs on the printer, next to the files it installs. Used by the Tabaqa app and by tools/install.sh.
#   setup.sh check          what this printer is, one "name=value" a line
#   setup.sh install ar|en  puts Tabaqa on the screen, now and after every start (the language counts only the first time).
#                           A printer without Moonraker gets that first, from its own makers: see moonraker.sh
#   setup.sh moonraker      only that: Moonraker, and Creality's screen stays
#   setup.sh remove         takes it off and gives the screen back to Creality
# The last line is always "end=<word>". No file of Creality's is changed.
R=$ROOT; D=$R/usr/data/tabaqa-screen; I=$R/etc/init.d/S99tabaqa; H=$(cd "$(dirname "$0")" && pwd); NAP=${NAP:-1}
end() { echo "end=$1"; exit 0; }
state() { curl "http://127.0.0.1:${MOON:-7125}/printer/objects/query?print_stats=state" 2>/dev/null | grep -oE '"state": ?"[a-z]+"' | head -1 | sed 's/.*"\([a-z]*\)"$/\1/'; }
running() { pidof tabaqa-screen >/dev/null; }
model=$(sh $R/usr/bin/get_sn_mac.sh model 2>/dev/null | head -1); wide=$(cut -d, -f1 $R/sys/class/graphics/fb0/virtual_size 2>/dev/null); st=$(state)
known() { [ "$model" = F005 ] && [ "$wide" = 480 ] && [ -x $R/usr/bin/display-server ] && [ -f $R/etc/pointercal ]; }
echo "model=$model"; echo "firmware=$(sed -n 's/^ota_version=//p' $R/etc/ota_info 2>/dev/null)"; echo "state=$st"; echo "offers=$(cat $H/VERSION 2>/dev/null)"
if [ -e $I ]; then echo "installed=$(cat $D/VERSION 2>/dev/null || echo older)"; else echo "installed="; fi
known || end model
case $1 in check) [ -n "$st" ] || end moonraker; end ok ;; esac
if [ -z "$st" ] && { [ "$1" = install ] || [ "$1" = moonraker ]; }; then
    (cd $H && sha256sum -c SUMS >/dev/null 2>&1) || end damaged
    sh $H/moonraker.sh > $H/moonraker.log 2>&1 & while sleep $NAP; do grep '^step=' $H/moonraker.log | tail -1; grep -q '^end=' $H/moonraker.log && break; kill -0 $! 2>/dev/null || break; done
    grep '^note=' $H/moonraker.log | tail -1; w=$(sed -n 's/^end=//p' $H/moonraker.log | tail -1); [ "$w" = ready ] || end "${w:-write}"
    n=0; while st=$(state); [ -z "$st" ] && [ $n -lt 60 ]; do sleep $NAP; n=$((n + 1)); done
fi
[ "$1" = moonraker ] && end ready
case $st in standby|complete|cancelled|error) ;; "") end moonraker ;; *) end busy ;; esac
halt() { [ -x $I ] && $I stop; n=0; while [ $n -lt 10 ] && running; do sleep $NAP; n=$((n + 1)); done; sleep $NAP; sleep $NAP; }
case $1 in
remove) [ -e $I ] || end absent; halt; rm -f $I; rm -rf $D; sync; end removed ;;
install)
    echo "step=tabaqa"; [ "$(df -k $R/usr/data | tail -1 | awk '{print $4}')" -gt 20000 ] || end space
    (cd $H && sha256sum -c SUMS >/dev/null 2>&1) || end damaged
    [ -e $I ] && halt; mkdir -p $D
    for f in tabaqa-screen run.sh setup.sh VERSION LICENSE THIRD-PARTY.txt; do cp $H/$f $D/$f.new && mv $D/$f.new $D/$f || end write; done; chmod 755 $D/tabaqa-screen $D/run.sh $D/setup.sh
    [ -e $D/conf.json ] || { [ "$2" = en ] && echo '{"arabic": false}' || echo '{"arabic": true}'; } > $D/conf.json
    sync; cp $H/S99tabaqa $I.new && chmod 755 $I.new && mv $I.new $I || end write # the start file last: a broken copy never starts
    sync; $I start; n=0; while [ $n -lt 8 ]; do sleep $NAP; n=$((n + 1)); done
    running && end installed
    $I stop; rm -f $I; sync; end failed ;; # Creality's interface is back
esac
end what
