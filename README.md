# plorp

plorp is a one-stop app to turn your Android handheld into a retro console and multimedia player. Games from NES to PSP, native PICO-8 with save states and shaders, music and video streamed or offline.

[plorpOS](https://github.com/thwonp/plorpOS) as an Android app, for handhelds with built-in controls.
Android 10 or later, 64-bit ARM. Free, not for sale.

**This is an alpha.** It has been tested pretty thoroughly on the devices I had access to. Any feedback is welcome.

<table>
  <tr>
    <td align="center"><img src="docs/images/shelf.png" width="270" alt="The main shelf, PICO-8 in focus"><br><sub>All your systems on one shelf</sub></td>
    <td align="center"><img src="docs/images/pico8-menu.png" width="270" alt="The menu over a native PICO-8 cart: Save, Load, Shader set to CRT Geom Mini, Splore"><br><sub>Native PICO-8: save states, shaders</sub></td>
    <td align="center"><img src="docs/images/video.png" width="270" alt="A TV show in Video, its three seasons and poster"><br><sub>Video: local, Plex and Jellyfin</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/images/switcher.png" width="270" alt="The game switcher, Ocarina of Time in the middle"><br><sub>Game switcher</sub></td>
    <td align="center"><img src="docs/images/coverflow.png" width="270" alt="Muse+ Coverflow, album covers in a row"><br><sub>Muse+: music, audiobooks and podcasts</sub></td>
    <td align="center"><img src="docs/images/apps.png" width="270" alt="The Apps shelf: Chrome, Files, Gallery, Play Store, Settings"><br><sub>Your Android apps on a shelf</sub></td>
  </tr>
</table>

## What it does

- plorp can be set as your home launcher, for an experience close to full parity with plorpOS. The guide lists [what is different](docs/guide.md#not-in-plorp).
- [All systems supported by plorpOS](#supported-systems), from NES to PSP: save states, resume, game switcher, shaders, fast-forward, rewind.
- Cores download inside the app: one when you first need it, or all your games need at once. Diatom, plorpOS's emulator frontend, is built-in, **no RetroArch dependency**.
- PICO-8: both Native (with your Bios files) and fake-08 support **save states** and **shaders**.
  - You read that right! **Native PICO-8 works with shaders and save states**, plus a keyboard and touch in mouse carts.
  - Splore carts download right to the shelf with artwork.
  - Copy `pico8_64` and `pico8.dat` from your own copy (bought from [Lexaloffle](https://www.lexaloffle.com/pico-8.php)) to `plorp/Bios/`. See [Native PICO-8](docs/guide.md#native-pico-8).
- Muse+: music, audiobooks and podcasts, also over a game.
  - Plex, Jellyfin, Podcasts, and Audiobookshelf sources are built-in.
- Video: local videos, or Plex and Jellyfin, with downloads. See [Video](#video).
- Games on an SD card or in any folder; changing it can move your games and saves.
- RetroAchievements with offline achievement sets, Dreamcast and PSP games in `.chd` included.
- Your Android apps are a game shelf and can be accessed with a hotkey. Press it again to go back. Hide the apps you don't want to see.
- Game settings: NES and Game Boy palettes, Color Correction, PSP Frame Skip, a DualShock for PlayStation games, swapped buttons.
- In-app OTA updates: Network Services > Check for Updates.

## Install

1. Install the APK from [Releases](https://github.com/thwonp/plorp-android/releases/latest).
   If Google Play Protect asks to scan plorp, tap **More details > Install without scanning**.
2. Allow files access.
3. Copy games into `plorp/Roms/`. The [guide](docs/guide.md) has the rest.

## Supported systems

| Console | Put games in | File types | Core | BIOS |
|---|---|---|---|---|
| PICO-8 | `Roms/Pico-8` | `.p8` `.png` | fake-08, or [native PICO-8](docs/guide.md#native-pico-8) | Native only: `pico8_64`, `pico8.dat` |
| Arcade | `Roms/Arcade` | `.zip` `.7z` | FBNeo | Per game; non-merged ROMs recommended |
| Game Boy | `Roms/Game Boy` | `.gb` `.dmg` `.zip` | arqGBA, or PokeDaisy (per game) | - |
| Game Boy Color | `Roms/Game Boy Color` | `.gbc` `.cgb` `.zip` | arqGBA, or PokeDaisy (per game) | - |
| Game Boy Advance | `Roms/Game Boy Advance` | `.gba` `.agb` `.zip` | arqGBA, or PokeDaisy (per game) | Optional: `gba_bios.bin` |
| Nintendo DS | `Roms/Nintendo DS` | `.nds` | DSperate, or PokeDaisy DS (per game) | `bios7.bin`, `bios9.bin`, `firmware.bin` (encrypted ROMs only) |
| Nintendo 64 | `Roms/Nintendo 64` | `.z64` `.n64` `.v64` | arqN64. Heavy scenes may run below full speed | - |
| Super Nintendo | `Roms/SNES` | `.sfc` `.smc` `.zip` | arqSNES | - |
| NES | `Roms/NES` | `.nes` `.fds` `.unf` `.unif` `.zip` | FCEUmm | - |
| Sega Genesis | `Roms/Genesis` | `.md` `.gen` `.bin` `.smd` `.32x` `.zip` | PicoDrive | - |
| Sega 32X | `Roms/Genesis` or `Roms/32X` | `.32x` `.zip` | PicoDrive | - |
| Sega CD | `Roms/Genesis` or `Roms/Sega CD` | `.chd` `.cue` `.m3u` | PicoDrive | `bios_CD_U.bin`, `bios_CD_E.bin`, `bios_CD_J.bin` |
| Sega Saturn | `Roms/Saturn` | `.chd` `.cue` `.iso` `.ccd` `.mds` `.m3u` | Yabanjin | A real BIOS is required: `sega_101.bin` (Japan) or `mpr-17933.bin` (USA/Europe). The core picks by the disc's region and falls back to the other; a single BIOS of either region, or any of them renamed `saturn_bios.bin`, also works |
| Sega Dreamcast | `Roms/Dreamcast` | `.chd` `.gdi` `.cdi` `.cue` `.m3u` | Flycastrophe. Heaviest games may run below full speed | None needed: `dc_boot.bin` and `dc_flash.bin` in `Bios/dc/` are used if present |
| Sega Master System | `Roms/Master System` | `.sms` `.zip` | PicoDrive | - |
| Sega Game Gear | `Roms/Game Gear` | `.gg` `.zip` | PicoDrive | - |
| TurboGrafx-16 and CD | `Roms/TurboGrafx-16` | `.pce` `.sgx` `.cue` `.ccd` `.chd` `.toc` `.m3u` `.zip` | Beetle PCE Fast | `syscard3.pce` for CD games |
| Neo Geo | `Roms/Neo Geo` | `.zip` `.7z` | FBNeo | `neogeo.zip` |
| Neo Geo Pocket | `Roms/Neo Geo Pocket` | `.ngp` `.ngc` `.ngpc` `.npc` `.zip` | Beetle NeoPop | - |
| Neo Geo Pocket Color | `Roms/Neo Geo Pocket Color` | `.ngp` `.ngc` `.ngpc` `.npc` `.zip` | Beetle NeoPop | - |
| PlayStation 1 | `Roms/PlayStation` | `.chd` `.cue` `.m3u` `.pbp` `.iso` `.img` | PCSX ReARMed | Optional: `scph5501.bin` (US) `scph5500.bin` (JP) `scph5502.bin` (EU) |
| PSP | `Roms/PSP` | `.iso` `.cso` `.chd` `.pbp` | PPSSPP. Heavy 3D games may run below full speed | None; PPSSPP's own files download with its core to `Bios/PPSSPP/` |

- All folders are in plorp's folder (`plorp` in internal storage, unless you changed it).
- BIOS files go loose in `Bios/`, except the Dreamcast's (`Bios/dc/`).
- A multi-disc game is one entry when its discs and an `.m3u` (one disc file name per line) share a folder: `Roms/PlayStation/Xenogears/`.
- Nintendo 64, Dreamcast and PSP: how well the heaviest games run depends on your device. **Resolution** (game shelf X menu > Game Overrides, or shelf menu > Defaults) steps down for speed.
- Dreamcast works without a BIOS (a built-in one takes over). Each game gets its own memory card in `Saves/Dreamcast/`, named by the disc's ID.
- PSP saves go in `Saves/PSP/` (a PSP's `PSP/SAVEDATA`, so saves copy straight in).
- Sega CD and 32X games can share `Roms/Genesis` or get their own shelves.

## Video

- Local videos in `Videos/Movies/` and `Videos/TV Shows/`, or a Plex or Jellyfin server.
- Resume, subtitles, audio tracks, chapters and autoplay of the next episode.
- Downloads from your server, to watch offline.
- Buttons or touch: tap to pause, swipe sideways for 10 seconds, swipe down to close, swipe in from a side for the menu.

[More about Video](docs/guide.md#video).

## Tested on

| Device | Android | Result |
|---|---|---|
| AYN Odin 2 Portal | 13 | full tests pass |
| MagicX One35 | 12 | full tests pass |
| Anbernic RG Vita | 12 | full tests pass |
| Anbernic RG Rotate, stock Android | 12 | full tests pass |
| MagicX Mini Zero 28, stock Android | 10 | full tests pass |
| Google Pixel 10a | 17 | partial |

## Controls

| Press | Does |
|---|---|
| Start, on the shelves | Menu |
| Guide, or Android Back | Apps shelf, and back again; in a game or a menu, the menu |
| The same, held | Game switcher |
| Start, then Select | The same as Guide, held too |
| Select, or three-finger tap | Muse+ (Select: not during a game) |
| Pinch in | Game switcher |
| Pinch out | Closes the game switcher |

**System Settings > Shortcuts** changes what Start, Guide and Select do.

**System Settings > Swap Buttons** swaps A/B in menus only, or A/B and X/Y
everywhere (for a pad whose labels and buttons disagree; the One35's default).

The [guide](docs/guide.md) has the rest.

## Known limits

- No on-screen controls: not for phones yet.
- One35 and RG Vita: holding Back goes to Android's home. On the stock RG Rotate, holding Menu does. Use Start then Select, held, as an alternative.
- Stock RG Rotate: what closing or turning the screen does is left to Android.
- Native PICO-8: save states can stop working after an update that changes its PICO-8 parts; the cart's own saves stay.
- Native PICO-8: one player only. Touch does nothing in Splore (other than the keyboard).
- fake-08: touch does nothing in carts.
- On Android 10, an SD card works only if the device lets apps write to it. A FAT32 card holds no file over 4 GB.
- It doesn't launch games in other emulator apps.
- Start reaches a game 0.15 seconds late, so that Start then Select can open the menu without the game noticing.
- Neo Geo repeats a frame about once a second.
- N64: the first start of a game waits a few seconds, and it can stutter for the first minutes.
- Dreamcast: losing power within seconds of saving can damage the save.
- Dreamcast may not start on 16 KB page devices (unconfirmed).
- PSP needs PPSSPP's files, downloaded with its core. Without them a game may not start.
- RG Vita: a very short sound drop in some game sessions.
- 10-bit HEVC is decoded in software on slower devices (One35, RG Vita); 1080p is close to their limit.
- Downloads go on behind other apps only while Android lets plorp run. The rest comes when you open plorp again.
- If Android closes the music player in the background, press play again (unconfirmed).

## Credits

plorp is plorpOS, so it stands on a lot of other people's work too. Some standouts:

- **[Eric Reinsmidt's](https://github.com/ericreinsmidt)** [TortOS](https://tortos.games/) and [diatom](https://github.com/ericreinsmidt/diatom) are the cornerstones plorpOS forked from.
- **[NextUI](https://github.com/LoveRetro/NextUI)** provided CHD reading, multiple shaders, and fast-forward/rewind/hotkeys design.
- **[UnmatchedBracket](https://github.com/UnmatchedBracket)** and **[Macs75](https://github.com/Macs75)**, whose [pico8-android](https://github.com/Macs75/pico8-android) ran PICO-8 on Android first. plorp uses none of its code.
- **[jtothebell](https://github.com/jtothebell)** for [fake-08](https://github.com/jtothebell/fake-08).
- **[Magnominus](https://github.com/MagnominusGit)** and [Arqulation](https://github.com/Arqulation) for arqGBA, arqSNES and arqN64.
- **[beebono](https://github.com/beebono)** for [DSperate](https://github.com/beebono/DSperate).
- **[pvaibhav](https://github.com/pvaibhav)** for the NES palettes and color correction.
- **[Plex](https://www.plex.tv)**, **[Jellyfin](https://jellyfin.org)** and **[Audiobookshelf](https://www.audiobookshelf.org)**, the media servers Muse+ and Video stream from.
- All the contributors for [libretro](https://github.com/libretro), [mpv](https://mpv.io), [RetroAchievements](https://retroachievements.org), [ScreenScraper](https://www.screenscraper.fr), and other projects used here.

The [core licenses](cores/LICENSES.md) name every core.

## License

The code in this repo is [MIT](LICENSE). A built app also contains parts of
plorpOS that are for non-commercial use only, and two of the cores it downloads
(PicoDrive and FBNeo) are too. So plorp is free, and may not be sold.

## More

- [Guide](docs/guide.md)
- [Manual](docs/manual.md): every menu and setting
- [Building](docs/building.md)
- [How it works](docs/architecture.md)
- [Core licenses](cores/LICENSES.md)
- [Video player licenses](docs/video-licenses.md)
- [Native PICO-8 licenses](docs/pico8-licenses.md)
