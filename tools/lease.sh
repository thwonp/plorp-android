#!/bin/bash
# lease.sh take|free|show|queue odin|one35|vita|moto [WHO] : one agent on a device at a time.
# take: ok, or busy (exit 1) and WHO waits in line; ask again within 2 minutes to
# keep the place. A renewal is refused after 10 minutes when somebody waits:
# finish the run, then free. A lease not renewed for 20 minutes is stale.
# Fixed slots: lease/DEVICE.slots, lines "HH:MM HH:MM WHO" (today).
. "$(dirname "$0")/lab.env"   # this lab's hosts and devices: lab.env.example
D=${LEASE_DIR:?}; mkdir -p "$D"; f=$D/$2; q=$D/$2.queue; me=${3:-}
( flock 9; now=$(date +%s); who=free; t=0; s=0
  read -r who t s < "$f" 2>/dev/null; s=${s:-$t}
  [ "$who" != free ] && [ $((now-t)) -gt 1200 ] && who=free
  line=$( [ -f "$q" ] && awk -v n="$now" '$2 > n-120' "$q")
  slot=$( [ -f "$D/$2.slots" ] && while read -r a b w; do
            [ -n "$w" ] && [ "$now" -ge "$(date -d "$a" +%s)" ] && [ "$now" -lt "$(date -d "$b" +%s)" ] && echo "$w until $b"; done < "$D/$2.slots" | head -1)
  others=$(awk -v m="$me" 'NF && $1 != m {print $1}' <<< "$line")
  first=$(awk 'NF {print $1; exit}' <<< "$line")
  drop() { awk -v m="$me" 'NF && $1 != m' <<< "$line" > "$q"; }
  wait_() { if grep -q "^$me " <<< "$line"; then awk -v m="$me" -v n="$now" 'NF {if ($1 == m) $2 = n; print}' <<< "$line"
            else printf '%s\n%s %s\n' "$line" "$me" "$now" | awk NF; fi > "$q"; }
  case $1 in
    show)  echo "$who age $((now-t))s held $((now-s))s${slot:+ | slot: $slot}${first:+ | waiting: $(tr '\n' ' ' <<< "$(awk 'NF {print $1}' <<< "$line")")}";;
    queue) awk 'NF {print $1}' <<< "$line";;
    free)  [ "$who" = "$me" ] && echo "free 0 0" > "$f"; drop; echo ok;;
    take)  [ -n "$me" ] || { echo "who?"; exit 2; }
      if [ -n "$slot" ] && [ "${slot%% *}" != "$me" ]; then
        if [ "$who" = "$me" ]; then echo "yield: slot of $slot; finish this run and free"; else wait_; echo "busy: slot of $slot"; fi; exit 1
      elif [ "$who" = "$me" ]; then
        if [ -z "$slot" ] && [ -n "$others" ] && [ $((now-s)) -gt 600 ]; then echo "yield: $(head -1 <<< "$others") waits; finish this run and free"; exit 1; fi
        echo "$me $now $s" > "$f"; echo ok
      elif [ "$who" = free ] && { [ -n "$slot" ] || [ -z "$first" ] || [ "$first" = "$me" ]; }; then
        echo "$me $now $now" > "$f"; drop; echo ok
      else wait_; [ "$who" = free ] && echo "busy: $first is next in line" || echo "busy: $who, held $((now-s))s; you wait in line"; exit 1; fi;;
    *) sed -n 2,7p "$0"; exit 2;;
  esac ) 9>"$D/.lock"
