#!/bin/bash
# Third-party native libraries for arm64 Android, from pinned upstream sources.
#   build-deps.sh [sdl] [curl] [ffmpeg] [sqlite]     default: all
# Runs on the build host (needs ANDROID_NDK_HOME and cmake, which tools/desk.sh sets).
# Result: ~/plorp/deps/arm64/{include,lib,bin,licenses}. FFmpeg is LGPL 3 and
# linked dynamically; Mbed TLS is static inside libavformat.so and curl.
set -euo pipefail
: "${ANDROID_NDK_HOME:?}"
BASE=${PD_DEPS:-$HOME/plorp/deps}; OUT=$BASE/arm64; DL=$BASE/dl
B=$BASE/build/$(date +%Y%m%d-%H%M%S); J=${J:-12}; API=29
mkdir -p "$DL" "$B" "$OUT"/{include,lib,bin,licenses}
TC=$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin
CC=$TC/aarch64-linux-android$API-clang
PAGE=-Wl,-z,max-page-size=16384

fetch() { # file sha256 url
	[ -s "$DL/$1" ] || { curl -sSfL --max-time 600 -o "$DL/$1.part" "$3" && mv "$DL/$1.part" "$DL/$1"; }
	echo "$2  $DL/$1" | sha256sum -c --quiet -
	mkdir -p "$B/src"; tar -C "$B/src" -xf "$DL/$1"
}
cm() { # name srcdir options...
	local n=$1 s=$2; shift 2
	{ cmake -G Ninja -S "$s" -B "$B/$n" -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
		-DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-$API -DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_SHARED_LINKER_FLAGS="$PAGE" -DCMAKE_INSTALL_PREFIX="$OUT" -DCMAKE_PREFIX_PATH="$OUT" \
		-DCMAKE_FIND_ROOT_PATH="$OUT" -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=BOTH "$@" &&
	  cmake --build "$B/$n" -j"$J" && cmake --install "$B/$n"; } > "$B/$n.log" 2>&1 ||
		{ tail -30 "$B/$n.log"; echo "!! $n failed, log $B/$n.log" >&2; exit 1; }
	echo "built $n"
}

sdl() {
	fetch SDL2-2.32.10.tar.gz 5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165 \
		https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz
	fetch SDL2_image-2.8.12.tar.gz 393f5efb50536ec13ca4f4affb69cc9966d3c3f969e6c5e701faddf9f9785381 \
		https://github.com/libsdl-org/SDL_image/releases/download/release-2.8.12/SDL2_image-2.8.12.tar.gz
	fetch SDL2_ttf-2.24.0.tar.gz "$TTF_SHA" \
		https://github.com/libsdl-org/SDL_ttf/releases/download/release-2.24.0/SDL2_ttf-2.24.0.tar.gz
	cm SDL2 "$B/src/SDL2-2.32.10" -DSDL_STATIC=OFF -DSDL_TEST=OFF -DSDL_VULKAN=OFF -DSDL_HIDAPI=OFF
	cm SDL2_image "$B/src/SDL2_image-2.8.12" -DBUILD_SHARED_LIBS=ON -DSDL2IMAGE_BACKEND_STB=ON -DSDL2IMAGE_VENDORED=OFF \
		-DSDL2IMAGE_DEPS_SHARED=OFF -DSDL2IMAGE_SAMPLES=OFF -DSDL2IMAGE_AVIF=OFF -DSDL2IMAGE_JXL=OFF \
		-DSDL2IMAGE_TIF=OFF -DSDL2IMAGE_WEBP=OFF -DSDL2IMAGE_JPG=ON -DSDL2IMAGE_PNG=ON
	cm SDL2_ttf "$B/src/SDL2_ttf-2.24.0" -DBUILD_SHARED_LIBS=ON -DSDL2TTF_VENDORED=ON -DSDL2TTF_HARFBUZZ=OFF -DSDL2TTF_SAMPLES=OFF
	mkdir -p "$OUT/java"; cp -r "$B/src/SDL2-2.32.10/android-project/app/src/main/java/org" "$OUT/java/"
	cp "$B/src/SDL2-2.32.10/LICENSE.txt" "$OUT/licenses/SDL2.txt"
	cp "$B/src/SDL2_image-2.8.12/LICENSE.txt" "$OUT/licenses/SDL2_image.txt"
	cp "$B/src/SDL2_ttf-2.24.0/LICENSE.txt" "$OUT/licenses/SDL2_ttf.txt"
	cp "$B/src/SDL2_ttf-2.24.0/external/freetype/docs/FTL.TXT" "$OUT/licenses/FreeType-FTL.txt"
}

# mbed NAME TLS13(on|off): a static Mbed TLS in $B/NAME-inst.
mbed() {
	fetch mbedtls-3.6.2.tar.bz2 8b54fb9bcf4d5a7078028e0520acddefb7900b3e66fec7f7175bb5b7d85ccdca \
		https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.2/mbedtls-3.6.2.tar.bz2
	cp -r "$B/src/mbedtls-3.6.2" "$B/$1-src"
	[ "$2" = on ] || sed -i 's|^#define MBEDTLS_SSL_PROTO_TLS1_3$|/* TLS 1.3 off: plorp */|' \
		"$B/$1-src/include/mbedtls/mbedtls_config.h"
	cm "$1" "$B/$1-src" -DENABLE_PROGRAMS=OFF -DENABLE_TESTING=OFF -DGEN_FILES=OFF \
		-DUSE_SHARED_MBEDTLS_LIBRARY=OFF -DUSE_STATIC_MBEDTLS_LIBRARY=ON \
		-DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_PREFIX="$B/$1-inst"
	cp "$B/src/mbedtls-3.6.2/LICENSE" "$OUT/licenses/MbedTLS.txt"
}

curl_() {
	mbed mbed-curl on
	fetch curl-8.10.1.tar.xz 73a4b0e99596a09fa5924a4fb7e4b995a85fda0d18a2c02ab9cf134bebce04ee \
		https://curl.se/download/curl-8.10.1.tar.xz
	( cd "$B/src/curl-8.10.1"
	  ./configure --host=aarch64-linux-android CC="$CC" AR="$TC/llvm-ar" RANLIB="$TC/llvm-ranlib" CFLAGS="-Os -fPIE" LDFLAGS="-pie $PAGE" \
		--with-mbedtls="$B/mbed-curl-inst" --with-zlib --without-brotli --without-zstd \
		--without-libpsl --without-libidn2 --without-nghttp2 --without-libssh2 --without-librtmp \
		--without-ca-bundle --without-ca-path \
		--disable-shared --enable-static --disable-ldap --disable-ldaps --disable-rtsp --disable-dict \
		--disable-telnet --disable-tftp --disable-pop3 --disable-imap --disable-smtp --disable-gopher \
		--disable-mqtt --disable-manual --disable-docs --disable-ntlm --disable-unix-sockets \
		--disable-websockets --disable-ftp --disable-file --disable-smb --disable-ares --disable-libcurl-option
	  make -j"$J" ) > "$B/curl.log" 2>&1 || { tail -30 "$B/curl.log"; exit 1; }
	"$TC/llvm-strip" --strip-unneeded -o "$OUT/bin/curl" "$B/src/curl-8.10.1/src/curl"
	cp "$B/src/curl-8.10.1/COPYING" "$OUT/licenses/curl.txt"
	# Mozilla's CA list, as curl.se publishes it.
	[ -s "$DL/cacert.pem" ] || curl -sSfL -o "$DL/cacert.pem" https://curl.se/ca/cacert-2026-12-03.pem
	echo "e356a5219f234da64b8589947e3a6f1ed9fc0906358c8d354d804bf3c0ff2f12  $DL/cacert.pem" | sha256sum -c --quiet -
	cp "$DL/cacert.pem" "$OUT/cacert.pem"
	echo "built curl"
}

ffmpeg() {
	mbed mbed-ff off     # FFmpeg 6.1 does not call psa_crypto_init, which TLS 1.3 needs
	fetch ffmpeg-6.1.tar.gz 938dd778baa04d353163ca5cb06c909c918850055f549205b29b1224e45a5316 \
		https://ffmpeg.org/releases/ffmpeg-6.1.tar.gz
	( cd "$B/src/ffmpeg-6.1"
	  ./configure --prefix="$OUT" --enable-cross-compile --arch=aarch64 --target-os=android \
		--cc="$CC" --cxx="$CC++" --ar="$TC/llvm-ar" --nm="$TC/llvm-nm" --ranlib="$TC/llvm-ranlib" --strip="$TC/llvm-strip" \
		--enable-shared --disable-static --disable-programs --disable-doc --disable-autodetect \
		--enable-version3 --enable-mbedtls --pkg-config=false \
		--extra-cflags="-I$B/mbed-ff-inst/include" \
		--extra-ldflags="-L$B/mbed-ff-inst/lib $PAGE" \
		--disable-avdevice --disable-swscale --disable-postproc --disable-everything \
		--enable-swresample --enable-protocol=file,http,https,tcp,tls,httpproxy,crypto \
		--enable-demuxer=mp3,mov,aac,flac,ogg,wav,w64,aiff,ape,wv,asf,matroska,mpegts,caf,dsf,tta,mpc,mpc8 \
		--enable-decoder=mp3,mp3float,aac,aac_latm,alac,flac,opus,vorbis,wavpack,ape,tta,mpc7,mpc8 \
		--enable-decoder=wmav1,wmav2,wmapro,wmalossless,ac3,eac3,'dsd_*','pcm_*' \
		--enable-parser=mpegaudio,aac,aac_latm,flac,opus,vorbis,ac3,png,mjpeg --enable-bsf=aac_adtstoasc \
		--enable-filter=abuffer,abuffersink,anull,aresample,aformat,atempo,volume
	  grep -q "^#define CONFIG_HTTPS_PROTOCOL 1" config_components.h
	  make -j"$J"; make install ) > "$B/ffmpeg.log" 2>&1 || { tail -30 "$B/ffmpeg.log"; exit 1; }
	grep -q "^License: LGPL version 3" "$B/ffmpeg.log" || { echo "!! ffmpeg is not LGPL 3" >&2; exit 1; }
	cp "$B/src/ffmpeg-6.1/COPYING.LGPLv3" "$B/src/ffmpeg-6.1/COPYING.GPLv3" "$OUT/licenses/"
	echo "built ffmpeg"
}

sqlite() {
	local z=sqlite-amalgamation-3550000
	[ -s "$DL/$z.zip" ] || curl -sSfL -o "$DL/$z.zip" "https://sqlite.org/2026/$z.zip"
	echo "c3408626159420e3096ff78825648787eb92e3e1250ecbae1ea096cfeb1fd782  $DL/$z.zip" | sha256sum -c --quiet -
	unzip -q -d "$B" "$DL/$z.zip"
	"$CC" -O2 -fPIC -shared -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION "$PAGE" -Wl,-soname,libsqlite3.so \
		-o "$OUT/lib/libsqlite3.so" "$B/$z/sqlite3.c"
	cp "$B/$z/sqlite3.h" "$OUT/include/"
	echo "built sqlite"
}

TTF_SHA=0b2bf1e7b6568adbdbc9bb924643f79d9dedafe061fa1ed687d1d9ac4e453bfd
for p in ${@:-sdl curl ffmpeg sqlite}; do case $p in sdl) sdl;; curl) curl_;; ffmpeg) ffmpeg;; sqlite) sqlite;; *) echo "unknown: $p"; exit 2;; esac; done
for f in "$OUT"/lib/*.so "$OUT/bin/curl"; do
	[ -e "$f" ] || continue
	"$TC/llvm-readelf" -lW "$f" | awk '$1=="LOAD" && $NF!="0x4000"{bad=1} END{exit bad}' || { echo "!! not 16 KB aligned: $f" >&2; exit 1; }
done
echo "deps ready: $OUT"
