#!/bin/bash
# Third-party native libraries for arm64 Android, from pinned upstream sources.
#   build-deps.sh [sdl] [curl] [ffmpeg] [sqlite] [video] [pico8]     default: all
# Runs on the build host (needs ANDROID_NDK_HOME and cmake, which tools/desk.sh sets).
# Result: ~/plorp/deps/arm64/{include,lib,bin,licenses}. FFmpeg is LGPL 3 and
# linked dynamically; Mbed TLS is static inside libavformat.so and curl.
# The video player has an FFmpeg of its own, inside libmpv.so.
# pico8: what native PICO-8 runs on, a glibc and an SDL2 of its own, in arm64/pico8/{lib,licenses,sysroot}.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
: "${ANDROID_NDK_HOME:?}"
BASE=${PD_DEPS:-$HOME/plorp/deps}; OUT=$BASE/arm64; DL=$BASE/dl
B=$BASE/build/$(date +%Y%m%d-%H%M%S); J=${J:-12}; API=29
mkdir -p "$DL" "$B" "$OUT"/{include,lib,bin,licenses}
TC=$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin
CC=$TC/aarch64-linux-android$API-clang
PAGE=-Wl,-z,max-page-size=16384

get() { # file sha256 url [second url]
	[ -s "$DL/$1" ] || { { curl -sSfL --max-time 600 -o "$DL/$1.part" "$3" || curl -sSfL --max-time 600 -o "$DL/$1.part" "${4:-$3}"; } &&
		mv "$DL/$1.part" "$DL/$1"; }
	echo "$2  $DL/$1" | sha256sum -c --quiet -
}
fetch() { # as get, and unpacked
	get "$@"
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

# The video player's libmpv.so: mpv and all under it, FFmpeg included, static in one library, LGPL or freer.
# Versions, checksums and FFmpeg's lists are those of external/plorpOS/mk/build-video-libs.sh: change them there
# first. More here: MediaCodec, AAudio, and the picture straight from the decoder to GL (android-media-ndk).
video() {
	local V=$B/video S=$B/src GH=https://github.com
	mkdir -p "$V/lib/pkgconfig" "$V/include"
	fetch meson-1.9.1.tar.gz 4e076606f2afff7881d195574bddcd8d89286f35a17b4977a216f535dc0c74ac \
		$GH/mesonbuild/meson/releases/download/1.9.1/meson-1.9.1.tar.gz
	fetch mbedtls-3.6.8.tar.bz2 bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b \
		$GH/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.8/mbedtls-3.6.8.tar.bz2
	fetch dav1d-1.5.5.tar.xz ca96b1d0ba3f01f55de7231d775892b64994ba061aaeeaaa4f662a390b3abf9e \
		https://downloads.videolan.org/pub/videolan/dav1d/1.5.5/dav1d-1.5.5.tar.xz
	fetch freetype-2.13.3.tar.xz 0550350666d427c74daeb85d5ac7bb353acba5f76956395995311a9c6f063289 \
		https://download.savannah.gnu.org/releases/freetype/freetype-2.13.3.tar.xz
	fetch fribidi-1.0.16.tar.xz 1b1cde5b235d40479e91be2f0e88a309e3214c8ab470ec8a2744d82a5a9ea05c \
		$GH/fribidi/fribidi/releases/download/v1.0.16/fribidi-1.0.16.tar.xz
	fetch harfbuzz-10.4.0.tar.xz 480b6d25014169300669aa1fc39fb356c142d5028324ea52b3a27648b9beaad8 \
		$GH/harfbuzz/harfbuzz/releases/download/10.4.0/harfbuzz-10.4.0.tar.xz
	fetch libass-0.17.5.tar.xz 2dca25c0e0c837ddf00b52011b3f82cac1e4ddd3ad018227806b0c2288864acc \
		$GH/libass/libass/releases/download/0.17.5/libass-0.17.5.tar.xz
	fetch ffmpeg-8.1.4.tar.xz 8155bdaf6640bfcec206d543a152832d1737a225eb64edf7d9e4f912f0f04bac \
		https://ffmpeg.org/releases/ffmpeg-8.1.4.tar.xz
	fetch libplacebo-7.387.0.tar.gz 3bf5d72786682c194387c33d563872f6bfe202a9816f9dde6535a31a9b2e0d74 \
		https://code.videolan.org/videolan/libplacebo/-/archive/v7.387.0/libplacebo-v7.387.0.tar.gz
	fetch fast_float-8.0.2.tar.gz e14a33089712b681d74d94e2a11362643bd7d769ae8f7e7caefe955f57f7eacd \
		$GH/fastfloat/fast_float/archive/refs/tags/v8.0.2.tar.gz
	fetch Vulkan-Headers-1.4.309.tar.gz 437925ada160d86ed763d29dcb9318c1bb0d024d7deaf77bc7c170b8eb6b6f10 \
		$GH/KhronosGroup/Vulkan-Headers/archive/refs/tags/v1.4.309.tar.gz
	fetch mpv-0.42.0.tar.gz bcfebbfa2b65a6d88dc97ea18117831072373e38b5785a2afb874ed4df5070dd \
		$GH/mpv-player/mpv/archive/refs/tags/v0.42.0.tar.gz

	local CF="-O2 -fPIC -ffunction-sections -fdata-sections"
	cat > "$B/cross.ini" <<-I
	[binaries]
	c = '$CC'
	cpp = '$CC++'
	ar = '$TC/llvm-ar'
	strip = '$TC/llvm-strip'
	pkg-config = 'pkg-config'
	[built-in options]
	c_args = ['-ffunction-sections', '-fdata-sections', '-I$V/include']
	cpp_args = ['-ffunction-sections', '-fdata-sections', '-I$V/include']
	c_link_args = ['-L$V/lib']
	cpp_link_args = ['-L$V/lib']
	[host_machine]
	system = 'android'
	cpu_family = 'aarch64'
	cpu = 'aarch64'
	endian = 'little'
	I
	# zlib is Android's own.
	printf 'Name: zlib\nDescription: zlib\nVersion: 1.2.11\nLibs: -lz\n' > "$V/lib/pkgconfig/zlib.pc"
	export PKG_CONFIG_LIBDIR=$V/lib/pkgconfig
	step() { # name command...: its output to a log, shown when it fails
		local n=$1 rc; shift
		set +e; ( set -e; "$@" ) > "$B/video-$n.log" 2>&1; rc=$?; set -e
		[ $rc = 0 ] || { tail -40 "$B/video-$n.log"; echo "!! $n failed, log $B/video-$n.log" >&2; exit 1; }
		echo "built $n (video)"
	}
	mes() { # folder options...
		cd "$S/$1"; shift
		python3 "$S/meson-1.9.1/meson.py" setup b --cross-file "$B/cross.ini" --prefix "$V" --libdir lib \
			--buildtype release -Doptimization=2 --default-library static --wrap-mode nofallback "$@"
		ninja -C b -j"$J" install
	}
	v_mbedtls() {
		cmake -G Ninja -S "$S/mbedtls-3.6.8" -B "$B/v-mbedtls" -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
			-DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-$API -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="$CF" \
			-DCMAKE_INSTALL_PREFIX="$V" -DENABLE_PROGRAMS=OFF -DENABLE_TESTING=OFF -DGEN_FILES=OFF -DUSE_SHARED_MBEDTLS_LIBRARY=OFF
		cmake --build "$B/v-mbedtls" -j"$J"; cmake --install "$B/v-mbedtls"
	}
	v_ffmpeg() {
		cd "$S/ffmpeg-8.1.4"
		patch -s -p1 < "$HERE/ffmpeg-mediacodec.patch"
		./configure --enable-cross-compile --arch=aarch64 --target-os=android --prefix="$V" \
			--cc="$CC" --cxx="$CC++" --ar="$TC/llvm-ar" --nm="$TC/llvm-nm" --ranlib="$TC/llvm-ranlib" --strip="$TC/llvm-strip" \
			--pkg-config=pkg-config --pkg-config-flags=--static \
			--enable-static --disable-shared --enable-pic --disable-programs --disable-doc --disable-debug \
			--disable-autodetect --disable-avdevice --enable-version3 --enable-mbedtls --enable-zlib --enable-libdav1d \
			--enable-jni --enable-mediacodec \
			--extra-cflags="-ffunction-sections -fdata-sections -I$V/include" --extra-ldflags="-L$V/lib" \
			--disable-everything --enable-network \
			--enable-protocol=file,http,https,tcp,tls,httpproxy,hls,crypto,data,udp \
			--enable-demuxer=matroska,mov,avi,mpegts,mpegps,hls,aac,ac3,eac3,dts,mp3,flac,ogg,wav,srt,ass,webvtt,sup,h264,hevc,m4v,mpegvideo \
			--enable-decoder=h264,hevc,mpeg4,mpeg2video,mpegvideo,mpeg1video,vp9,libdav1d,aac,aac_latm,ac3,eac3,dca,mp3,mp3float,mp2float,opus,vorbis,flac,pcm_s16le,pcm_s16be,pcm_s24le,pcm_s24be,pcm_s32le,pcm_f32le,pcm_u8,pcm_bluray,pcm_dvd,srt,subrip,ass,ssa,text,webvtt,movtext,pgssub \
			--enable-decoder=h264_mediacodec,hevc_mediacodec,vp9_mediacodec,av1_mediacodec \
			--enable-parser=h264,hevc,mpeg4video,mpegvideo,vp9,av1,aac,aac_latm,ac3,dca,mpegaudio,opus,vorbis,flac \
			--enable-bsf=h264_mp4toannexb,hevc_mp4toannexb,aac_adtstoasc,extract_extradata,vp9_superframe_split,av1_frame_merge,null \
			--enable-filter=buffer,buffersink,abuffer,abuffersink,scale,format,aformat,aresample,yadif,bwdif,transpose,hflip,vflip,rotate,null,anull
		grep -q '^#define FFMPEG_LICENSE "LGPL version 3 or later"' config.h
		grep -q '^#define CONFIG_HEVC_MEDIACODEC_DECODER 1' config_components.h
		make -j"$J" install
	}
	v_libplacebo() { # mpv will not build without it; the tarball leaves two header-only submodules out
		local t=$S/libplacebo-v7.387.0/3rdparty
		rm -rf "$t/fast_float" "$t/Vulkan-Headers"
		ln -s "$S/fast_float-8.0.2" "$t/fast_float"; ln -s "$S/Vulkan-Headers-1.4.309" "$t/Vulkan-Headers"
		mes libplacebo-v7.387.0 -Dvulkan=disabled -Dopengl=disabled -Dd3d11=disabled -Dglslang=disabled -Dshaderc=disabled \
			-Dlcms=disabled -Ddovi=disabled -Dlibdovi=disabled -Dunwind=disabled -Dxxhash=disabled -Ddemos=false -Dtests=false
	}
	v_link() { # only mpv's own names are to be seen outside, the one that hands FFmpeg the Java VM, and our patch's
		printf '{ global: mpv_*; av_jni_set_java_vm; plorp_decoder_hook; local: *; };\n' > "$B/libmpv.map"
		"$CC++" -shared -static-libstdc++ -o "$B/libmpv.so" -Wl,-soname,libmpv.so -Wl,--version-script="$B/libmpv.map" \
			-Wl,--gc-sections -Wl,--no-undefined "$PAGE" -Wl,-u,av_jni_set_java_vm -Wl,--whole-archive "$V/lib/libmpv.a" -Wl,--no-whole-archive \
			$(pkg-config --static --libs mpv | tr ' ' '\n' | grep -v -e '^-lmpv$' -e '^-lstdc++$' -e '^-pthread$' -e '^-lpthread$' | tr '\n' ' ')
	}
	step mbedtls v_mbedtls
	step dav1d mes dav1d-1.5.5 -Denable_tools=false -Denable_tests=false
	step freetype mes freetype-2.13.3 -Dzlib=system -Dbzip2=disabled -Dpng=disabled -Dharfbuzz=disabled -Dbrotli=disabled
	step fribidi mes fribidi-1.0.16 -Ddocs=false -Dbin=false -Dtests=false
	step harfbuzz mes harfbuzz-10.4.0 -Dauto_features=disabled -Dtests=disabled -Ddocs=disabled -Dutilities=disabled
	step libass mes libass-0.17.5 -Dauto_features=disabled -Drequire-system-font-provider=false -Dasm=enabled
	step ffmpeg v_ffmpeg
	step libplacebo v_libplacebo
	# As plorpOS: a subtitle track turned on reads from 1 s back, not 10 (6 s of standing still over Wi-Fi).
	sed -i 's/^            pts -= 10\.0;$/            pts -= 1.0;/' "$S/mpv-0.42.0/player/loadfile.c"
	grep -q '^            pts -= 1\.0;$' "$S/mpv-0.42.0/player/loadfile.c" || { echo "!! mpv: the line to change is gone" >&2; exit 1; }
	step mpv mes mpv-0.42.0 -Dauto_features=disabled -Dgpl=false -Dcplayer=false -Dlibmpv=true -Dbuild-date=false \
		-Dgl=enabled -Dplain-gl=enabled -Degl-android=enabled -Dandroid-media-ndk=enabled -Daaudio=enabled -Dzlib=enabled -Diconv=enabled
	step link v_link
	cp "$B/libmpv.so" "$OUT/lib/"; mkdir -p "$OUT/include/mpv"; cp "$V"/include/mpv/*.h "$OUT/include/mpv/"
	l() { cp "$S/$1" "$OUT/licenses/$2"; }
	l ffmpeg-8.1.4/COPYING.LGPLv3 COPYING.LGPLv3; l ffmpeg-8.1.4/COPYING.GPLv3 COPYING.GPLv3
	l mpv-0.42.0/LICENSE.LGPL COPYING.LGPLv2.1; l mpv-0.42.0/Copyright mpv-Copyright.txt
	l dav1d-1.5.5/COPYING dav1d.txt; l harfbuzz-10.4.0/COPYING HarfBuzz.txt; l libass-0.17.5/COPYING libass.txt
	l freetype-2.13.3/docs/FTL.TXT FreeType-FTL.txt; l mbedtls-3.6.8/LICENSE MbedTLS.txt; l fast_float-8.0.2/LICENSE-MIT fast_float.txt
	unset PKG_CONFIG_LIBDIR
}

# Debian 11's glibc 2.31: new enough for PICO-8 (2.29), older than two calls Android refuses (rseq 2.35, clone3 2.34).
# The APK's files get lib*.so names: the loader goes by SONAME. docs/pico8-licenses.md names the sources.
pico8() {
	local N=$B/pico8 S=$B/pico8/sysroot D=pool/main l t so
	mkdir -p "$S" "$N/lib" "$N/licenses"
	deb() { # path sha256
		get "${1##*/}" "$2" "http://deb.debian.org/debian/$D/$1" "https://snapshot.debian.org/archive/debian/20240901T000000Z/$D/$1"
		dpkg-deb -x "$DL/${1##*/}" "$S"
	}
	deb g/glibc/libc6_2.31-13+deb11u11_arm64.deb baaa9aa184e2f21738c5819055e6740cc5b22f198e3f416e33f82b40ff6933d8
	deb g/glibc/libc6-dev_2.31-13+deb11u11_arm64.deb 28d478134722dcd4b0bd2045a199301d18713bf95947b9fce66634e7aeacab2e
	deb g/gcc-10/libgcc-10-dev_10.2.1-6_arm64.deb 80fc73d339ada2e194175afe83cd89014565242153b6e3c2128849d8817da367
	deb g/gcc-10/libgcc-s1_10.2.1-6_arm64.deb e2fcdb378d3c1ad1bcb64d4fb6b37aab44011152beca12a4944f435a2582df1f
	deb l/linux/linux-libc-dev_5.10.223-1_arm64.deb 8b6374a64412d33eac61d74f77b8f932da4b8a707ea8a614791e2a35b8917618
	# -dev's links are absolute: into the sysroot, and so that it can move
	find "$S" -type l | while read -r l; do t=$(readlink "$l"); case $t in /*) ln -srfn "$S$t" "$l";; esac; done

	# Nothing but the dummy drivers: the shim takes picture and sound, and gives the buttons.
	get SDL2-2.32.10.tar.gz 5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165 \
		https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz
	mkdir -p "$B/p8src"; tar -C "$B/p8src" -xf "$DL/SDL2-2.32.10.tar.gz"
	{ P8_SYSROOT=$S P8_CLANG=$TC cmake -G Ninja -S "$B/p8src/SDL2-2.32.10" -B "$B/p8sdl" -DCMAKE_TOOLCHAIN_FILE="$HERE/pico8/toolchain.cmake" \
		-DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$S/usr" -DCMAKE_INSTALL_LIBDIR=lib -DSDL_STATIC=OFF -DSDL_TEST=OFF \
		-DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_KMSDRM=OFF -DSDL_OPENGL=OFF -DSDL_OPENGLES=OFF -DSDL_VULKAN=OFF \
		-DSDL_ALSA=OFF -DSDL_PULSEAUDIO=OFF -DSDL_PIPEWIRE=OFF -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_OSS=OFF \
		-DSDL_DUMMYVIDEO=ON -DSDL_DUMMYAUDIO=ON -DSDL_OFFSCREEN=OFF -DSDL_LIBUDEV=OFF -DSDL_DBUS=OFF -DSDL_IBUS=OFF \
		-DSDL_HIDAPI=OFF -DSDL_JOYSTICK=OFF -DSDL_HAPTIC=OFF -DSDL_SENSOR=OFF &&
	  P8_SYSROOT=$S P8_CLANG=$TC cmake --build "$B/p8sdl" -j"$J" && cmake --install "$B/p8sdl"; } > "$B/pico8-sdl.log" 2>&1 ||
		{ tail -30 "$B/pico8-sdl.log"; exit 1; }

	t=$S/lib/aarch64-linux-gnu
	cp -L "$t/ld-linux-aarch64.so.1" "$N/lib/libp8ld.so"
	cp -L "$t/libc.so.6" "$N/lib/libp8c.so"; cp -L "$t/libm.so.6" "$N/lib/libp8m.so"; cp -L "$t/libdl.so.2" "$N/lib/libp8dl.so"
	python3 "$HERE/pico8/patch-glibc.py" "$t/libpthread.so.0" "$N/lib/libp8pthread.so" 3
	"$TC/llvm-strip" --strip-unneeded -o "$N/lib/libp8sdl.so" "$S/usr/lib/libSDL2-2.0.so.0"
	"$TC/clang" --target=aarch64-linux-gnu --sysroot="$S" -fuse-ld=lld -O2 -Wall -Wextra -Werror -shared -fPIC -s \
		-o "$N/lib/libp8sys.so" "$HERE/pico8/sys.c"
	"$CC" -O2 -Wall -Wextra -Werror -pie -s "$PAGE" -o "$N/lib/libp8wget.so" "$HERE/pico8/wget.c"
	# The loader matches these names to what PICO-8 asks for.
	for so in ld:ld-linux-aarch64.so.1 c:libc.so.6 m:libm.so.6 dl:libdl.so.2 pthread:libpthread.so.0 sdl:libSDL2-2.0.so.0; do
		"$TC/llvm-readelf" -d "$N/lib/libp8${so%%:*}.so" | grep -qF "soname: [${so#*:}]" || { echo "!! libp8${so%%:*}.so is not ${so#*:}" >&2; exit 1; }
	done
	cp "$S/usr/share/doc/libc6/copyright" "$N/licenses/glibc-copyright.txt"
	[ ! -e "$OUT/pico8" ] || mv "$OUT/pico8" "$B/pico8-before"
	mv "$N" "$OUT/pico8"
	echo "built pico8"
}

TTF_SHA=0b2bf1e7b6568adbdbc9bb924643f79d9dedafe061fa1ed687d1d9ac4e453bfd
for p in ${@:-sdl curl ffmpeg sqlite video pico8}; do case $p in sdl) sdl;; curl) curl_;; ffmpeg) ffmpeg;; sqlite) sqlite;; video) video;; pico8) pico8;; *) echo "unknown: $p"; exit 2;; esac; done
for f in "$OUT"/lib/*.so "$OUT/bin/curl" "$OUT"/pico8/lib/*.so; do
	[ -e "$f" ] || continue
	"$TC/llvm-readelf" -lW "$f" | awk '$1=="LOAD" && $NF!="0x4000" && $NF!="0x10000"{bad=1} END{exit bad}' || { echo "!! not 16 KB aligned: $f" >&2; exit 1; }
done
echo "deps ready: $OUT"
