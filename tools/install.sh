#!/bin/bash
# install.sh odin|one35|vita [apk] : installs over the old one (data kept) and grants
# files access. Takes the device's lease as $PD_WHO first, and stops if it is busy.
set -eu
d=${1:?odin, one35 or vita}; here=$(cd "$(dirname "$0")" && pwd)
"$here/lease.sh" take "$d" "${PD_WHO:?set PD_WHO to your worker name}" || exit 1
"$here/dev.sh" "$d" install -r "${2:-$here/../build/plorp-debug.apk}"
"$here/dev.sh" "$d" shell appops set com.plorp.android MANAGE_EXTERNAL_STORAGE allow
"$here/dev.sh" "$d" shell pm grant com.plorp.android android.permission.POST_NOTIFICATIONS 2>/dev/null || true
