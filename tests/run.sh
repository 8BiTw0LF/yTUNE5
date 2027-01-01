#!/usr/bin/env bash
# Everything that can be tried without a console. Needs what build.sh pc needs, ffmpeg and node.
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."; root=$PWD; ./build.sh pc > /dev/null
work=$(mktemp -d); trap 'kill ${tube:-} ${app:-} 2> /dev/null || true; [[ -n ${KEEP:-} ]] && cp "$work/data/log.txt" "$KEEP"; rm -r "$work"' EXIT
gcc -shared -fPIC -nostdlib -fno-plt -Wl,-e,elf_main -Wl,-z,now -Wl,-z,max-page-size=0x4000 tests/helper.c -o "$work/helper.so"; gcc -std=gnu11 -g -Wall -Wno-misleading-indentation -fsanitize=address,undefined -Itests/fake -Icard tests/shellui.c -o "$work/shellui"; "$work/shellui" "$work/helper.so"
g++ -std=c++20 -O2 app/light.cpp tests/light.cpp -o "$work/light"; "$work/light"
g++ -std=c++20 -Wall tests/silence.cpp -o "$work/silence"; "$work/silence"
python3 tests/youtube.py "$work/files" 18800 "$work/youtube.log" 2> "$work/youtube.err" & tube=$!; for _ in $(seq 200); do [[ -f $work/files/apart ]] && break; sleep .3; done; sleep 1
export VEYAMUX_TUBE=http://127.0.0.1:18800 VEYM_DATA=$work/data; build/pc/ytune5 2> "$work/app.err" & app=$!; sleep 1
python3 tests/app.py http://127.0.0.1:8960 "$work/youtube.log" "$work/data"
node tests/card.js
if grep -qE "ERROR: AddressSanitizer|WARNING: ThreadSanitizer|runtime error" "$work/app.err"; then grep -nE -A14 "Sanitizer|runtime error" "$work/app.err" | head -80; exit 1; fi; kill -0 $app
kill $app; wait $app 2> /dev/null || true; app=; python3 tests/late.py "$work/data"
