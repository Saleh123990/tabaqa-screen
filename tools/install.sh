#!/usr/bin/env bash
# HOST=<printer address> tools/install.sh          puts Tabaqa on the printer's screen, now and after every start
# HOST=<printer address> tools/install.sh remove   takes it off and gives the screen back to Creality
# A printer without Moonraker gets that first, fetched by the printer itself (boot/moonraker.sh).
# Adds /usr/data/tabaqa-screen and /etc/init.d/S99tabaqa. No file of Creality's is changed. The Tabaqa app does the same from a phone.
set -e; cd "$(dirname "$0")/.."; KE=${KE:-ssh root@$HOST}; B=out/tabaqa-screen.tar; T=/usr/data/tabaqa-new; s=$(sha256sum < $B | cut -d' ' -f1)
$KE "rm -rf $T; mkdir -p $T && cat > $T/b.tar && [ \$(sha256sum < $T/b.tar | cut -d' ' -f1) = $s ] && tar xf $T/b.tar -C $T" < $B || { echo "copying failed"; exit 1; }
a=$($KE "sh $T/tabaqa/setup.sh ${1:-install} ${2:-ar} </dev/null; rm -rf $T"); echo "$a"
case "$a" in *end=installed|*end=removed) ;; *end=model) echo "This is not an Ender-3 V3 KE. Nothing was changed."; exit 1 ;; *end=busy) echo "The printer is busy: not now."; exit 1 ;; *end=moonraker|*end=silent) echo "Moonraker does not answer on the printer."; exit 1 ;; *end=internet) echo "The printer could not fetch Moonraker from the internet."; exit 1 ;; *end=failed) echo "It did not run, Creality's interface is back. See /tmp/tabaqa-screen.log on the printer."; exit 1 ;; *) exit 1 ;; esac
