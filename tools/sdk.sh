#!/usr/bin/env bash
# The PS5 payload SDK: tools/sdk.sh -> .deps/sdk. The revision VeyAmux for PS5 uses too: it knows firmware 14.42, which release v0.50 does not.
# Its C++ library is the release's, as building that takes long and nothing in it has changed.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd); rev=dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0; out=$root/.deps/sdk; src=$root/.deps/src
[[ -f $out/.revision && $(<"$out/.revision") == "$rev" ]] && exit 0
mkdir -p "$src"; export LLVM_CONFIG=${LLVM_CONFIG:-$(command -v llvm-config-18 || command -v llvm-config)}
[[ -d $src/sdk ]] || git clone -q https://github.com/ps5-payload-dev/sdk.git "$src/sdk"
git -C "$src/sdk" checkout -q "$rev"; make -C "$src/sdk" DESTDIR="$out" install > "$src/sdk.log" 2>&1 || { tail -20 "$src/sdk.log"; exit 1; }
[[ -f $src/sdk.zip ]] || curl -fsSL -o "$src/sdk.zip" https://github.com/ps5-payload-dev/sdk/releases/download/v0.50/ps5-payload-sdk.zip
echo "2993a69e52fea04a32bf1753318fc60b3f918ab635bdf946870e7d1849557bb2  $src/sdk.zip" | sha256sum -c --quiet
work=$(mktemp -d); trap 'rm -r "$work"' EXIT; unzip -q "$src/sdk.zip" 'ps5-payload-sdk/target/*' -d "$work"; t=$work/ps5-payload-sdk/target
mkdir -p "$out/target/include/c++"; cp -r "$t/include/c++/v1" "$out/target/include/c++/"; cp "$t"/lib/lib{c++,c++abi,c++experimental,unwind}.a "$out/target/lib/" 2> /dev/null || cp "$t"/lib/lib{c++,c++abi}.a "$out/target/lib/"
echo "$rev" > "$out/.revision"
