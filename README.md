# plorp

[plorpOS](https://github.com/thwonp/plorpOS), the Linux firmware for retro
handhelds, as an Android app: the launcher, the emulators and the Muse+ music
player in one APK, for handhelds with built-in controls.

**Alpha.** Tested on two devices: AYN Odin 2 Portal and MagicX One35.
It needs Android 10 or later on a 64-bit ARM device.

## What it does

- Plays your games from NES to PSP, with save states, resume, the game
  switcher, shaders and fast-forward.
- Downloads emulator cores inside the app, one at a time or all the ones your
  games need.
- Plays music, audiobooks and podcasts, also while you play a game.
- Plays movies and TV shows, from `Videos/` in plorp's folder or from Plex and
  Jellyfin, with downloads.
- Shows your Android apps on a shelf. Hide the ones you don't want to see.
- Can be your home screen, if you choose it in Android's settings.

## Controls

| Press | Does |
|---|---|
| Guide, or Android Back | Menu |
| Start, then Select | Menu |
| The same, held for a second | Game switcher |
| Three-finger tap | Muse+ |
| Pinch in | Game switcher |
| Pinch out | Closes the game switcher |

Over a video, a finger works too: tap to pause, swipe sideways for 10 seconds,
swipe down to close, swipe in from a side for the menu.

`Swap A/B and X/Y` in System Settings is for a pad whose labels and buttons disagree;
it is on by default on the One35.

On the One35, use Start then Select for the switcher: holding Back there goes
to Android's home screen.

## Known limits

- No on-screen controls, so it isn't for phones yet.
- It doesn't launch games in other emulator apps.
- Start reaches a game 0.15 seconds late, so that Start then Select can open the
  menu without the game noticing.
- Neo Geo repeats a frame about once a second.
- The first minutes of an N64 game can stutter while its shaders are built.
- Dreamcast games probably don't start on devices with 16 KB memory pages.
- Downloads go on behind other apps only as long as Android lets plorp run. The
  rest comes when you open plorp again.
- If Android closes the music player in the background, press play again.

## License

The code in this repo is [MIT](LICENSE). A built app also contains parts of
plorpOS that are for non-commercial use only, and two of the cores it downloads
(PicoDrive and FBNeo) are too. So plorp is free, and may not be sold.

## More

- [Building](docs/building.md)
- [How it works](docs/architecture.md)
- [Core licenses](cores/LICENSES.md)
