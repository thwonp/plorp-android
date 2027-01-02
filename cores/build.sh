#!/bin/bash
# Build libretro cores for Android arm64 (NDK 28.2, API 29) from the commits in cores.tsv.
#   cores/build.sh ID...     on the build host, from the repo root: PD_WHO=x tools/desk.sh sh 'cores/build.sh fceumm'
#
# Each run unpacks the pinned commit into a new folder, so nothing is reused and nothing needs deleting:
# build/git/ID.git (clone cache), build/run/ID.STAMP (tree + build.log), build/out/ID_libretro.so (checked, stripped).
#
# Every core gets the same treatment from the compiler wrappers below: 16 KB pages, libc++ linked in, only retro_*
# exported (so two cores, or a core and the host, never share a symbol), no build path in the binary.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd); here=$root/cores; B=$root/build
P=$root/external/plorpOS/mk/patches # plorpOS's own patches, used where they are
N=${ANDROID_NDK_HOME:?}/toolchains/llvm/prebuilt/linux-x86_64/bin
API=29; JOBS=${JOBS:-12}; T=$'\t'
[ $# -gt 0 ] || { sed -n 2,4p "$0"; exit 2; }
mkdir -p "$B"/{git,run,out,tc}

# --- toolchain wrappers: everything common goes here, so make and cmake builds agree
tc=$B/tc
printf '{ global: retro_*; local: *; };\n' > "$tc/retro.map"
for l in pthread rt; do [ -f "$tc/lib$l.a" ] || "$N/llvm-ar" rc "$tc/lib$l.a"; done # both are in bionic's libc
for x in clang clang++; do
	cat > "$tc/$x.$$" <<W
#!/bin/bash
link=1; shared=0; a=()
for i in "\$@"; do case \$i in
	-c|-S|-E|-M|-MM) link=0 ;;
	-shared) shared=1 ;;
	-Wl,--version-script=*|-Wl,-version-script=*|-Wl,--version-script,*) continue ;; # ours below
	-static-libgcc) continue ;;
	esac; a+=("\$i"); done
f=(-fPIC -ffile-prefix-map="\${PD_SRC:-/nonexistent}"=. -Wno-unused-command-line-argument )
[ \$link = 1 ] && f+=(-L$tc -static-libstdc++ -Wl,-z,max-page-size=16384 -Wl,--build-id=none)
[ \$shared = 1 ] && f+=(-Wl,--version-script=$tc/retro.map -Wl,--undefined-version -Wl,--no-undefined -Wl,--exclude-libs,ALL -Wl,--gc-sections)
exec $N/aarch64-linux-android$API-$x "\${a[@]}" "\${f[@]}"
W
	chmod +x "$tc/$x.$$"; mv "$tc/$x.$$" "$tc/$x"
done
CC=$tc/clang; CXX=$tc/clang++; AR=$N/llvm-ar; RANLIB=$N/llvm-ranlib; STRIP=$N/llvm-strip
mk() { make -j"$JOBS" CC="$CC" CXX="$CXX" CC_AS="$CC" AS="$CC" AR="$AR" RANLIB="$RANLIB" "$@"; }
cm() { # SRCDIR BUILDDIR ARGS: the NDK's cmake toolchain, with the wrappers' link flags
	local s=$1 b=$2; shift 2
	cmake -S "$s" -B "$b" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
	  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=$API -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release \
	  -DCMAKE_C_FLAGS="$CF -ffile-prefix-map=$PD_SRC=." -DCMAKE_CXX_FLAGS="$CF -ffile-prefix-map=$PD_SRC=." \
	  -DCMAKE_MODULE_LINKER_FLAGS="$CML" -DCMAKE_SHARED_LINKER_FLAGS="$CML" "$@"
}
H=$here; CF= # extra compiler flags a recipe sets before cm
CML="-L$tc -Wl,-z,max-page-size=16384 -Wl,--build-id=none -Wl,--version-script=$tc/retro.map -Wl,--undefined-version -Wl,--exclude-libs,ALL -Wl,--gc-sections"

# --- one recipe per core: runs in the unpacked tree, leaves the unstripped core at $SO
r_fceumm()            { mk platform=unix GIT_VERSION=" $V"; SO=fceumm_libretro.so; }
r_picodrive()         { mk -f Makefile.libretro platform=unix; SO=picodrive_libretro.so; }
r_mednafen_pce_fast() { mk platform=unix; SO=mednafen_pce_fast_libretro.so; }
r_mednafen_ngp()      { mk platform=unix; SO=mednafen_ngp_libretro.so; }
r_pcsx_rearmed()      { mk -f Makefile.libretro platform=unix HAVE_PHYSICAL_CDROM=0; SO=pcsx_rearmed_libretro.so; }
ninja_() { cmake --build "$1" --target "$2" -j"$JOBS"; }
ap() { git apply "$@"; }

r_armgba()   { cm . out; ninja_ out arq_gba_libretro; SO=out/arq_gba_libretro_android.so; }
r_arq_atr()  { for p in zip-name 7800-ram tv-type damaged-files; do ap "$P/arqatr-$p.patch"; done # as mk/build-arqatr-core.sh
	cm . out -DARQULATORS_STATIC_ZLIB=ON; ninja_ out arq_atr_libretro; SO=$(find out -name 'arq_atr_libretro*.so' | head -1); }
r_arq_snes() { cm . out; ninja_ out arq_snes_libretro; SO=out/arq_snes_libretro.so; }
r_arq_n64() { # plorpOS's seven patches, in the order of mk/build-arqn64-core.sh, then ours
	ap "$P"/arqn64-powervr-draw-frag.patch; (cd arqulators; ap "$P"/arqulators-gl-powervr-first-link.patch)
	ap "$P"/arqn64-{cache-userdata,boot-blank,powervr-k4-k5}.patch
	ap "$H/patches/arqn64-powervr-android.patch"; (cd arqulators; ap "$H/patches/arqulators-gl-powervr-read.patch")
	(cd arqulators; ap "$P"/arqulators-gl-host-programs.patch); ap "$P"/arqn64-shader-packs.patch
	[ "${PACKS:-}" != 1 ] || ap "$P"/../n64-packs/making-build.patch # makes the packs, never shipped
	cm . out -DARQULATORS_STATIC_ZLIB=ON; ninja_ out arq_n64_libretro; SO=out/arq_n64_libretro.so
}
r_fake08() { ap "$P"/fake08-{load,states,bound-lua,stderr,cartdata,cheats,env,fast-states,sin}.patch; cd platform/libretro; mk platform=unix; cd ../..; SO=platform/libretro/fake08_libretro.so; }
r_fbneo()  { ap "$P"/fbneo-{rotate,unloaded-port,cheats}.patch; cd src/burner/libretro; mk platform=unix; cd ../../..; SO=src/burner/libretro/fbneo_libretro.so; }
r_dsperate() {
	for p in patches/*.patch; do (cd DSperate; ap "../$p"); done; (cd DSperate; ap --unidiff-zero "$H/patches/dsperate-clang.patch")
	cm DSperate out/dsperate -DCMAKE_PROJECT_INCLUDE="$PWD/cmake/dsperate-pic.cmake" -DDSPERATE_PGO=off -DDSPERATE_TESTS=OFF \
	  -DDSPERATE_HEADLESS=OFF -DDSPERATE_SDL=OFF -DDSPERATE_CHEEVOS=OFF -DDSPERATE_NET=OFF
	ninja_ out/dsperate dsperate_core
	sed -i "s/INTERPROCEDURAL_OPTIMIZATION ON/INTERPROCEDURAL_OPTIMIZATION OFF/" CMakeLists.txt # cmake 3.22 would ask for the gold linker
	cm . out/lr -DDSPERATE_BUILD="$PWD/out/dsperate"; ninja_ out/lr dsperate_libretro; SO=out/lr/dsperate_libretro.so
}
r_yabanjin() { # upstream's ARC-S make target (its ARM64 recompilers), for any ARMv8.0 instead of the A55
	sed -i 's/-mcpu=cortex-a55/-mcpu=cortex-a53/' yabause/src/libretro/Makefile; grep -q -- -mcpu=cortex-a53 yabause/src/libretro/Makefile
	# Android refuses initial-exec thread-locals in a library loaded later: the default model instead
	sed -i 's/ __attribute__((tls_model("initial-exec")))//' yabause/src/vidsoftkeep.c yabause/src/vidsoftquad.h
	cd yabause/src/libretro; mk platform=arcs GIT_VERSION="\" ${PIN8}\""; cd ../../..; SO=yabause/src/libretro/yabanjin_libretro.so
}
r_flycastrophe() {
	ap "$P"/flycastrophe-one-port.patch; ap "$P"/flycastrophe-cache-userdata.patch
	ap "$H/patches/flycastrophe-powervr-uploads.patch"; ap "$H/patches/flycastrophe-flat-as-smooth.patch"; ap "$H/patches/flycastrophe-vmu-flush.patch"
	CF="-mcpu=cortex-a53"; cm . out -DLIBRETRO=ON -DFLYCASTROPHE=ON -DUSE_GLES=ON -DUSE_VULKAN=OFF -DUSE_OPENMP=OFF -DUSE_HOST_LIBZIP=ON
	ninja_ out flycast_libretro; SO=out/flycastrophe_libretro.so
}
r_ppsspp() {
	ap "$P"/ppsspp-{context-destroy,paths,no-empty-dirs,memory-when-booted,scale-below-native,limit-30fps}.patch; ap --unidiff-zero "$H/patches/ppsspp-no-jni.patch"
	mkdir -p out; printf 'const char *PPSSPP_GIT_VERSION = "v%s";\n#define PPSSPP_GIT_VERSION_NO_UPDATE 1\n' "$V" > out/git-version.cpp
	CF="-mcpu=cortex-a53"; cm . out -DLIBRETRO=ON -DUSING_GLES2=ON -DUSING_EGL=OFF -DVULKAN=OFF -DUSE_DISCORD=OFF -DUSE_MINIUPNPC=OFF
	ninja_ out ppsspp_libretro; SO=$(find out -name ppsspp_libretro_android.so | head -1)
	# Its data (fonts, flash0, compat.ini), unpacked on the card as Bios/PPSSPP; same bytes every build
	mkdir pack; cp -R assets pack/PPSSPP; mv pack/PPSSPP/debugger out/; find pack -exec touch -h -d "@$SOURCE_DATE_EPOCH" {} +
	(cd pack; find PPSSPP -type f | LC_ALL=C sort | TZ=UTC zip -q -X -9 -@ ../out/ppsspp-assets.zip); cp out/ppsspp-assets.zip "$B/out/"
}
# PokeDaisy: the companion over arqGB (GB, GBC; mGBA is in it for FF MUSIC STEADY and the palettes), arqGBA (GBA) and DSperate (DS), as mk/build-pokedaisy-*-core.sh
pd_panel() { sed -i 's/{"960x544", NULL}, /&{"960x640", NULL}, /' libretro/pd_libretro.c; grep -q '"960x640"' libretro/pd_libretro.c; } # the One35's screen
r_pokedaisy_gbc() { pd_panel; cm libretro out -DPD_ARQGB=ON; ninja_ out pokedaisy_gbc_libretro; SO=out/pokedaisy_gbc_libretro.so; }
r_pokedaisy_gba() { pd_panel; # with Android's own libz: the vendored one clashes with the target CMake finds in the NDK
	sed -i 's/if(CMAKE_CROSSCOMPILING OR NOT ZLIB_FOUND)/if(NOT ZLIB_FOUND)/' libretro/armgba/CMakeLists.txt
	cm libretro/armgba out -DPD_ARQGBA=ON; ninja_ out pokedaisy_gba_libretro; SO=out/pokedaisy_gba_libretro.so
}
r_pokedaisy_ds() {
	(cd third_party/dsperate-lr/DSperate; ap --unidiff-zero "$H/patches/dsperate-clang.patch")
	cm linux/libretro-ds out -DBUILD_TESTING=OFF; ninja_ out pokedaisy_ds_libretro; SO=out/pokedaisy_ds_libretro.so
}
declare -A SUBS=([pokedaisy_gbc]="third_party/arqgba third_party/mgba third_party/zlib" [pokedaisy_gba]="third_party/arqgba third_party/zlib"
	[pokedaisy_ds]="third_party/dsperate-lr third_party/zlib") # only what the core needs; the default is every submodule

build() {
	local id=$1 row
	row=$(awk -F'\t' -v i="$id" '$1==i' "$here/cores.tsv"); [ -n "$row" ] || { echo "$id: not in cores.tsv"; return 1; }
	IFS=$T read -r _ V _ url pin <<<"$row"
	local g=$B/git/${id/pokedaisy_*/pokedaisy}.git; PD_SRC=$B/run/$id.$(date +%m%d%H%M%S)
	[ -d "$g" ] || git clone -q --bare "$url" "$g"
	git -C "$g" cat-file -e "$pin^{commit}" 2>/dev/null || git -C "$g" fetch -q "$url" "$pin"
	git clone -q --no-checkout "$g" "$PD_SRC"; git -C "$PD_SRC" remote set-url origin "$url"
	git -C "$PD_SRC" checkout -q "$pin"
	if [ -f "$PD_SRC/.gitmodules" ]; then git -C "$PD_SRC" submodule -q update --init --recursive --jobs 8 -- ${SUBS[$id]:-}; fi
	PIN8=${pin:0:8}; export PD_SRC SOURCE_DATE_EPOCH; SOURCE_DATE_EPOCH=$(git -C "$PD_SRC" log -1 --format=%ct)
	bash -euc "$(declare -f mk cm ninja_ ap pd_panel "r_$id"); $(declare -p B H CC CXX AR RANLIB P JOBS API CF CML V PIN8); cd \"\$PD_SRC\"; r_$id; echo \"\$SO\" > .so" > "$PD_SRC.log" 2>&1 || { echo "$id: FAILED, $PD_SRC.log"; grep -m6 -iE 'error|undefined' "$PD_SRC.log"; return 1; }
	local so; so=$PD_SRC/$(cat "$PD_SRC/.so"); local out=$B/out/${id}_libretro.so
	"$STRIP" --strip-unneeded -o "$out.new" "$so"; check "$id" "$out.new" || return 1
	mv "$out.new" "$out"; echo "$id $V ok $(stat -c %s "$out") $(sha256sum "$out" | cut -c1-16)"
}
check() { # a core that would not load, or would not load on a 16 KB device, is refused
	local id=$1 f=$2 need exp
	"$N/llvm-readelf" -hW "$f" | grep -q AArch64 || { echo "$id: not arm64"; return 1; }
	"$N/llvm-readelf" -lW "$f" | awk '$1=="LOAD" && $NF !~ /^0x(4000|8000|10000)$/ {bad=1} END{exit bad}' || { echo "$id: not 16 KB aligned"; return 1; }
	need=$("$N/llvm-readelf" -dW "$f" | sed -n 's/.*NEEDED.*\[\(.*\)\]/\1/p' | grep -vxE 'lib(c|m|dl|log|z|android|GLESv2|GLESv3|EGL|OpenSLES)\.so' || true)
	[ -z "$need" ] || { echo "$id: needs $need"; return 1; }
	"$N/llvm-readelf" -dW "$f" | grep -q TEXTREL && { echo "$id: text relocations"; return 1; }
	"$N/llvm-readelf" -dW "$f" | grep -q STATIC_TLS && { echo "$id: static TLS, Android will not load it"; return 1; }
	exp=$("$N/llvm-nm" -D --defined-only "$f" | awk '{print $NF}' | grep -v '^retro_' || true)
	[ -z "$exp" ] || { echo "$id: exports $(echo $exp | head -c 200)"; return 1; }
	for s in init run load_game serialize get_system_av_info; do
		"$N/llvm-nm" -D --defined-only "$f" | grep -q " retro_$s\$" || { echo "$id: no retro_$s"; return 1; }; done
}
rc=0; for id in "$@"; do build "$id" || rc=1; done; exit $rc
