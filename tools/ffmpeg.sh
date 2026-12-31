#!/usr/bin/env bash
# A small FFmpeg that only knows sound: tools/ffmpeg.sh ps5|pc -> .deps/ffmpeg/<which>
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd); which=${1:?ps5 or pc}; out=$root/.deps/ffmpeg/$which; src=$root/.deps/src
[[ -f $out/lib/libavcodec.a ]] && exit 0
mkdir -p "$src" "$out"; f=$src/ffmpeg.tar.gz
[[ -f $f ]] || curl -fsSL -o "$f" https://github.com/FFmpeg/FFmpeg/archive/refs/tags/n7.1.6.tar.gz
echo "49aad8687dbbe198ddedff319716fc6e2bbff34e8ed20b633c6ff174abaabc90  $f" | sha256sum -c --quiet
cross=(); if [[ $which == ps5 ]]; then b=${PS5_PAYLOAD_SDK:?}/bin
    cross=(--enable-cross-compile --target-os=freebsd --arch=x86_64 --cc="$b/prospero-clang" --cxx="$b/prospero-clang++" --ar="$b/prospero-ar" --ranlib="$b/prospero-ranlib" --nm="$b/prospero-nm" --strip="$b/prospero-strip"); fi
work=$(mktemp -d); trap 'rm -r "$work"' EXIT; cd "$work"; tar xf "$f"; cd FFmpeg-*
./configure "${cross[@]}" --prefix="$out" --enable-static --disable-shared --enable-pic --disable-autodetect --disable-everything --disable-programs --disable-doc --disable-debug --disable-avdevice --disable-avfilter \
    --disable-swscale --disable-postproc --disable-network --disable-iconv --disable-x86asm --enable-swresample --enable-demuxer=matroska,mov,mpegts,aac --enable-decoder=opus,aac,aac_latm,vorbis --enable-parser=opus,aac,aac_latm,vorbis \
    --extra-cflags="-O2 -ffunction-sections -fdata-sections" > "$out/log" 2>&1 || { tail -5 "$out/log"; exit 1; }
make -j"$(nproc)" install >> "$out/log" 2>&1 || { grep -n error "$out/log" | head; exit 1; }
ls -l "$out/lib"/*.a
