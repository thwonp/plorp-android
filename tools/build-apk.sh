#!/bin/bash
# build-apk.sh [debug|release] [--committed] : builds the APK on the build host from this
# working tree and fetches it to build/plorp-<kind>.apk. PD_WHO picks the
# tree there (default app). PD_STANDIN=main,diatom,muse builds native/standin's
# version of a library whose own source does not compile at the moment; PD_STANDIN=p8
# packs a test picture as native PICO-8's core.
# Native PICO-8 is in the APK when external/pico8-native-libretro is there (docs/building.md).
# PD_OTA_URL=http://... : Check for Updates asks that server instead of GitHub, for tests: build/plorp-<kind>-otatest.apk.
# --committed: the last commits of the repositories, PICO-8's core at the commit in docs/building.md,
# from a new tree there, to build/plorp-<kind>-<their revisions>.apk: the build to hand around and test.
# release with PICO-8's core: also build/glibc-source/, which must be published beside the APK (docs/building.md).
# The revisions are in the APK (logcat, launcher.log, diatom.log: "build:"); a
# "+" after one means files changed since that commit. The third-party libraries must exist: tools/build-deps.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
export PD_WHO=${PD_WHO:-app}
. tools/lab.env
standin=${PD_STANDIN:-}; standin=${standin//,/;}
mkdir -p build   # the APK, and the log: $PD_WHO.log
kind=${1:-debug}; task=assemble${kind^}
[ "${2:-}" = --committed ] && clean=1 || clean=
name=plorp-$kind${PD_OTA_URL:+-otatest}
[ -z "$clean" ] || [ -z "${PD_OTA_URL:-}" ] || { echo "error: PD_OTA_URL is for tests, not with --committed"; exit 1; }
p8=external/pico8-native-libretro p8pin=
case ",${PD_STANDIN:-}," in *,p8,*) p8=;; *) [ -e $p8/.git ] || { p8=; echo "no external/pico8-native-libretro: a build without native PICO-8"; };; esac
if [ -n "$p8" ] && [ -n "$clean" ]; then
	p8pin=$(git show HEAD:docs/building.md | sed -n 's/^ *P8CORE=\([0-9a-f]\{40\}\)$/\1/p')
	git -C $p8 cat-file -e "$p8pin^{commit}" || { echo "error: $p8 has no commit '$p8pin' (P8CORE in docs/building.md)"; exit 1; }
fi
# The LGPL asks for this with the glibc in the APK. First, so that no release APK comes without it.
src=
if [ -n "$p8" ] && [ "$kind" = release ]; then
	src=build/glibc-source; v=2.31-13+deb11u11 u=https://snapshot.debian.org/archive/debian/20240817T023924Z/pool/main/g/glibc
	grep -q "libc6_${v}_arm64" tools/build-deps.sh || { echo "error: the APK's glibc is not $v any more: change it here and in docs"; exit 1; }
	mkdir -p $src
	while read -r sum f; do
		[ -s "$src/$f" ] || { curl -sSfL --max-time 600 -o "$src/$f.part" "$u/${f//+/%2B}" && mv "$src/$f.part" "$src/$f"; }
		echo "$sum  $src/$f" | sha256sum -c --quiet - || { echo "error: no glibc source, no release: $src/$f"; exit 1; }
	done <<-END
		eab21c7c387c0ebc54485974450b7ee0310ae7081f4cdb90b4591d6942e5c694 glibc_$v.dsc
		3dc7704b6166839c37d7047626fd199f3d4c09aca0d90e48c51c31c967dce34e glibc_2.31.orig.tar.xz
		ff78277778ddefe1eb44680cb19d2d4dff91891effc3b59da424ae61b0bcd482 glibc_$v.debian.tar.xz
	END
	[ -z "$clean" ] && cp tools/pico8/patch-glibc.py $src/ || git show HEAD:tools/pico8/patch-glibc.py > $src/patch-glibc.py
fi
revs=
for r in . external/plorpOS external/diatom $p8; do
	h=$(git -C $r rev-parse --short=8 HEAD); [ $r = "$p8" ] && [ -n "$clean" ] && h=${p8pin:0:8}
	[ $r = . ] && { n=plorp; top=$h; } || n=${r##*/}
	[ -n "$clean" ] || [ -z "$(git -C $r status --porcelain -uno --ignore-submodules=all)" ] || h=$h+
	revs="$revs $n $h"
done
revs=${revs# }${PD_OTA_URL:+ ota-test}
if [ -n "$clean" ]; then
	export PD_WHO=commit-$top-$(date +%H%M%S); name=$name-$(for r in . external/plorpOS external/diatom; do git -C $r rev-parse --short=5 HEAD; done | paste -sd-)${p8pin:+-${p8pin:0:5}}
	t=$PWD/build/$PD_WHO; mkdir -p "$t/tools"; cp tools/desk.sh tools/lab.env "$t/tools/"
	git archive HEAD | tar -C "$t" -xm
	for r in plorpOS diatom; do mkdir -p "$t/external/$r"; git -C external/$r archive HEAD | tar -C "$t/external/$r" -xm; done
	[ -z "$p8" ] || { mkdir -p "$t/$p8"; git -C $p8 archive "$p8pin" | tar -C "$t/$p8" -xm; }
	"$t/tools/desk.sh" sync 2>&1 | { grep -v "in the future" || true; }
	echo "build tree: $PD_WHO, local copy $t"
else
	tools/desk.sh sync 2>&1 | { grep -v "in the future" || true; }
fi
echo "build: $revs"
# ScreenScraper's developer pair: into the build tree there, never into this one or a log.
env=${PD_SS_ENV:-}
pair() { [ -f "$env" ] && sed -n "s/^$1=//p" "$env" | head -1 | sed 's/[\\"]/\\&/g'; true; }
creds=$(printf '#define SS_DEVID "%s"\n#define SS_DEVPASS "%s"\n' "$(pair SS_DEVID)" "$(pair SS_DEVPASS)" | base64 -w0)
tools/desk.sh sh "umask 077; mkdir -p build/private
echo $creds | base64 -d > build/private/ss_creds.h.new
cmp -s build/private/ss_creds.h.new build/private/ss_creds.h || mv build/private/ss_creds.h.new build/private/ss_creds.h"
tools/desk.sh sh "set -e
G=~/plorp/tools/gradle-8.9
if [ ! -x \$G/bin/gradle ]; then
	z=~/plorp/deps/dl/gradle-8.9-bin.zip
	curl -sSfL -o \$z https://services.gradle.org/distributions/gradle-8.9-bin.zip
	echo \"d725d707bfabd4dfdc958c624003b3c80accc03f7037b5122c4b1d0ef15cecab  \$z\" | sha256sum -c --quiet -
	unzip -q -d ~/plorp/tools \$z
fi
K="$PD_KEYSTORE"
[ -r \"\$K\" ] && [ -r \"\${K%.p12}.password\" ] || { echo \"error: no signing key at \$K\"; exit 1; }
export CMAKE_BUILD_PARALLEL_LEVEL=\$(nproc)
\$G/bin/gradle --console=plain -q --max-workers=\$(nproc) -p app $task -Pdeps=\$HOME/plorp/deps/arm64 -Pkeystore=\"\$K\" -PkeyAlias='$PD_KEY_ALIAS' -Pstandin='${standin}' ${PD_OTA_URL:+'-Potaurl=$PD_OTA_URL'} ${p8:+-Ppico8=1} '-Prevs=$revs'
echo BUILD-OK" | tee "build/$PD_WHO.log" | { grep -E 'error|warning: unused|FAILED|undefined|^e:|wrong|^>|BUILD' || true; } | tail -40
grep -q BUILD-OK "build/$PD_WHO.log"
tools/desk.sh get "app/build/outputs/apk/$kind/plorp-$kind.apk" "build/$name.apk"
ls -l "build/$name.apk"
[ -z "$src" ] || { echo "PUBLISH THESE WITH IT, or the release breaks glibc's license:"; ls -l $src/*; }
