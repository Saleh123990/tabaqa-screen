#!/usr/bin/env bash
# HOST=<printer address> tools/install.sh          puts Tabaqa on the printer's screen, now and after every start
# HOST=<printer address> tools/install.sh remove   takes it off and gives the screen back to Creality
# Adds /usr/data/tabaqa-screen and /etc/init.d/S99tabaqa. No file of Creality's is changed.
set -e; cd "$(dirname "$0")/.."; KE=${KE:-ssh root@$HOST}; D=/usr/data/tabaqa-screen
$KE 'curl "http://127.0.0.1:7125/printer/objects/query?print_stats=state"' | grep -qE '"state": ?"(standby|complete|cancelled|error)"' || { echo "The printer is busy or does not answer: not now."; exit 1; }
if [[ $1 == remove ]]; then $KE "[ -x /etc/init.d/S99tabaqa ] && /etc/init.d/S99tabaqa stop; sleep 7; rm -f /etc/init.d/S99tabaqa; rm -rf $D; pidof display-server >/dev/null && echo 'Removed. Creality interface is on.' || echo 'Removed. Switch the printer off and on.'"; exit; fi
$KE "pidof tabaqa-screen >/dev/null && [ ! -e /etc/init.d/S99tabaqa ] && exit 1; [ -x /etc/init.d/S99tabaqa ] && { /etc/init.d/S99tabaqa stop; sleep 6; }; mkdir -p $D"
put() { local s; s=$(sha256sum < "$1" | cut -d' ' -f1); $KE "cat > $2.new && [ \$(sha256sum $2.new | cut -d' ' -f1) = $s ] && chmod 755 $2.new && mv $2.new $2" < "$1" || { echo "copying $1 failed"; exit 1; }; }
put out/tabaqa-screen $D/tabaqa-screen; put boot/run.sh $D/run.sh; put THIRD-PARTY.txt $D/THIRD-PARTY.txt; put LICENSE $D/LICENSE; put boot/S99tabaqa /etc/init.d/S99tabaqa # the start file last: a broken copy never starts
$KE "sync; /etc/init.d/S99tabaqa start; sleep 8; pidof tabaqa-screen >/dev/null && echo 'Installed and running.' || { echo 'It does not run:'; cat /tmp/tabaqa-screen.log; }"
