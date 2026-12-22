# plorp architecture

plorpOS as an Android app (arm64, minSdk 29, no root, not for Google Play).
Package `com.plorp.android`. plorpOS (launcher, Muse) and diatom (libretro
frontend) are submodules in `external/`; this repo holds everything Android.

## Processes

| Process | What runs | Native library |
|---|---|---|
| main | `MainActivity` (SDLActivity): the plorpOS launcher | `libmain.so` |
| `:game` | `GameService`, a bound service: the resident diatom | `libdiatom.so` |
| `:muse` | `MuseService`, a foreground media service: Muse | `libmuse.so` |

A crash in a core ends `:game` only. The launcher sees the socket close, as on Linux.

## Screen

One activity, two surfaces. `MainActivity` owns SDL's SurfaceView (menus) and a
second SurfaceView for the game. The game's `Surface` goes to `:game` over
Binder; diatom draws to it with EGL. Opening the in-game menu changes which
surface is on top. No activity switch. Goal: under 100 ms, press to first frame.

## Input

`MainActivity` gets every key and motion event. SDL feeds the launcher. The same
state is written to a shared page (`run/input.shm`) that diatom's port polls.

    struct pd_input {            /* native/include/pd_shm.h */
        uint32_t magic, version;
        _Atomic uint32_t seq;    /* bumped after each write */
        _Atomic uint32_t buttons;/* DIATOM_BTN_* bits */
        _Atomic int16_t lx, ly, rx, ry;
        _Atomic uint32_t pointer;/* bit31 down, bits 16-30 x, 0-14 y; 15 bit, of the game surface */
        _Atomic uint32_t focus;  /* 1 when the game owns input */
    };

## Files

| What | Where |
|---|---|
| Card root (`Roms/`, `Bios/`, `Saves/`, `Music/`, ...) | `/storage/emulated/0/plorp` (needs All files access) |
| Private root `PD_FILES` | `/data/data/com.plorp.android/files` |
| Resources, unpacked from assets per version | `PD_FILES/res` |
| Downloaded cores (mode 0444) | `PD_FILES/cores` |
| Sockets and temp files (`/tmp` on Linux) | `PD_FILES/run` |
| Installed-app list and icons | `PD_FILES/apps` |
| Settings db, userdata, caches, logs | `PD_FILES/userdata` |
| Save states, their previews, the resume states | `States/<system>` on the card root: they outlive the app |

`PLAT_TMP` is a compile-time string literal, `"/tmp"` by default and
`PD_FILES/run` here, so `PLAT_TMP "/muse.sock"` works everywhere. Sockets keep
their Linux names: `diatom.sock`, `muse.sock`.

`curl` ships as `libcurlbin.so` in the native library folder: the only place an
app may execute a file from. CA certificates: `PD_FILES/res/cacert.pem`.

## Launcher to Android

C calls `native/include/pd_bridge.h`; it forwards to static methods on
`com.plorp.android.Bridge`.

## Macros

`PLATFORM_ANDROID` in plorpOS and diatom. It is not combined with
`PLATFORM_H700`. Shared-code changes must leave every other port's build as is.

## Cores

`cores/manifest.tsv` pins each core: id, file, version, url, size, sha256,
license, source url and commit. The app downloads to a temp file, checks size
and SHA-256, marks it read-only, then renames it into `PD_FILES/cores`.
