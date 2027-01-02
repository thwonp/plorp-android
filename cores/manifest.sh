#!/bin/bash
# Write cores/manifest.tsv from cores.tsv and the built cores in build/out (cores not built yet are left out).
# BASE is the one place the download address is written; a row's url is relative to it.
set -eu
BASE=https://github.com/thwonp/plorp-android/releases/download/cores-5/ # one folder for every row, so a new release carries all files
root=$(cd "$(dirname "$0")/.." && pwd); out=$root/build/out; m=$root/cores/manifest.tsv
{ echo "# plorp cores, written by cores/manifest.sh. Tab-separated. url is relative to base."
  printf 'base\t%s\n' "$BASE"
  printf '#id\tfile\tversion\turl\tsize\tsha256\tlicense\tsource\tcommit\n'
  grep -v '^#' "$root/cores/cores.tsv" | while IFS=$'\t' read -r id ver lic src pin; do
	case $id in *-assets) f=$id.zip ;; *) f=${id}_libretro.so ;; esac; [ -s "$out/$f" ] || continue
	printf '%s\t' "$id" "$f" "$ver" "$f" "$(stat -c %s "$out/$f")" "$(sha256sum "$out/$f" | cut -d' ' -f1)" "$lic" "$src"; echo "$pin"
  done; } > "$m.new"
mv "$m.new" "$m"; cp "$m" "$out/manifest.tsv"
