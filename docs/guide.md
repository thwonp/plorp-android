# plorp guide

plorp is plorpOS as an Android app. Menus, shelves, saves, hotkeys and Muse+
work as in [plorpOS's guide](https://github.com/thwonp/plorpOS/blob/main/docs/guide.md).
This page has what is different.

**(?)** marks what no device has shown yet.

## Start

1. Install the APK. For new versions see [Updates](#updates): removing plorp also
   removes its settings and cores.
2. Allow files access when plorp asks (or **Allow Files Access** in the main
   menu).
3. Choose the plorp folder: internal storage, or an SD card.
4. plorp then offers to become the home screen. Later it is under
   **System Settings > Use as Home Screen**. Some devices allow files access
   by themselves; then plorp skips 2 to 4 and uses internal storage.
5. Copy your games in. Start one; plorp offers to download its core.

## Updates

**Network Services > Check for Updates** looks for a new plorp on GitHub. It only looks
when you select it.

1. **A** downloads the update. **B** cancels.
2. plorp checks the file, then **Install** opens Android's installer.
3. The first time, Android asks to allow plorp to install apps. Allow it; if the installer
   is not there yet, go back.
4. Google's Play Protect may offer to scan plorp first. That is up to you.
5. Tap **Open** at the end. If plorp is your home screen, pressing Home works too.

Settings, saves, cores and the home screen stay. You can also install a newer APK over
the old one yourself.

## Where files go

Everything is in one folder. It starts as `plorp` on the device's internal
storage (`/sdcard/plorp`); **System Settings > plorp Folder** changes it. plorp
makes the folders in it.

- **SD card:** choose `SD Card/plorp`, or any folder with **Browse**. On
  Android 10 a card is offered only if the device lets apps write to it.
- **A plorpOS card** works as it is: choose the card itself. Games, saves, BIOS
  files, music and save states are shared. Favorites and settings are not. A
  save state loads where both use the same core: not on the Game Boy, Game Boy
  Color and SNES shelves, unless the game runs on arqSNES in plorpOS.
- Changing the folder can take your games (`Roms/`, `Bios/`), your saves (save
  states too) or both along. A file that is already there stays in both places.
  Stopped halfway, choose the folder again to go on. Music and videos stay where
  they are: copy them yourself.
- A FAT32 card holds no file over 4 GB: those stay behind.
- Card out? plorp waits for it, then reads your games.

| Folder | What |
|---|---|
| `Roms/<system>/` | games, one folder per system (`Roms/SNES/`, `Roms/PlayStation/`) |
| `Bios/` | BIOS files: see [Supported systems](https://github.com/thwonp/plorpOS#supported-systems) |
| `Saves/` | game saves |
| `.userdata/shared/.tortos/` | save states (a hidden folder) |
| `Music/`, `Audiobooks/`, `Podcasts/` | Muse+ |
| `Videos/Movies/`, `Videos/TV Shows/` | Video |

- Games you copy while plorp is open: **Start** on the shelf > **Rescan
  Folder**, or restart plorp.
- **Network Services > Over The Hare** takes games, music and books from a
  browser. Not videos.

## Cores

**Game Settings > Core Downloader**:

- **Get All for My Games** downloads what your games lack.
- **A** on a core downloads or updates it; on an installed one, removes it.
  Saves stay.
- PSP's core comes with PPSSPP's own files, kept in `Bios/PPSSPP`. Leave them.

| System | Cores |
|---|---|
| Game Boy, Color, Advance | arqGBA, PokeDaisy (no Color Correction on its Game Boy and Color side) |
| Nintendo DS | DSperate, PokeDaisy DS |
| SNES | arqSNES |
| PICO-8 | fake-08, or [native PICO-8](#native-pico-8) with your own files |

## Native PICO-8

plorp can run the real PICO-8, with Splore, from your own copy. It is not part of
plorp: buy it from [Lexaloffle](https://www.lexaloffle.com/pico-8.php).

1. Download PICO-8's **Raspberry Pi** version.
2. Copy `pico8_64` and `pico8.dat` from it to `Bios/`.
3. For Splore: open it on the PICO-8 shelf. It shows once `pico8_64` is there.
4. For your carts: **Start** on the shelf > **PICO-8 Defaults** > **Core** >
   `Pico-8 Native`. `fake-08` stays the default.

Good to know:

- Save states work, but only on the device they were made on. After some updates of
  plorp, Android or PICO-8 they can stop working: the cart then starts normally, with its
  game save. fake-08 has its own states. Splore has none, and there is no rewind.
- A save state holds PICO-8's own data. Don't share states or attach them to a bug report.
- If the game save on the card is newer than the state a cart would go on from, plorp says
  `Not loaded, but kept` and the cart starts normally, with the newer game save.
- A slot you load yourself brings back the game save from its time. The one on the card is
  first kept as `NAME.p8d.txt.kept` in `Saves/Pico-8/cdata`, once each time you play a cart:
  the one from before the first slot you load. The next time can replace it, so copy it if
  you want it. To go back to it:
  1. Quit the cart.
  2. In `.userdata/shared/.tortos/Pico-8/pico8_native/`, move the cart's `.auto.state`
     files to another folder. Otherwise the cart may go on from there, with the old save.
  3. In `Saves/Pico-8/cdata`, move `NAME.p8d.txt` away too, and take `.kept` off the
     other file's name.
- Splore's search opens a keyboard by itself. **Start** ("done") searches, **MENU** closes it,
  and so does **B** once the field is empty.
- For a cart that wants text: **MENU** in the game > **Keyboard**. **Start** sends the text
  and Return. In most carts Return also opens PICO-8's own menu: choose Continue there.
- With a real keyboard connected you can type on that while plorp's is open. Enter is "done" (?).
- Add favorites in Splore. A cart started from the shelf has no Favourite row in PICO-8's menu.
- Saves, favorites and Splore's carts are in `Saves/Pico-8`. fake-08 uses the same
  game saves.
- Picture and sound can stand still while Splore downloads (?).
- In carts that use a mouse, touch is the mouse. Splore needs the buttons.
- One player only.
- PICO-8 0.2.7 was tried. Replace the files in `Bios/` to update it.

## Controls

| Press | Does |
|---|---|
| **Start**, on the shelves | menu |
| **Guide** or Android **Back** | the Apps shelf; pressed again, back to where you were. In a game or a menu, the menu |
| The same, held | game switcher |
| **Start**, then **Select** | the same as **Guide**, held too |
| **Select** | Muse+, except during a game |
| **A / B** | open / back |
| **X** | game details; on an app, its menu |
| **Y** | favorite |

A swipe in from a side is Android's Back: one step back on the shelf, the menu
in a game.

**Touch:** tap, drag, flick, swipe a menu row sideways to change it. A
two-finger tap is **X** (?). A three-finger tap is **Select**. Pinch in opens
the game switcher, spread closes it.

**System Settings > Shortcuts** sets what Start, a Menu press, a Menu hold and
Select do: `Menu`, `Apps`, `Switcher`, `Muse+` or `Off`. One of the four is always
`Menu`: the last one can't be changed. The button that opened something closes it.
In a game, Menu is always the menu, and Start and Select are the game's. A Menu
press on `Apps` counts on the shelves only: elsewhere it is the menu.

**System Settings > Quit** quits or restarts plorp, music too. As the home screen
it always restarts.

**System Settings > Swap Buttons:** `off`, `A/B in menus`, or `A/B and X/Y`
(menus and games; the One35's default).

**UI Settings > Fonts:** **Header Size** and **Body Size** start at `70%`.

**X > Game Overrides > Controller** (PlayStation, on devices with a stick):
`DualShock` gives the game both sticks, L3 and R3, for games that need them,
such as Ape Escape (?). It applies the next time the game starts.

### By device

| Device | Note |
|---|---|
| One35, RG Vita | holding Back goes to Android's home: use Start then Select |
| Stock RG Rotate | holding Menu goes to Android's home: use Start then Select |
| Stock RG Rotate | side key: tap plays or pauses, two taps skip a track (?). Held, Android changes the home app |
| Stock RG Rotate | no sticks: bind **D-pad as Stick** or **Stylus Mode** under **Hotkeys** |

## Video

The card is beside Muse+.

### Files

- Movies: `Videos/Movies/`, a file or a folder each, `Title (Year).mkv`.
- Shows: `Videos/TV Shows/<Show>/Season 1/`, `Show - S01E02 - Name.mkv`.
- Posters: an image with the movie's name, or `poster.jpg` in its folder.
- Subtitles: `Film.srt` or `Film.en.srt`, or inside the file.

### Lists

| Button | Does |
|---|---|
| **A** | play from where you left off; open a show or season |
| **X** | Play from Start, Mark Watched, Watchlist, Download, Delete |
| **Y** | favorite; held, only favorites |
| **B** | up a level, then out |
| **L2 / R2** | tabs |
| **L1 / R1** | a screen up or down |
| **MENU** | Source, Sort By, Subtitles, Audio, Autoplay Next, Sleep When Paused, Sign In |

### Playing

| Button | Touch | Does |
|---|---|---|
| **A** / **Start** | tap | pause, play |
| **Left / Right** | swipe sideways | 10 seconds back or on |
| **L1 / R1** | | 5 minutes back or on |
| **Up / Down** | | next / previous chapter, or 1 minute |
| **X** | | next subtitles, or off |
| **Y** | | next audio track |
| **MENU** tap | swipe in from a side | player menu |
| **B** | swipe down | close; the place is kept (with the bar up, **B** first hides it) |

Menu held, a three-finger tap or a pinch opens the switcher or Muse+ over the
paused video.

The video pauses when you leave plorp, when another app takes the sound, and
when headphones are pulled (?). It stays paused.

### Plex and Jellyfin

- They use the account Muse+ is signed in to (?).
- A server converts what your device can't play smoothly (**Convert Videos**,
  **Converted Quality**) (?).
- **X** downloads an item or a whole season (?). 1 GB of storage is always left
  free.
- Downloads go on behind other apps only while Android lets plorp run, and pick
  up where they were when you open it again.
- Posters saved beside downloads may show in your gallery app (?).

## Muse+

- Keeps playing when you leave plorp, with Android's media controls.
- Headset buttons control it (?).
- **Playback Settings** has only Games Reset Sleep Timer and Auto Rewind. When
  the Sleep Timer ends, playback pauses and Android turns the screen off (?).
- Equalizer: use a preset, **Download Profile** or create one in the menu. You
  can't copy profile files in.

## Not in plorp

| plorpOS has | In plorp |
|---|---|
| Wi-Fi and Bluetooth screens | the rows open Android's |
| Power, sleep, brightness, clock, volume limit and audio output | Android's |
| Network Services: SSH, Samba, Syncthing, Tailscale | only Over The Hare and [updates](#updates) |
| Ports | not there; your Android apps have a shelf instead |
| Governor | not there |
| Second screen, Video's Rotate, swivel settings | not there |
| Stretch on some screens | every system starts at Aspect |

plorp adds, in **System Settings**: **Android Settings**, **Use as Home
Screen** and **Hidden Apps**.
