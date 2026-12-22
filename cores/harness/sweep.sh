#!/bin/bash
# Run a list of core|game|args lines (stdin) on one device, log to $LOG, screenshots to build/shots/<device>-<core>-<n>.
set -u; RUN=$(date +%H%M); here=$(dirname "$0"); root=$(cd "$here/../.." && pwd); d=$1; T=/data/local/tmp/pd; n=0
while IFS='|' read -r core game args; do [ -n "$core" ] || continue; n=$((n+1)); s=$d-$core-$(echo "$game" | tr -cd 'A-Za-z0-9' | cut -c1-24)
	for i in $(seq 1 ${WAIT:-900}); do "$root/tools/lease.sh" take "$d" cores >/dev/null && break; [ "$i" = ${WAIT:-900} ] && { echo "no lease on $d"; exit 1; }; sleep 2; done
	"$here/run.sh" "$d" "$core" "$game" -t -i auto -S "$T/$s-$RUN" $args; mkdir -p "$root/build/shots"
	"$root/tools/dev.sh" "$d" pull -q "$T/$s-$RUN" "$root/build/shots/" </dev/null >/dev/null 2>&1
	"$root/tools/lease.sh" free "$d" cores; sleep 5 # one lease per game: other agents get their turn
done
