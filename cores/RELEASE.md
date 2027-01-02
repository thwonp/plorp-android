# What a cores release must hold

The app downloads from the `base` address in `manifest.tsv` (set once, in `manifest.sh`) and checks each file's size
and SHA-256. A published release therefore never changes: apps out there expect its files. A changed core means a new
release, `cores-N`, with `BASE` in `manifest.sh` set to it. Rows are relative to `base`, so the new release holds
every file, the unchanged ones byte for byte from the release before (`gh release download cores-N`).

## Files
- Every file named in `manifest.tsv`: 18 `*_libretro.so` and `ppsspp-assets.zip`.
- `manifest.tsv`.
- `licenses-and-patches.zip`: one folder, `plorp-cores-licenses/`, with `LICENSES.md`, `licenses/` (the texts below),
  `build/build.sh`, `build/cores.tsv`, `build/patches/` (`cores/patches/`) and `build/patches-plorpOS/` (those LICENSES.md names).
- The 18 source archives (below).

To rebuild a core: `cores/build.sh ID...` on the build host, then `cores/get.sh ID...`. The same commit gives the same bytes.
`get.sh` rewrites the manifest from what is in `build/out`, so have every other file there first.

## License texts
- `cores/LICENSES.md` and everything in `cores/licenses/` (GPL-2.0, GPL-3.0, MPL-2.0, picodrive).
- From `external/plorpOS/`: `LICENSE-FBNeo.txt` (FBNeo's license demands it), `LICENSE-fake08.md`, `LICENSE-arqatr.txt`,
  `LICENSE-arqn64.txt`,
  `LICENSE-flycastrophe.txt`, `LICENSE-yabanjin.txt`, `LICENSE-ppsspp.txt`, `THIRD-PARTY-LICENSES.md`.

## Source
The GPL and MPL cores need their exact source offered with them: the repository and commit in each `cores.tsv` row, with its
submodules. A link works only while that repository stays up, so attach a source archive per core: `cores/sources.sh` makes them in `build/sources/`.
For an unchanged core, take the archive from the release before.

## Our changes
- `cores/build.sh`: the build itself, with small edits (dsperate, yabanjin, pokedaisy_gbc, pokedaisy_gba).
- `cores/patches/`: dsperate-clang, ppsspp-no-jni.
- `external/plorpOS/mk/patches/`: the ones LICENSES.md names per core.

## Conditions
picodrive and fbneo are non-commercial: the download and the app must stay free of charge.
