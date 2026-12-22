#!/bin/bash
# Run a built core on a device: cores/harness/run.sh odin|one35 CORE 'Shelf/Game.ext' [corerun args]; take the lease first.
# AS_APP=1 runs it with the installed debug app's uid and SELinux limits (executable memory, shared memory).
set -u; q="'"; root=$(cd "$(dirname "$0")/../.." && pwd); d=$1 core=$2 game=$3; shift 3; T=/data/local/tmp/pd
A=("$root/tools/dev.sh" "$d")
push() { local h; h=$(sha256sum "$1" | cut -c1-64); [ "$("${A[@]}" shell "sha256sum $T/$(basename "$1") 2>/dev/null" </dev/null | cut -c1-64)" = "$h" ] || "${A[@]}" push -q "$1" "$T/" >/dev/null; }
"${A[@]}" shell "mkdir -p $T/save $T/user; chmod 755 /data/local/tmp/pd" </dev/null
push "$root/build/harness/corerun"; f=$root/build/out/${core}_libretro.so; [ -f "$f" ] || f=$root/build/harness/${core}_libretro.so; push "$f" # harness/ holds test variants
W=$T as= extra=
if [ -n "${AS_APP:-}" ]; then W=/data/data/com.plorp.android/cache/corerun as="run-as com.plorp.android " extra="-d $W/save"; fi
o=$(echo "$*" | grep -o "dsperate_threads=[a-z]*"); echo "== $d $core $game${o:+ [$o]}${AS_APP:+ [app uid]}"
cmd="mkdir -p $W/save $W/user; cd $W; HOME=$W/user USERDATA_PATH=$W/user TMPDIR=$W timeout ${LIMIT:-600} $T/corerun $T/${core}_libretro.so \"/sdcard/plorp/Roms/$game\" $extra $* 2>&1; echo rc=\$?"
"${A[@]}" shell "chmod 755 $T/corerun $T/*.so; ${as}sh -c '${cmd//$q/$q\\$q$q}'" </dev/null
