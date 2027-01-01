#!/usr/bin/env bash
# The app under Games: tools/app.sh -> build/app/PPSA98960, a folder for /data/homebrew. Called by build.sh ps5, after tools/sdk.sh.
# The start code, the layout, sce_module/libc.prx and the tool that makes a console program of it are ps5-native-app-boilerplate's (GPL-3.0-or-later), at a fixed revision.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd); sdk=$root/.deps/sdk; kit=$root/.deps/app-kit; o=$root/build/app; out=$o/PPSA98960; rev=1b8dc01
if [[ ! -f $kit/runtime/libc.prx || ! -x $kit/build/host/ps5-native-tool ]]; then
    [[ -d $kit/.git ]] || git clone -q --filter=blob:none https://github.com/BlackBearRevived/ps5-native-app-boilerplate "$kit"
    git -C "$kit" checkout -q "$rev"; (cd "$kit" && USE_CCACHE=0 PS5_CLANG=clang-18 bash tools/rebuild-libc.sh) > "$root/.deps/app-kit.log" 2>&1 || { tail -20 "$root/.deps/app-kit.log"; exit 1; }
fi
(cd "$kit/runtime" && sha256sum -c --quiet libc.prx.sha256); mkdir -p "$o" "$out"/{sce_sys,sce_module,fonts}
cxx=("$sdk/bin/prospero-clang++" -std=c++20 -O2 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-stack-protector -fno-plt -fvisibility-nodllstorageclass=default -ffunction-sections -fdata-sections
     -Wall -Wextra -Wno-missing-field-initializers -Wno-misleading-indentation -Wno-missing-braces -Wno-unused-function); objects=()
for s in "$kit/tooling/native/app_crt.cpp" "$root"/app/{draw,light,talk,covers,ui,ps5}.cpp; do t=$o/$(basename "$s" .cpp).o; objects+=("$t"); "${cxx[@]}" -c "$s" -o "$t"; done
ld=$(command -v ld.lld-18 || command -v ld.lld); "$sdk/bin/prospero-clang" -O2 -fPIC -c "$root/app/commondialog.c" -o "$o/commondialog.o"; "$ld" -m elf_x86_64 -shared -soname libSceCommonDialog.sprx -o "$o/libSceCommonDialog.so" "$o/commondialog.o"
# only what a title on the console is given: anything else would be empty there, and end the app at its first call
libs=("$o/libSceCommonDialog.so"); for l in kernel SceLibcInternal SceSystemService SceUserService ScePad SceVideoOut SceSysmodule SceImeDialog; do libs+=("$sdk/target/lib/lib$l.so"); done
"$ld" -m elf_x86_64 -pie -T "$kit/tooling/native/ps5-pie.ld" --eh-frame-hdr -z max-page-size=0x4000 --gc-sections --no-undefined -e _start -o "$o/app-pie.elf" "${objects[@]}" --as-needed "${libs[@]}"
stubs=(); for l in "${libs[@]}"; do stubs+=(--stub "$l"); done; tool=$kit/build/host/ps5-native-tool
"$tool" link --in "$o/app-pie.elf" --out "$o/app.elf" "${stubs[@]}" --module-sdk 0x02000009 --companion-sdk 0x08050001 --file-name eboot.elf > /dev/null
"$tool" self --sign --in "$o/app.elf" --out "$out/eboot.bin" --magic 0x1D3D154F > /dev/null; "$tool" self --inspect --file "$out/eboot.bin" > /dev/null
cp "$kit/runtime/libc.prx" "$out/sce_module/"; cp "$root/app/sce_sys/param.json" "$root"/app/sce_sys/pic{0,1}.dds "$root/web/icon.png" "$out/sce_sys/"; mv "$out/sce_sys/icon.png" "$out/sce_sys/icon0.png"; cp "$root"/vendor/figtree/figtree-{500,600}.ttf "$out/fonts/"
