#!/bin/bash
# The exact source of every core, for the cores release: cores/sources.sh [ID...]
# build/sources/ID-VERSION-src.tar.zst, the pinned commit with the submodules it is built with, before our patches
# (those are in this repo and in external/plorpOS/mk/patches). Four at a time; one already made is kept.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd); O=$root/build/sources; mkdir -p "$O"
one() {
	IFS=$'\t' read -r id ver _ url pin <<< "$1"
	local f=$O/$id-$ver-src.tar.zst n=$id-$ver-src w subs=
	[ -s "$f" ] && { echo "$id: have it"; return; }
	w=$(mktemp -d "$O/work.$id.XXXX"); mkdir "$w/$n"; cd "$w/$n"
	git init -q; git remote add origin "$url"; git fetch -q --depth 1 origin "$pin"; git checkout -q FETCH_HEAD
	[ "$(git rev-parse HEAD)" = "$pin" ] || { echo "$id: not the pinned commit"; return 1; }
	case $id in # as SUBS in build.sh
		pokedaisy_gbc) subs="third_party/arqgba third_party/mgba third_party/zlib" ;;
		pokedaisy_gba) subs="third_party/arqgba third_party/zlib" ;;
		pokedaisy_ds)  subs="third_party/dsperate-lr third_party/zlib" ;;
	esac
	[ ! -f .gitmodules ] || git submodule -q update --init --recursive --depth 1 --jobs 4 -- $subs
	printf '%s\ncommit %s\n' "$url" "$pin" > SOURCE-COMMIT.txt; git submodule status --recursive >> SOURCE-COMMIT.txt
	tar -C "$w" --exclude=.git --sort=name --owner=0 --group=0 --numeric-owner -cf - "$n" | zstd -q -T2 -12 -o "$f.new"
	mv "$f.new" "$f"; echo "$id: $(stat -c %s "$f")"
}
export -f one; export O
awk -F'\t' -v w=" $* " '!/^#/ && $1 !~ /-assets$/ && (w == "  " || index(w, " " $1 " "))' "$root/cores/cores.tsv" |
	xargs -d '\n' -P 4 -I{} bash -euc 'one "$1"' _ {}
