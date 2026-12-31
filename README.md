# plorp

[plorpOS](https://github.com/thwonp/plorpOS), the Linux firmware for retro
handhelds, as an Android app: the launcher, the emulators, the Muse+ music
player and a video player in one APK, for handhelds with built-in controls.

**Alpha.** It needs Android 10 or later on a 64-bit ARM device.
**(?)** marks what no device has shown yet.

## What it does

- Plays your games from NES to PSP, with save states, resume, the game
  switcher, shaders, fast-forward and rewind.
- Downloads emulator cores inside the app: one when you first need it, or
  all your games need at once.
- Runs PICO-8 carts with fake-08, or with the real PICO-8 and Splore if you copy
  in the files of your own copy, bought from
  [Lexaloffle](https://www.lexaloffle.com/pico-8.php). See
  [Native PICO-8](docs/guide.md#native-pico-8).
- Plays music, audiobooks and podcasts, also while you play a game.
- Plays movies and TV shows: see [Video](#video).
- Shows your Android apps on a shelf. Hide the ones you don't want to see.
- Keeps games and media in internal storage or on an SD card. Change the folder,
  and it can move your games and saves along.
- Can be your home screen, if you choose it in Android's settings.
- Updates itself when you ask it to: **Network Services > Check for Updates**.
- RetroAchievements (?), Dreamcast and PSP games in `.chd` included.
- Game settings: NES and Game Boy palettes, Color Correction, PSP Frame Skip,
  a DualShock for PlayStation games (?), swapped buttons.

## Video

- Your own files in `Videos/Movies/` and `Videos/TV Shows/`, or a Plex or
  Jellyfin server (?).
- Plays from where you left off, with subtitles, audio tracks, chapters and the
  next episode.
- Downloads from your server, to watch offline (?).
- Buttons or touch: tap to pause, swipe sideways for 10 seconds, swipe down to
  close, swipe in from a side for the menu.
- Sound and lip sync have not been checked by ear (?).

[More about Video](docs/guide.md#video).

## Tested on

All by simulated buttons and touch, with the sound off.

| Device | Android | How much |
|---|---|---|
| AYN Odin 2 Portal | 13 | every system, the video player |
| MagicX One35 | 12 | every system, Video |
| Anbernic RG Vita | 12 | every system, Video |
| Anbernic RG Rotate, stock Android | 12 | every system, Video; not the swivel |
| MagicX Mini Zero 28, stock Android | 10 | partly: one NES game, SD card, moving games and saves |
| Google Pixel 10a | 17 | partly; plorp isn't for phones yet |

## Controls

| Press | Does |
|---|---|
| Start, on the shelves | Menu |
| Guide, or Android Back | Apps shelf; in a game or a menu, the menu |
| The same, held | Game switcher |
| Start, then Select | The same as Guide, held too |
| Select, or three-finger tap | Muse+ (Select: not during a game) |
| Pinch in | Game switcher |
| Pinch out | Closes the game switcher |

On the One35, the RG Vita and the stock RG Rotate, holding Back goes to Android's home
screen: hold Start then Select instead.

**System Settings > Shortcuts** changes what Start, Guide and Select do.

**System Settings > Swap Buttons** swaps A/B in menus only, or A/B and X/Y
everywhere (for a pad whose labels and buttons disagree; the One35's default).

The [guide](docs/guide.md) has the rest.

## Known limits

- No on-screen controls, so it isn't for phones yet.
- On Android 10 an SD card works only if the device lets apps write to it.
- A FAT32 card holds no file over 4 GB.
- Native PICO-8: save states can stop working after an update (the cart's own
  saves stay), one player only, and touch does nothing in Splore.
- It doesn't launch games in other emulator apps.
- Start reaches a game 0.15 seconds late, so that Start then Select can open
  the menu without the game noticing.
- Neo Geo repeats a frame about once a second.
- PSP needs PPSSPP's own files. plorp downloads them with the core; without
  them a game may not start.
- The first start of an N64 game waits a few seconds, and it can stutter for
  the first minutes.
- Dreamcast games may not start on devices with 16 KB memory pages (?).
- RG Vita: a very short sound drop in some game sessions.
- 10-bit HEVC video is decoded in software on slower devices (One35, RG Vita).
  1080p is close to their limit.
- Stock RG Rotate: what closing or turning the screen does is left to Android and
  its own settings.
- Downloads, video ones too, go on behind other apps only while Android lets
  plorp run. The rest comes when you open plorp again.
- If Android closes the music player in the background, press play again (?).

## License

The code in this repo is [MIT](LICENSE). A built app also contains parts of
plorpOS that are for non-commercial use only, and two of the cores it downloads
(PicoDrive and FBNeo) are too. So plorp is free, and may not be sold.

## More

- [Guide](docs/guide.md)
- [Building](docs/building.md)
- [How it works](docs/architecture.md)
- [Core licenses](cores/LICENSES.md)
- [Video player licenses](docs/video-licenses.md)
- [Native PICO-8 licenses](docs/pico8-licenses.md)
