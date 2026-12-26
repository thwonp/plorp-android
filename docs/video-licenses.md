# The video player's libraries in plorp

For the Android app, this takes the place of "The video player" in
`THIRD-PARTY-LICENSES.md`, which describes plorpOS's own builds. In the APK it is
`VIDEO-LICENSES.md`; the licence texts are in `LICENSES/` beside it.

`libmpv.so` is a shared library of its own: mpv with everything under it. The player
(`libvideo.so`, MIT) only calls it. Each part is the upstream release;
`tools/build-deps.sh` has the URLs, checksums and options.

| Library | Version | License |
|---|---|---|
| mpv (`-Dgpl=false`; one number in `player/loadfile.c` changed by `tools/build-deps.sh`) | 0.42.0 | LGPL 2.1 or later |
| FFmpeg (`libavcodec/mediacodecdec.c` changed by `tools/ffmpeg-mediacodec.patch`) | 8.1.4 | LGPL 3 or later |
| libplacebo | 7.387.0 | LGPL 2.1 or later |
| FriBidi | 1.0.16 | LGPL 2.1 or later |
| libass | 0.17.5 | ISC |
| HarfBuzz | 10.4.0 | Old MIT |
| FreeType | 2.13.3 | FreeType License (FTL) |
| dav1d | 1.5.5 | BSD 2-Clause |
| Mbed TLS | 3.6.8 | Apache-2.0 |
| fast_float (headers, in libplacebo) | 8.0.2 | MIT |

As a whole the library is under the LGPL 3 or later. Portions of this software are
copyright The FreeType Project (www.freetype.org).

## With a libmpv.so of your own

1. Change what you want in `tools/build-deps.sh` or the sources it fetches, and run
   `tools/build-deps.sh video` (`docs/building.md`).
2. Put the new `libmpv.so` in place of `lib/arm64-v8a/libmpv.so` in the APK (it is a zip file),
   or build the APK anew.
3. Run `zipalign -p 4` on the APK and sign it with a key of your own (`apksigner`). Android installs
   an APK with another key only after the old plorp is removed, and that removes its settings too:
   the card folder (`Roms/`, `Saves/`, `States/`) stays.

The app doesn't check the library. It has to export `mpv_*` and
`av_jni_set_java_vm`; `plorp_decoder_hook` may be missing.
