#!/bin/bash
# push-cores.sh odin|one35|vita : puts the cores built by the `cores` tree on the build
# host straight into the app, as the Cores screen would (for tests before a
# release holds them). Needs the debug build.
set -eu
d=${1:?odin, one35 or vita}; here=$(cd "$(dirname "$0")" && pwd); W=$here/../build/cores
"$here/lease.sh" take "$d" "${PD_WHO:?set PD_WHO to your worker name}" || exit 1
mkdir -p "$W"
awk -F'\t' '!/^#/ && $2~/_libretro.so$/{print $2, $5, $6}' "$here/../cores/manifest.tsv" | while read -r f size sha; do
	echo "$sha  $W/$f" | sha256sum -c --quiet - > /dev/null 2>&1 ||
		PD_WHO=cores "$here/desk.sh" get "build/out/$f" "$W/$f" < /dev/null
	echo "$sha  $W/$f" | sha256sum -c --quiet - > /dev/null 2>&1 || { echo "skip $f: not the manifest's build"; continue; }
	"$here/dev.sh" "$d" shell "run-as com.plorp.android sh -c 'mkdir -p files/cores && cat > files/cores/$f.part && chmod 444 files/cores/$f.part && mv -f files/cores/$f.part files/cores/$f && echo $sha > files/cores/$f.sha256'" < "$W/$f"
	echo "$f"
done
