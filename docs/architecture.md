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
| `:video` | `VideoService`, a bound service, a new process for each play: plorpOS's video player | `libvideo.so`, `libmpv.so` |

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

`run/video.shm` is a second such page, for the video player: a reader takes
the presses, so the two cannot share one.

## Native PICO-8

The player's `pico8_64` is a glibc program in app data, which an app may map but not
start. So the core starts glibc's loader from the native library folder, and that loads
the rest: `Pico8.java` has the line, `tools/build-deps.sh pico8` the files,
[pico8-licenses.md](pico8-licenses.md) what they are. PICO-8 is a child of `:game` and
ends with it. Its `wget` is a link to `libp8wget.so`, made anew at each start because
an install moves that folder.

## Video

One `:video` process plays one file, then ends, as plorpOS runs a child. The
player is `src/video/` of plorpOS, its `main` on a thread; `native/video/`
answers the few SDL calls it makes (`pd_sdl.c`, over EGL) and the pad and
sound questions (`pd_video.c`). The launcher starts it with a session file and
reads its status file, as on Linux (`pd_video_*` in `pd_bridge.h`).

- Picture: MediaCodec to a GL texture without a copy, the CPU where the device
  has no decoder. Sound: AAudio.
- The lists, menus, servers and downloads are plorpOS's own (`src/vid*.c`), in
  the launcher. `vidcaps.c` asks Android's codec list what the device takes.
- Muse has an FFmpeg of its own (shared libraries); the player's is another,
  patched, inside `libmpv.so` ([video-licenses.md](video-licenses.md)).
- Screen: a layer over the menus and the game's (`VideoLink`).
- Hidden, or plorp in the background: paused, and it stays so. The same when
  another app takes the audio focus or the headset is pulled.
- Menu held, three fingers or a pinch: the launcher's own screen over the paused
  video (`plat_run_video`). Its first frame lowers the player's surface; a black
  one lies under a video, for the gap between two plays.
- One finger goes to the player as `pointer` in `video.shm`: 0 once a second
  finger comes, so that a gesture is not also a tap.
- Downloads are a thread of the launcher and a `curl`. Behind Home they go on
  until Android freezes or ends plorp; a journal beside the part
  (`Videos/.parts/*.idx`) says which bytes count, and the next start goes on there.
  They leave 1 GB of the device's storage free.
- plorp dies: the player writes its place and ends, by force after 3 s. The
  player dies: the launcher gets -1 and the place in the status file.
- MediaCodec hangs (a damaged place on the T618), and mpv and every button with
  it: after 3 s, or 1 s once a button is pressed, `tools/ffmpeg-mediacodec.patch`
  gives it up and mpv goes on from the same place on the CPU. So it does when
  MediaCodec takes 64 packets and gives no picture for them. If the call itself never comes back,
  a thread of the player's own (`watch_control`) ends the process: B and Quit
  after 1.5 s, else after 6 s, and the launcher starts it again with `soft=1`.

## Files

| What | Where |
|---|---|
| Card root (`Roms/`, `Bios/`, `Saves/`, `Music/`, `Videos/`, ...) | the path in `PD_FILES/folder`, or `/storage/emulated/0/plorp` (needs All files access). A change restarts every process |
| Private root `PD_FILES` | `/data/data/com.plorp.android/files` |
| Resources, unpacked from assets per version | `PD_FILES/res` |
| Downloaded cores (mode 0444) | `PD_FILES/cores` |
| Sockets and temp files (`/tmp` on Linux) | `PD_FILES/run` |
| Installed-app list and icons | `PD_FILES/apps` |
| Settings db, userdata, caches, logs | `PD_FILES/userdata` |
| Save states, their previews, the resume states | `.userdata/shared/.tortos/<system>` on the card root, as on plorpOS: they outlive the app |

`PLAT_TMP` is a compile-time string literal, `"/tmp"` by default and
`PD_FILES/run` here, so `PLAT_TMP "/muse.sock"` works everywhere. Sockets keep
their Linux names: `diatom.sock`, `muse.sock`.

`curl` ships as `libcurlbin.so` in the native library folder: the only place an
app may execute a file from. CA certificates: `PD_FILES/res/cacert.pem`.

## Updates

`ota.c` asks for the release marked Latest, downloads `plorp-v<version>.apk` to `PD_FILES/run`
and compares it with the size and SHA-256 in GitHub's answer. `Update.java` then checks the
package, a higher versionCode and the signing key, and opens Android's installer on it as a
`content://` address. The file goes when the player is back, or at the next start.

- Android can end plorp when the player allows it to install apps: `plorp-update.kept` lets
  the next start go on with the same download.
- After the update Android does not let plorp start itself, not even as the home app (seen on
  Android 12), so plorp says before how to get back.
- Where updates come from is built in, never read from the device.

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

The APK carries `cores/arqn64-shaders/`, ready-made N64 shaders for PowerVR GE8300, and unpacks them to
`PD_FILES/cores/arqn64-shaders`. They fit one core version: `mk/n64-packs/README.md` in plorpOS.
