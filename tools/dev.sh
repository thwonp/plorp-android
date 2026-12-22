#!/bin/bash
# dev.sh DEVICE ADB-ARGS... : adb to a test handheld named in lab.env as PD_DEV_<name>:
# a USB serial, or "ADDRESS MDNS-NAME" for wireless debugging (the port is found again by mDNS).
set -u
. "$(dirname "$0")/lab.env"   # this lab's hosts and devices: lab.env.example
v=PD_DEV_${1:-none}; read -r ip name <<< "${!v:-}"
[ -n "$ip" ] || { echo "usage: dev.sh DEVICE adb-args; DEVICE is in tools/lab.env" >&2; exit 2; }
shift
[ -n "$name" ] || exec adb -s "$ip" "$@"
find_s() { adb devices | awk -v ip="$ip:" 'index($1,ip)==1 && $2=="device"{print $1; exit}'; }
s=$(find_s)
if [ -z "$s" ]; then
  port=$(adb mdns services 2>/dev/null | awk -v n="$name" 'index($1,n)==1{sub(/.*:/,"",$3); print $3; exit}')
  [ -n "$port" ] && timeout 10 adb connect "$ip:$port" >/dev/null 2>&1
  s=$(find_s)
fi
[ -n "$s" ] || { echo "dev.sh: $ip is not reachable" >&2; exit 1; }
exec adb -s "$s" "$@"
