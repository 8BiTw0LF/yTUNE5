#!/usr/bin/env bash
# build.sh ps5 -> ytune5.elf, for the console's ELF loader. build.sh pc -> build/pc/ytune5, the same program for tests.
# Needs clang, lld and llvm 18, make, meson-free; what else it needs it fetches into .deps.
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"; root=$PWD; which=${1:-ps5}; o=$root/build/$which; mkdir -p "$o"
[[ $which == ps5 ]] && { tools/sdk.sh; export PS5_PAYLOAD_SDK=$root/.deps/sdk; }
vendor/veyamux/installer/net.sh "$which" > /dev/null; tools/ffmpeg.sh "$which" > /dev/null; n=$root/vendor/veyamux/.deps/net/$which; f=$root/.deps/ffmpeg/$which
if [[ $which == ps5 ]]; then tools/app.sh; app=build/app/PPSA98960; else app=$o/app; mkdir -p "$app/sce_sys"; cp app/sce_sys/param.json "$app/sce_sys/"; echo "stands in for the program" > "$app/eboot.bin"; fi
python3 tools/embed.py "$o"; python3 tools/embed.py "$o" app "$app"
inc=(-I"$n/include" -I"$f/include" -DCURL_STATICLIB -Wall -Wno-deprecated-declarations); pids=(); objects=()
bg() { "$@" & pids+=($!); }; wait_all() { local p; for p in "${pids[@]}"; do wait "$p"; done; pids=(); }
v=vendor/veyamux/app; sources=(src/{words,music,decode,player,web,console,game,api,main}.cpp $v/tube/{tube,read,sabr}.cpp $v/media/{net,hls}.cpp "$o"/{page,icon,words,files}.gen.cpp)
if [[ $which == ps5 ]]; then
    b=$PS5_PAYLOAD_SDK/bin; cxx=("$b/prospero-clang++" -std=c++20 -O2 -ffunction-sections -fdata-sections); cc=("$b/prospero-clang" -O2 -ffunction-sections -fdata-sections)
    # 1. what runs inside SceShellUI for the card: a piece of code that stands alone
    "${cc[@]}" -fPIE -fvisibility=hidden -fdirect-access-external-data -fno-stack-protector -fno-asynchronous-unwind-tables -fno-exceptions -ffreestanding -fno-builtin -fno-function-sections -mno-red-zone -Wall -Wextra -Werror -c card/cave.c -o "$o/cave.o"
    if readelf -rW "$o/cave.o" | grep -E 'GOTPCREL|PLT32|R_X86_64_(32|32S|64)\b'; then echo "cave.c refers to something outside itself"; exit 1; fi
    ld=$(command -v ld.lld-18 || command -v ld.lld); "$ld" -T card/cave.ld -nostdlib "$o/cave.o" -o "$o/cave.elf"; "$b/prospero-objcopy" -O binary "$o/cave.elf" "$o/cave.bin"; python3 tools/embed.py "$o" cave
    # 2. the helper that plays the sound there
    build=-DWORKER_BUILD=0x$(cat shell/{worker.cpp,protocol.hpp,places.hpp} | sha256sum | cut -c1-16)ULL; sh=(-std=c++20 -Os -fPIC -fno-exceptions -fno-rtti -fno-threadsafe-statics -Ivendor/shellui-loader -Ishell "$build" -Wall)
    "$b/prospero-clang++" "${sh[@]}" -O2 -Wframe-larger-than=16384 -shared -Wl,-e,elf_main -Wl,-Bsymbolic -Wl,--hash-style=sysv shell/worker.cpp -lkernel_sys -lSceLibcInternal -o "$o/worker.elf"; python3 tools/embed.py "$o" worker
    for s in shell/host.cpp vendor/shellui-loader/{stable_shellui_injector,remote_call}.cpp; do t=$o/$(basename "$s" .cpp).o; objects+=("$t"); bg "$b/prospero-clang++" "${sh[@]}" -c "$s" -o "$t"; done
    for s in vendor/shellui-loader/{pt,stable_elfldr_bridge}.c; do t=$o/$(basename "$s" .c).o; objects+=("$t"); bg "$b/prospero-clang" -O2 -fPIC -Wno-sign-compare -Ivendor/shellui-loader -c "$s" -o "$t"; done
    bg "${cc[@]}" -Wall -Wextra -Werror -I"$o" -c card/hook.c -o "$o/hook.o"; bg "${cc[@]}" -c "$o/worker_blob.c" -o "$o/worker_blob.o"; bg "${cc[@]}" -c vendor/veyamux/installer/dns_packet.c -o "$o/dns.o"; objects+=("$o"/{hook,worker_blob,dns}.o); sources+=(src/out_ps5.cpp); inc+=("$build")
else cxx=(g++ -std=c++20 -O1 -g -DPS5_HOST_REFERENCE ${SANITIZE:+-fsanitize=$SANITIZE}); cc=(gcc -O1); fi
for s in "${sources[@]}"; do t=$o/$(basename "$s" .cpp).o; objects+=("$t"); bg "${cxx[@]}" "${inc[@]}" -c "$s" -o "$t"; done
bg "${cc[@]}" -c "$o/files.gen.S" -o "$o/files.o"; objects+=("$o/files.o")
bg "${cc[@]}" -c vendor/qrcodegen/qrcodegen.c -o "$o/qrcodegen.o"; bg "${cc[@]}" -c "$o/ca.gen.c" -o "$o/ca.o"; objects+=("$o"/{qrcodegen,ca}.o); wait_all
libs=(-L"$f/lib" -L"$n/lib" -lavformat -lavcodec -lswresample -lavutil -lcurl -lmbedtls -lmbedx509 -lmbedcrypto)
if [[ $which == ps5 ]]; then
    "${cxx[@]}" "${objects[@]}" "${libs[@]}" -lkernel_sys -lSceNet -lSceNetCtl -lSceSystemService -lSceUserService -lSceAppInstUtil -Wl,--gc-sections -o "$o/ytune5.elf"
    "$b/prospero-strip" --strip-all "$o/ytune5.elf"; cp "$o/ytune5.elf" ytune5.elf; ls -l ytune5.elf
else "${cxx[@]}" "${objects[@]}" "${libs[@]}" -lpthread -lm -o "$o/ytune5"; ls -l "$o/ytune5"; fi
