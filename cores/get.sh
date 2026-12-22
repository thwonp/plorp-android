#!/bin/bash
# Copy built cores from the build host into build/out, checked by SHA-256, then rewrite the manifest: cores/get.sh ID...
set -eu
root=$(cd "$(dirname "$0")/.." && pwd); out=$root/build/out; mkdir -p "$out"
for id in "$@"; do case $id in *-assets) f=$id.zip ;; *) f=${id}_libretro.so ;; esac
	"$root/tools/desk.sh" sh "zstd -q -c build/out/$f | base64" | base64 -d | zstd -dq -f -o "$out/$f.new"
	want=$("$root/tools/desk.sh" sh "sha256sum build/out/$f" | cut -c1-64)
	[ "$(sha256sum "$out/$f.new" | cut -c1-64)" = "$want" ] || { echo "$id: copy is damaged" >&2; exit 1; }
	mv "$out/$f.new" "$out/$f"; echo "$id copied"
done
"$root/cores/manifest.sh"
