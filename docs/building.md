# Building

Copy `tools/lab.env.example` to `tools/lab.env` first. With no `PD_HOST` in it this
machine builds; with one, a Windows machine's WSL does, over ssh (`tools/desk.sh`).
Either way the tools are in `~/plorp/tools`: `sdk` (platform 34, build-tools 34.0.0,
CMake 3.22.1, NDK 28.2.13676358) and `jdk/jdk-17.0.21.1+2`. `PD_WHO` names your
source tree under `~/plorp/work` and your device lease.

    PD_WHO=me tools/desk.sh sync
    PD_WHO=me tools/desk.sh sh 'bash tools/build-deps.sh'   # once: SDL2, curl, FFmpeg, SQLite, mpv, PICO-8's glibc
    PD_WHO=me tools/build-apk.sh                            # build/plorp-debug.apk
    PD_WHO=me tools/install.sh one35                        # takes the lease, keeps app data
    PD_WHO=me tools/push-cores.sh one35                     # cores of the `cores` tree, for tests

Cores are built apart from the APK, in the host tree `cores`:

    PD_WHO=cores tools/desk.sh sync
    PD_WHO=cores tools/desk.sh sh 'cores/build.sh fceumm'   # ids: cores/cores.tsv

- `tools/build-deps.sh` pins every version and checksum. FFmpeg is LGPL 3 and a
  separate shared library, Mbed TLS is inside it and inside curl. The video
  player's `libmpv.so` (LGPL 3) is one library with an FFmpeg of its own, patched by
  `tools/ffmpeg-mediacodec.patch`; building it needs `python3` and `pkg-config`.
  `tools/build-deps.sh video` rebuilds it alone.
- `tools/build-deps.sh pico8` makes what native PICO-8 runs on: glibc from Debian 11's
  packages, changed by `tools/pico8/patch-glibc.py`, an SDL2 for it, and `tools/pico8`'s
  own two small programs. It needs `dpkg-deb` and `python3`. The APK has them only when it
  has the core.
- **Native PICO-8's core** is a repo of its own, not published yet, so not a submodule: clone it
  to `external/pico8-native-libretro`, which git ignores, and check out the commit it is tested at:

      P8CORE=b2858a9007b17eca6b49778b5174639657f06da1

  A plain build takes the clone as it is; `--committed` takes this commit, so change the line with
  each new one. Core and shim come from the same tree, and must: they share the save states' format.
  Any other shim, glibc, SDL2 or PICO-8 makes the states players have unusable. Without the clone
  the build works and has no native PICO-8.
- `PD_STANDIN=main,diatom,muse` replaces libraries that do not compile at the
  moment with small ones from `native/standin`. `PD_STANDIN=p8` packs a test picture
  as `libpico8_native_libretro.so` in place of native PICO-8's core.
- PICO-8 itself never goes into an APK: the build stops if one holds its files or a cart.
- **A release with native PICO-8 must carry glibc's source**, which the LGPL asks for: attach
  all four files of `build/glibc-source/` to the release, beside the APK, in one
  `glibc-source.zip`. `tools/build-apk.sh release`
  gets them (18 MB, once), checks them, and makes no APK without them. They are the
  `.dsc` and its two archives from <https://snapshot.debian.org/package/glibc/2.31-13%2Bdeb11u11/>,
  and `patch-glibc.py`.
- **A release of plorp**, or Check for Updates does not find it:
  - Tag `v<version>`, file `plorp-v<version>.apk`: for 0.1.1, `v0.1.1` and `plorp-v0.1.1.apk`.
  - Marked **Latest**, not a pre-release, not a draft. A `cores-N` release must not be marked
    Latest (`gh release create --latest=false`): the app would say there are no updates.
  - Signed with the same key as every release before it.
  - `appVersion` in `app/build.gradle` is the only place for the version. `versionCode` comes from
    it (0.1.0 is 100, 1.2.3 is 10203), so the last two numbers stay below 100.
  - `<!-- plorpos-warn: This update changes save states. -->` in the notes is shown before the
    download. Only the newest release's notes are read: repeat it as long as it matters.
- **The manual** (`docs/manual.md`) is made from plorpOS's guide. After moving to a newer
  plorpOS run `tools/make-manual.py` and read its diff: new parts come through as they are.
  If a line plorp changes was reworded there, it stops and names the line.
- **Testing updates:** `PD_OTA_URL=http://ADDRESS/latest.json tools/build-apk.sh release` makes
  `build/plorp-release-otatest.apk`, which asks that address instead of GitHub, http too. The file
  is one release as GitHub's API gives it (`tag_name`, `assets` with `name`, `size`, `digest`,
  `browser_download_url`). All checks stay. Never publish it. A debug build has the row only this way.
- `tools/lab.env` holds the build host, the devices and the signing key's place:
  copy `tools/lab.env.example`. The key is a PKCS12 file with its password in a
  `.password` file beside it. Lose it and installed copies cannot be updated.
- ScreenScraper's developer pair comes from plorpOS's `.screenscraper.env`; it
  goes to the host as a header, never into this tree or a log.

Logs on the device (debug build):

    adb shell run-as com.plorp.android cat files/userdata/android/logs/launcher.log   # or diatom.log
    adb logcat -s VideoTest    # app/src/debug: a video without the launcher's screens
    adb logcat -s plorp        # "menu on top": time from the key to the switch
