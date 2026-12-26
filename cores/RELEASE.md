# What a cores release must hold

The app downloads from the `base` address in `manifest.tsv` (set once, in `manifest.sh`). The name is a draft matter: `cores-1`
is an unpublished draft, so the address is kept, and the files already on that draft must be replaced before it is
published: the changed cores and `manifest.tsv`, their source archives (`cores/sources.sh`) and `licenses-and-patches.zip`.
Publish only what is listed here, and only after the repo with the build scripts and patches is public.

## Files
- Every file named in `manifest.tsv`, byte for byte (the app checks size and SHA-256): 17 `*_libretro.so` and `ppsspp-assets.zip`.
- `manifest.tsv`.

To rebuild them: `cores/build.sh ID...` on the build host, then `cores/get.sh ID...`. The same commit gives the same bytes.

## License texts
- `cores/LICENSES.md` and everything in `cores/licenses/` (GPL-2.0, GPL-3.0, MPL-2.0, picodrive).
- From `external/plorpOS/`: `LICENSE-FBNeo.txt` (FBNeo's license demands it), `LICENSE-fake08.md`, `LICENSE-arqn64.txt`,
  `LICENSE-flycastrophe.txt`, `LICENSE-yabanjin.txt`, `LICENSE-ppsspp.txt`, `THIRD-PARTY-LICENSES.md`.

## Source
The GPL and MPL cores need their exact source offered with them: the repository and commit in each `cores.tsv` row, with its
submodules. A link works only while that repository stays up, so attach a source archive per core: `cores/sources.sh` makes them in `build/sources/`.

## Our changes
- `cores/build.sh`: the build itself, with small edits (dsperate, yabanjin, pokedaisy_gbc, pokedaisy_gba).
- `cores/patches/`: dsperate-clang, ppsspp-no-jni.
- `external/plorpOS/mk/patches/`: the ones LICENSES.md names per core.

## Conditions
picodrive and fbneo are non-commercial: the download and the app must stay free of charge.
