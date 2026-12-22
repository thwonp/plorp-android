#!/bin/bash
# Builds on a Windows machine's WSL, or here when lab.env names no PD_HOST. Each worker has its own tree there:
# ~/plorp/work/$PD_WHO. Tools (sdk, jdk) are in ~/plorp/tools and
# prebuilt libraries in ~/plorp/deps, shared.
#   desk.sh sync              this working tree -> work/$PD_WHO (no .git)
#   desk.sh sh 'CMD'          run CMD in that tree
#   desk.sh get REMOTE LOCAL  copy a file back (REMOTE relative to the tree)
set -u; set -o pipefail
: "${PD_WHO:?set PD_WHO to your worker name}"
. "$(dirname "$0")/lab.env"   # this lab's hosts and devices: lab.env.example
W="plorp/work/$PD_WHO"
root=$(cd "$(dirname "$0")/.." && pwd)
# No PD_HOST: this machine builds, in the same folders under ~/plorp.
if [ -z "${PD_HOST:-}" ]; then
  far() { bash -c "$1"; }; farsh() { bash -s; }
else
  H=(ssh -i "$PD_HOST_KEY" -o BatchMode=yes -o ConnectTimeout=10 -o ServerAliveInterval=30 -o ServerAliveCountMax=10 "$PD_HOST")
  far()   { "${H[@]}" "wsl -d Ubuntu -u $PD_WSL_USER --cd ~ -- bash -c \"$1\""; }
  farsh() { "${H[@]}" "wsl -d Ubuntu -u $PD_WSL_USER -- bash -ls"; }
fi
case "${1:-}" in
  sync) tar -C "$root" -cf - --exclude=.git --exclude=.beads --exclude=lab.env --exclude=build --exclude=.gradle --exclude=.cxx . | zstd -q -T4 -3 |
          far "mkdir -p ~/$W && cd ~/$W && zstd -dq | tar x" ;;
  sh)   printf 'cd ~/%s || exit 1\nexport ANDROID_HOME=$HOME/plorp/tools/sdk ANDROID_NDK_HOME=$HOME/plorp/tools/sdk/ndk/28.2.13676358 JAVA_HOME=$HOME/plorp/tools/jdk/jdk-17.0.21.1+2\nexport PATH=$JAVA_HOME/bin:$HOME/plorp/tools/sdk/cmake/3.22.1/bin:$PATH\n%s\n' "$W" "$2" |
          farsh 2>&1 | tr -d '\0' ;;
  get)  far "cat ~/$W/$2" > "$3" ;;
  *) sed -n 2,8p "$0"; exit 2 ;;
esac
