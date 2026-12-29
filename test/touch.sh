#!/usr/bin/env bash
# after tools/build.py pc
set -e; cd "$(dirname "$0")/.."; F="-std=gnu11 -g -fsanitize=address,undefined -Isrc -Ilvgl -Icjson -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE -w"
gcc $F test/touch.c $(ls build/pc/*.o | grep -vE "src_(hw|main|ui|link)\.c" ) -lm -lpthread -Wl,--gc-sections -o build/touch; build/touch
