# Native PICO-8 in plorp

**PICO-8 is not included.** plorp runs the copy you bought. It is not made or endorsed
by Lexaloffle Games. PICO-8's files are not in the APK, in this repo or in a release.

What is included starts that copy on Android. In the APK this page is
`PICO8-LICENSES.md`; the license texts are in `LICENSES/` beside it. The files are in
`lib/arm64-v8a/`:

| File | Is | Version | License |
|---|---|---|---|
| `libp8ld.so` | glibc's `ld-linux-aarch64.so.1` | Debian 11, 2.31-13+deb11u11 | LGPL 2.1 or later |
| `libp8c.so` | glibc's `libc.so.6` | same | LGPL 2.1 or later |
| `libp8m.so` | glibc's `libm.so.6` | same | LGPL 2.1 or later |
| `libp8dl.so` | glibc's `libdl.so.2` | same | LGPL 2.1 or later |
| `libp8pthread.so` | glibc's `libpthread.so.0`, **changed** | same | LGPL 2.1 or later |
| `libp8sdl.so` | SDL2 | 2.32.10 | zlib |
| `libp8shim.so`, `libpico8_native_libretro.so` | pico8-native-libretro | | MIT |
| `libp8sys.so`, `libp8wget.so` | plorp's (`tools/pico8/`) | | MIT |

Texts: `COPYING.LGPLv2.1`, `glibc-copyright.txt` (glibc's own notices, from Debian's
package), `SDL2.txt` and `pico8-native-libretro.txt`.

**The change to glibc**, by plorp on 2026-12-30: in `libpthread.so.0`, the three
`set_robust_list` system calls are replaced by the answer ENOSYS, because Android ends
an app that makes them. `tools/pico8/patch-glibc.py` does it. The other glibc files are
Debian's, only renamed.

## Source

- glibc: Debian's source package, `glibc_2.31-13+deb11u11.dsc` with the two archives it
  names. It is in plorp's release beside the APK, with `patch-glibc.py`, in
  `glibc-source-not-needed-to-install.zip`. Also
  at [snapshot.debian.org](https://snapshot.debian.org/package/glibc/2.31-13%2Bdeb11u11/).
- SDL2: the [2.32.10 release](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10),
  unchanged. `tools/build-deps.sh` has the options.

## With a glibc or SDL2 of your own

1. Build it for arm64 with the names in the table (their SONAMEs must stay). A glibc
   from 2.29 up can run PICO-8; newer ones make more system calls that Android refuses.
   For `libpthread.so.0`, run `patch-glibc.py IN OUT COUNT` (3 in 2.31; it stops if the count differs).
2. Put the files in place of those in `lib/arm64-v8a/` in the APK (it is a zip file), or
   in `~/plorp/deps/arm64/pico8/lib` and build the APK anew (`docs/building.md`).
3. Run `zipalign -p 4` on the APK and sign it with a key of your own (`apksigner`).
   Android installs an APK with another key only after the old plorp is removed, and
   that removes its settings too. The plorp folder stays.

plorp doesn't check these files.
