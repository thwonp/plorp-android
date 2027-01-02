# Licenses of the cores

plorp downloads these libretro cores; none is inside the APK or linked into it. Diatom loads each as a separate
library. Every core is built by `cores/build.sh` from the commit in `cores/cores.tsv`; the source is at that commit
plus the patches named here (`plorpOS:` = `external/plorpOS/mk/patches/`, `cores/patches/` = this repo). Patches carry the license of the code they change.

Full texts: `GPL-2.0.txt`, `GPL-3.0.txt`, `MPL-2.0.txt` and `picodrive.txt` are in `cores/licenses/`; the
`LICENSE-*` files and `THIRD-PARTY-LICENSES.md` are plorpOS's (`external/plorpOS/`). The app carries all of them.

**picodrive and fbneo are non-commercial.** They may not be sold or shipped with something sold. plorp is free.

| Core | Systems | License | Source | Patches |
|---|---|---|---|---|
| fceumm | NES | GPL-2.0-or-later | https://github.com/libretro/libretro-fceumm | |
| armgba (arqGBA 2.4) | Game Boy, Game Boy Color, Game Boy Advance | GPL-2.0-or-later, some files MPL-2.0 | https://github.com/Arqulation/arqGBA | |
| arq_snes (arqSNES 1.2) | SNES | GPL-2.0-or-later | https://github.com/Arqulation/arqSNES | |
| arq_atr (arqATR 1.6) | Atari 2600, Atari 7800 | GPL-2.0-or-later; `LICENSE-arqatr.txt` | https://github.com/Arqulation/arqATR | plorpOS: arqatr-zip-name, arqatr-7800-ram, arqatr-tv-type, arqatr-damaged-files |
| picodrive | Genesis, 32X, Sega CD, Master System, Game Gear | PicoDrive license, **non-commercial**: `picodrive.txt` | https://github.com/libretro/picodrive | |
| mednafen_pce_fast | TurboGrafx-16 | GPL-2.0-or-later | https://github.com/libretro/beetle-pce-fast-libretro | |
| mednafen_ngp | Neo Geo Pocket, Color | GPL-2.0 | https://github.com/libretro/beetle-ngp-libretro | |
| pcsx_rearmed | PlayStation | GPL-2.0 | https://github.com/libretro/pcsx_rearmed | |
| fake08 | PICO-8 | MIT; parts under their own terms, see `LICENSE-fake08.md` | https://github.com/jtothebell/fake-08 | plorpOS: fake08-load, -states, -bound-lua, -stderr, -cartdata, -cheats, -env, -fast-states, -sin |
| fbneo | Arcade, Neo Geo | FBNeo and MAME licenses, **non-commercial**, full text must go with it: `LICENSE-FBNeo.txt` | https://github.com/libretro/FBNeo | plorpOS: fbneo-rotate, fbneo-unloaded-port, fbneo-cheats |
| dsperate (DSperate 4.6.0) | Nintendo DS | GPL-3.0 | https://github.com/thwonp/dsperate-lr, https://github.com/beebono/DSperate | `cores/patches/dsperate-clang.patch` |
| arq_n64 (arqN64 1.14) | Nintendo 64 | GPL-2.0-or-later; `LICENSE-arqn64.txt` | https://github.com/Arqulation/arqN64 | plorpOS: arqn64-powervr-draw-frag, arqulators-gl-powervr-first-link, arqn64-cache-userdata, arqn64-boot-blank, arqn64-powervr-k4-k5, arqulators-gl-host-programs, arqn64-shader-packs; ours: arqn64-powervr-android, arqulators-gl-powervr-read |
| flycastrophe 0.4.0 (9ad3d78) | Dreamcast | GPL-2.0; `LICENSE-flycastrophe.txt` | https://github.com/Helaas/Flycastrophe | plorpOS: flycastrophe-one-port, flycastrophe-cache-userdata; ours: flycastrophe-powervr-uploads, flycastrophe-flat-as-smooth, flycastrophe-vmu-flush |
| yabanjin 0.7.0 | Saturn | GPL-2.0-or-later; `LICENSE-yabanjin.txt` | https://github.com/PitiBatou/yabanjin | `-mcpu=cortex-a53` for its A55; default thread-local model |
| ppsspp 2.0.2, ppsspp-assets | PSP | GPL-2.0-or-later; `LICENSE-ppsspp.txt` | https://github.com/hrydgard/ppsspp | plorpOS: ppsspp-context-destroy, ppsspp-paths, ppsspp-no-empty-dirs, ppsspp-memory-when-booted, ppsspp-scale-below-native, ppsspp-limit-30fps; `cores/patches/ppsspp-no-jni.patch` |
| pokedaisy_gbc, pokedaisy_gba, pokedaisy_ds | Game Boy, Color, Advance, DS (per game) | GPL-3.0, over arqGBA and its arqGB (GPL-2.0-or-later), parts of mGBA (MPL-2.0), DSperate (GPL-3.0) | https://gitlab.com/thwonp/pokedaisy-lr | `cores/patches/dsperate-clang.patch` (ds); Android's libz (gba) |

Code bundled inside a core (zlib, libchdr, Zstandard, FFmpeg's decoders, mupen64plus-rsp-hle, paraLLEl-RDP parts and
others) keeps its own license; `THIRD-PARTY-LICENSES.md` lists it per core with the texts.

Every core also contains LLVM's libc++ and compiler runtime from the Android NDK (Apache-2.0 with LLVM exception).
