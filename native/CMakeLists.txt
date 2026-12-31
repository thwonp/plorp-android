# libmain.so (the plorpOS launcher), libdiatom.so, libmuse.so and libvideo.so.
# PD_STANDIN (main, diatom, muse; ;-separated): build native/standin's instead. p8: native/standin/p8.c as PICO-8's core.
# PD_OTA_URL: a test server for Check for Updates, never in a release.
# PD_PICO8: external/pico8-native-libretro's core. PD_DEBUG: with the hooks VideoTest needs. PD_DEPS: tools/build-deps.sh's output. PD_PRIVATE: a folder with ss_creds.h.
cmake_minimum_required(VERSION 3.22)
project(plorp C CXX)
set(CMAKE_C_STANDARD 11)
set(EXT ${CMAKE_CURRENT_SOURCE_DIR}/../external)
set(P ${EXT}/plorpOS)
set(INC ${CMAKE_CURRENT_SOURCE_DIR}/include)
link_directories(${PD_DEPS}/lib)
add_link_options(-Wl,-z,max-page-size=16384 -Wl,--no-undefined)

# ---- the launcher ----
if(EXISTS ${P}/src/platform_android.c AND NOT "main" IN_LIST PD_STANDIN)
	file(GLOB LSRC CONFIGURE_DEPENDS ${P}/src/*.c)
	list(FILTER LSRC EXCLUDE REGEX "/platform_[^/]*\\.c$")
	list(APPEND LSRC ${P}/src/platform_android.c)
	set(T ${P}/third_party)
	set(LVEND ${T}/libchdr/unity.c ${T}/libchdr/src/libchdr_codec_avhuff.c ${T}/rcheevos/src/rc_compat.c
		${T}/rcheevos/src/rhash/hash.c ${T}/rcheevos/src/rhash/hash_disc.c ${T}/rcheevos/src/rhash/hash_rom.c
		${T}/rcheevos/src/rhash/cdreader.c ${T}/rcheevos/src/rhash/md5.c ${T}/qrcodegen/qrcodegen.c)
	add_library(vend STATIC ${LVEND})
	target_compile_options(vend PRIVATE -w)
	target_include_directories(vend PRIVATE ${T}/rcheevos/include ${T}/libchdr/include ${T}/qrcodegen
		${T}/libchdr/deps/lzma-26.02/include ${T}/libchdr/deps/miniz-3.1.2 ${T}/libchdr/deps/zstd-1.5.7)
	target_compile_definitions(vend PRIVATE _GNU_SOURCE RC_NO_THREADS RC_HASH_NO_ENCRYPTED RC_HASH_NO_ZIP)
	add_library(main SHARED ${LSRC} bridge/pd_bridge.c bridge/hid_stub.c)
	target_compile_definitions(main PRIVATE RC_HASH_NO_ENCRYPTED RC_HASH_NO_ZIP)
	target_include_directories(main PRIVATE ${T}/rcheevos/include ${T}/libchdr/include ${T}/qrcodegen ${PD_PRIVATE})
	target_link_libraries(main PRIVATE vend)
else()
	add_library(main SHARED standin/main.c bridge/pd_bridge.c bridge/hid_stub.c)
endif()
target_compile_definitions(main PRIVATE _GNU_SOURCE PLATFORM_ANDROID TORTOS_VERSION="${PD_VERSION}")
# Check for Updates: src/ota.h. A debug build has it with a test server alone.
if(PD_OTA_URL)
	target_compile_definitions(main PRIVATE PD_OTA OTA_TEST_URL="${PD_OTA_URL}")
elseif(NOT PD_DEBUG)
	target_compile_definitions(main PRIVATE PD_OTA)
endif()
target_include_directories(main PRIVATE ${INC} ${P}/src ${EXT}/diatom/include ${PD_DEPS}/include ${PD_DEPS}/include/SDL2)
target_link_libraries(main PRIVATE SDL2 SDL2_image SDL2_ttf EGL GLESv2 m dl log)

# ---- diatom ----
if(EXISTS ${EXT}/diatom/android/CMakeLists.txt AND NOT "diatom" IN_LIST PD_STANDIN)
	add_subdirectory(${EXT}/diatom/android diatom)
else()
	add_library(diatom SHARED standin/diatom.c)
endif()
target_sources(diatom PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/bridge/pd_game.c ${CMAKE_CURRENT_SOURCE_DIR}/bridge/pd_pvr.c)
target_include_directories(diatom PRIVATE ${INC})
target_link_libraries(diatom PRIVATE android log)

# ---- the video player: plorpOS's, with SDL and the device answered here ----
add_library(video SHARED video/pd_video.c video/pd_sdl.c ${P}/src/abswap.c
	${P}/src/video/player.c ${P}/src/video/session.c ${P}/src/video/osd.c ${P}/src/video/turn.c)
target_compile_definitions(video PRIVATE _GNU_SOURCE PLATFORM_ANDROID $<$<BOOL:${PD_DEBUG}>:PD_DEBUG>)
target_include_directories(video PRIVATE ${INC} ${CMAKE_CURRENT_SOURCE_DIR}/bridge ${P}/src ${EXT}/diatom/include
	${PD_DEPS}/include ${PD_DEPS}/include/SDL2)
target_link_libraries(video PRIVATE mpv EGL android log m)

# ---- Muse ----
file(GLOB MSRC CONFIGURE_DEPENDS muse/*.c)
if(MSRC AND NOT "muse" IN_LIST PD_STANDIN)
	file(GLOB MCORE CONFIGURE_DEPENDS ${P}/src/muse/*.c)
	add_library(muse SHARED ${MSRC} ${MCORE})
	target_link_libraries(muse PRIVATE avformat avcodec avfilter swresample avutil aaudio log m)
else()
	add_library(muse SHARED standin/muse.c)
endif()
target_compile_definitions(muse PRIVATE _GNU_SOURCE PLATFORM_ANDROID TORTOS_VERSION="${PD_VERSION}")
target_include_directories(muse PRIVATE ${INC} ${P}/src/muse ${P}/src ${PD_DEPS}/include)

# ---- native PICO-8's core, when its repo is there. Its other half, the shim, is glibc's: app/build.gradle ----
if("p8" IN_LIST PD_STANDIN)
	add_library(pico8_native_libretro SHARED standin/p8.c)
	target_include_directories(pico8_native_libretro PRIVATE ${EXT}/diatom/src)
elseif(PD_PICO8)
	add_library(pico8_native_libretro SHARED ${EXT}/pico8-native-libretro/src/core.c)
	target_compile_definitions(pico8_native_libretro PRIVATE _GNU_SOURCE)
	target_compile_options(pico8_native_libretro PRIVATE -Wall -Wextra -fvisibility=hidden)
	target_link_libraries(pico8_native_libretro PRIVATE dl)
endif()
