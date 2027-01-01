#!/usr/bin/env python3
"""docs/manual.md: plorpOS's guide without what plorp does not have.

  tools/make-manual.py           write it
  tools/make-manual.py --check   exit 1 if it is not what this would write

The text is external/plorpOS/docs/guide.md's: change it there. Here is only what
differs. A rule that no longer finds its line stops the script and names it. New
sections of the guide come through as they are: read `git diff docs/manual.md`.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC, OUT = ROOT / 'external/plorpOS/docs/guide.md', ROOT / 'docs/manual.md'

INTRO = '''<!-- Made by tools/make-manual.py from plorpOS's guide. Don't edit it here. -->
# plorp manual

Every menu and setting. To install plorp, for its folder, cores, native PICO-8 and
what is special about your device, see the [guide](guide.md).

- **MENU** is the pad's Guide or Home button, or Android's Back. START, then SELECT
  is the same.
- **The card** is plorp's folder, in internal storage or on an SD card.
'''

# A heading, and all under it.
CUT = '''Installing
Check for update
Never sleeps on a charger
Low battery
Wi-Fi
Tailscale
Syncthing
Audio
On the second screen (RG DS)'''.split('\n')

# A row, a list item or a paragraph that starts like this, whole.
DROP = [
    '| **Volume** |', '| **MENU + volume** |', '| **POWER** tap |', '| **POWER** held |',
    '- Device keys (Fn1/Fn2',
    'RG DS, RG Rotate, Zero 40. Each install guide',
    '- Swipe down from the top edge', '- Swipe up from the bottom edge',
    '| **SSH**, **Samba** |', '| **Syncthing** |', '| **Tailscale** |',
    '| **Right Swipe** |',
    '| **Governor** | the CPU', '- Ports need no network',
    '- Native PICO-8 on the Mini Flip', '- Over a port:',
    '- Modifiers and triggers per device', '- Which layouts, Display options',
    '- **Global**: the volume keys', '- On Now Playing with the screen on, a held volume key',
    'Sleep leaves music playing', 'The CPU is held at its lowest clock',
    '| **Wake Screen On Press** |', '| **Auto Screen Off** |', '| **Paused Sleep Delay** |', '| **Sleep Button Lock** |',
    '| **Bluetooth Quality** |',
    '- In the dark, the volume keys', '- Under Sleep Button Lock', '- Brick: the Mute Switch',
    '**Rotate** turns the picture on the Zero 40',
]

# A section written anew: its heading stays, up to the next one.
SECTIONS = {
    'System Settings': '''| Row | Does |
|---|---|
| **Android Settings** | opens Android's |
| **Use as Home Screen** | plorp instead of Android's launcher, or not |
| **plorp Folder** | where games, saves and media are. See [Where files go](guide.md#where-files-go) |
| **Hidden Apps** | the apps left out of the Apps shelf |
| **Shortcuts** | what START, MENU and SELECT open. See [Shortcuts](#shortcuts) |
| **Swap Buttons** | `off`, `A/B in menus` (B confirms and A goes back, Muse+ and the in-game menu included; games keep their buttons) or `A/B and X/Y` (menus and games; the One35\'s default) |
| **Quit** | quits or restarts plorp, music too. As the home screen it always restarts |

Wi-Fi, Bluetooth, sound outputs, volume, brightness, sleep and the clock are Android's.
''',
}

SWAP = [
    # The buttons
    ('a menu for where you are: the plorpOS menu (systems row), the system menu (a shelf), the in-game menu (a game)',
     'the Apps shelf, and pressed again back to where you were; in a menu or a game, the menu'),
    ('| **MENU**, held 0.7 s | the game switcher. A tap still opens the menu, on release |', '| **MENU**, held 0.7 s | the game switcher |'),
    ('| **START** | nothing, until you give it something |',
     '| **START** | a menu for where you are: the plorp menu (systems row) or the system menu (a shelf) |'),
    ('shelf, a game, Muse+, anywhere; Touch on touch screens), drawn for your', 'shelf, a game, Muse+, anywhere, touch), drawn for your'),
    ('**MENU > Controls** has all of this', '**START > Controls** has all of this'),
    ('- A quick tap with two fingers = X (game details), with three = a MENU press.',
     '- A quick tap with two fingers = X (game details), with three = SELECT.\n- A finger held still = Y (favorite).\n'
     '- A swipe in from the left or right edge = one step back; in a game, the menu.'),
    ('- Pinch two fingers together = the same as the bottom edge. Spread', '- Pinch two fingers together = MENU held. Spread'),
    ('- In a game: the two edge swipes and the pinch. Not the pinch in a DS game on\n'
     '  the RG Rotate and the Zero 40, where the fingers are the game\'s.\n'
     '- In a game, a long press opens the in-game menu on the RG DS and the RG Rotate\n'
     '  (on the Rotate, not in a DS or PokeDaisy game).\n',
     '- The three-finger tap, the pinch and the edges work in a game too.\n'),
    # The menus
    ('# The plorpOS menu', '# The plorp menu'),
    ('MENU on the systems row: Play Time, Wi-Fi, Bluetooth ([Audio](#bluetooth)),\nNetwork Services,',
     'START on the systems row: Wi-Fi and Bluetooth (they open Android\'s), Play Time,\nNetwork Services,'),
    ('| **Check for update** |', '| **Check for Updates** |'),
    ('[below](#check-for-update)', 'gets a new plorp. See [Updates](guide.md#updates)'),
    ('**MENU > Network Services > Over The Hare**', '**START > Network Services > Over The Hare**'),
    ('| **Start** | `Off` |', '| **Start** | `Menu` |'),
    ('| **Menu Press** | `Menu` |', '| **Menu Press** | `Apps` |'),
    ('| **Menu Hold** | `Switcher`. On touch screens **Menu Hold (Bottom Swipe)** |', '| **Menu Hold, Pinch In** | `Switcher` |'),
    ('| **Select** | `Muse+`. On touch screens **Select (Top Swipe)** |', '| **Select, 3-Finger Tap** | `Muse+` |'),
    ('- Each of the first four can be `Menu`, `Switcher`, `Muse+` or `Off`. One of\n  them',
     '- Each can be `Menu`, `Apps`, `Switcher`, `Muse+` or `Off`. One of\n  them'),
    ('- The button that opened something closes it.\n',
     '- The button that opened something closes it.\n- **Menu Press** on `Apps` counts on the shelves only: elsewhere it is the menu.\n'),
    ('**Menu Hold** and the two swipes do what their row says', '**Menu Hold**, the pinch and the three-finger tap do what their\n  row says'),
    (' Art is in `plorpOS/cards/` |', ' |'),
    ('its own (MENU > Layout)', 'its own (START > Layout)'),
    ('which shelves have a card on the systems row: Ports, Muse+, Video, every system with games',
     'which shelves have a card on the systems row: Muse+, Video, Apps, every system with games'),
    ('Favorites stays first, Video and Muse+ last |', 'Favorites stays first, Video and Muse+ last; Apps comes after the systems, in `A-Z` by its letter |'),
    ('- Sizes start at `100%`, `90%` on the RG DS, the 4:3 H700s and the Zero 28,\n  `80%` on the Brick Pro.', '- Sizes start at `70%`.'),
    ('the last\n  ten boots\' logs, with network, headset and account names masked.', 'plorp\'s\n  logs, this start\'s and the last one\'s, with account names masked. Add it to a bug report.'),
    ('| **Scraping** | below |\n', '| **Scraping** | below |\n| **Core Downloader** | gets, updates and removes cores. See [Cores](guide.md#cores) |\n'),
    ('shakes the motor. Greyed where there is none (motors: Bricks, H700s, RG Rotate, Miyoo Mini Flip) |', 'shakes the pad or the device |'),
    ('- Favorites and Ports follow Gamelist Layout too', '- Favorites follow Gamelist Layout too'),
    ('MENU on a shelf of games. That system only.', 'START on a shelf of games. That system only.'),
    ('| **Reset Overrides** | on Ports only for Governor. **Reset All**', '| **Reset Overrides** | **Reset All**'),
    ('On Favorites the menu is only Sort By and Layout.', 'On Favorites the menu is only Sort By and Layout, on Apps those and Hidden Apps.'),
    ('Nintendo DS (and some systems on some devices); PICO-8', 'Nintendo DS; PICO-8'),
    ('A opens the list. Greyed on native PICO-8 on the Mini Flip |', 'A opens the list |'),
    ('Dreamcast, PSP, Nintendo 64 and, on the RG DS and GKD, PlayStation (Edge Coverage: N64 only)',
     'Dreamcast, PSP and Nintendo 64 (Edge Coverage: N64 only)'),
    ("this game's own settings. On Ports, and on native PICO-8 on the Mini Flip, only Governor |", "this game's own settings |"),
    ("Removes the file; saves stay. On Ports, PortMaster's uninstall, saves included |", 'Removes the file; saves stay |'),
    ('Controller (PlayStation), Shader,\nGovernor, Hotkeys,', 'Controller (PlayStation), Shader,\nHotkeys,'),
    # In a game
    ('PSP 1x / 2x / 3x, Nintendo 64\nNative / 2x / 3x, PlayStation Native / 2x on the RG DS and GKD) trades',
     'PSP 480x272 / 960x544 / 1440x816,\nNintendo 64 Native / 2x / 3x) trades'),
    (' The Brick, Zero 40 and Zero 28 start Dreamcast at 320x240.', ''),
    ('On a unit without sticks (the plain Brick), hold', 'On a device without sticks, hold'),
    ('The Saturn\'s default, the same on every device: A on', 'The Saturn\'s default: A on'),
    ('DSperate-lr (default)', 'DSperate (default)'),
    ('- **Layout** sets how the two screens sit: per shelf', '- **Layout** sets how the two screens sit: `Overlay`, `Offset`, `Even Split` or\n  `Single Screen`. Per shelf'),
    ('- No rewind, except on the GKD and RG Rotate. Save states work.', '- No rewind. Save states work.'),
    ('- `.z64`, `.n64` or `.v64` in `Roms/Nintendo 64/`. No BIOS.\n- On every device but the Mini Flip and RG Nano.\n',
     '- `.z64`, `.n64` or `.v64` in `Roms/Nintendo 64/`. No BIOS.\n'),
    ('- On every device but the Mini Flip and RG Nano.\n- Button defaults are in the Controls section above.',
     '- Button defaults are in [Button Mapping](#button-mapping) above.\n- No rewind. Save states work.'),
    ('  they are there.\n- On every device but the Mini Flip and RG Nano.\n', '  they are there.\n'),
    ('is 640x480 by default, 320x240 on the Brick, Brick Pro, Zero 40\n  and Zero 28.', 'is 640x480 by default.'),
    ('`Roms/PSP/`. No BIOS.\n- On every device but the Mini Flip and RG Nano.\n', '`Roms/PSP/`. No BIOS.\n'),
    ('- A bonus system: 2D and lighter 3D games run at full speed, heavy 3D (God of\n  War, racing games) runs slower.',
     '- A bonus system: how well heavy 3D (God of War, racing games) runs depends on your\n  device.'),
    ('kept in `.userdata/` (not\n  synced) and later', 'kept in `.userdata/`\n  and later'),
    (' They are not synced.', ''),
    ('Copy them to the card in a computer: Over', 'Copy them to the card yourself: Over'),
    ('Version, address, battery, uptime.', 'Version, address, battery, licenses.'),
    # Muse+
    ('**Gapless Playback**, **Bluetooth Quality** (below). Not on the Flip |', '**Gapless Playback** (below) |'),
    ('| **Playback Settings** | screen-off, lock and rewind settings (below) |', '| **Playback Settings** | sleep timer and rewind settings (below) |'),
    ('MENU anywhere in Muse+:', 'MENU or START in Muse+:'),
    ('  RG Rotate: a long press does what X does here.\n', ''),
    ('pause, at file change and at power-off.', 'pause and at file change.'),
    ('Then playback pauses and the device\n  sleeps.', 'Then playback pauses and Android\n  turns the screen off.'),
    ('- **Seek**: a hold, as Left/Right above. On a volume key it starts after the\n  hold; in a game, where the hold can\'t be timed, it is a skip.\n\n',
     '- **Seek**: a hold, as Left/Right above.\n'),
    ('### Screen off', '### Playback and audio'),
    ('Profiles are Equalizer APO `ParametricEQ.txt` files in `plorpOS/EQ`, named as the menu lists them: on '
     '[squig.link](https://squig.link) pick your headphones, then Equalizer > Export, or download one from AutoEQ. ', ''),
    ('Not on the Miyoo Mini Flip. A free Plex account', 'A free Plex account'),
    ('### Jellyfin\n\nNot on the Miyoo Mini Flip.\n', '### Jellyfin\n'),
    ('- **Tailnet Server**: your server\'s tailnet address (`100.10.0.0:32400`),\n  tried first while [Tailscale](#tailscale) is on.\n', ''),
    ('- Away from home without Tailscale it uses', '- Away from home it uses'),
    ('- **Tailnet Server** as Plex\'s (`100.10.0.0:8096`). A wrong server is refused\n'
     '  ("Not a Jellyfin server", "Not the same server"). Empty turns it off.\n', ''),
    ('  use Tailscale or a reverse proxy.', '  use a VPN or a reverse proxy.'),
    ('Resync Library, **Server**,\n  **Tailnet Server**, Sign Out.', 'Resync Library, **Server**,\n  Sign Out.'),
    ('- **Tailnet Server** (`100.10.0.0:13378`) is used while\n'
     '  [Tailscale](#tailscale) is on. Signing in at a tailnet address fills it in.\n', ''),
    # Video
    ('Movies and TV shows from the card, Plex and Jellyfin. The card is beside Muse+\n(not on the Miyoo Mini Flip or the RG Nano).',
     'Movies and TV shows of your own, from Plex and from Jellyfin. The shelf is beside Muse+.\n'
     'Touch while playing: see the [guide](guide.md#playing).'),
    ('and asks first.\n1080p at 60 fps plays at about 36 pictures a second on the Brick family, the\n'
     'Zeros, the H700s and the RG DS, or at up to 60 if it is a phone\'s or a game\ncapture\'s. The GKD and the RG Rotate show all 60.',
     'and asks first.'),
    ('Subtitle Delay, Aspect, Rotate (Zero 40), Next Episode', 'Subtitle Delay, Aspect, Next Episode'),
    ('lets a paused video sleep, or power off,\nafter the time set for the rest of plorpOS. On the charger it stays on.',
     'lets Android turn the screen off\nwhile a video is paused.'),
    ('downloaded with **Download Converted** (**Converted Copy** on the Zero 40), which\nshows', 'downloaded with **Download Converted**, which\nshows'),
]

# What must not be left: other devices, and what plorp has not.
FOREIGN = re.compile(r'Brick|Miyoo|Mini Flip|the Flip|Nano|RG DS|RG Rotate|H700|RG35|Zero \d|GKD|plorpOS|install-|install\s+guide|'
                     r'Governor|\bPorts\b|PortMaster|Tail(net|scale)|Syncthing|POWER|Mute Switch|Auto (Off|Sleep)|[Vv]olume key|charger')
HEAD = re.compile(r'^(#+) (.*)$', re.M)


def stop(what):
    sys.exit(f'make-manual: {what}\nThe guide changed: see the rules in tools/make-manual.py.')


def section(text, title):
    """Where a section starts, where its text does, and where it ends."""
    heads = [m for m in HEAD.finditer(text) if m[2] == title]
    if len(heads) != 1:
        stop(f'{len(heads)} sections "{title}", not one')
    h = heads[0]
    end = next((m.start() for m in HEAD.finditer(text, h.end()) if len(m[1]) <= len(h[1])), len(text))
    return h.start(), h.end(), end


def drop(text, start):
    lines = text.split('\n')
    at = [i for i, l in enumerate(lines) if l.startswith(start)]
    if len(at) != 1:
        stop(f'{len(at)} lines start with "{start}", not one')
    i = j = at[0]
    j += 1
    if start.startswith('- '):
        while lines[j].startswith('  '):
            j += 1
    elif not start.startswith('|'):
        while lines[j]:
            j += 1
    return '\n'.join(lines[:i] + lines[j:])


def slug(title):
    return re.sub(r'[^\w\- ]', '', title.lower()).replace(' ', '-')


def make():
    text = SRC.read_text()
    text = text[section(text, 'Installing')[0]:]
    for title in CUT:
        a, _, b = section(text, title)
        text = text[:a] + text[b:]
    for title, new in SECTIONS.items():
        _, a, b = section(text, title)
        text = text[:a] + '\n\n' + new + '\n' + text[b:]
    for start in DROP:
        text = drop(text, start)
    for old, new in SWAP:
        if text.count(old) != 1:
            stop(f'{text.count(old)} times, not once: "{old}"')
        text = text.replace(old, new)
    text = re.sub(r'\n{3,}', '\n\n', INTRO + '\n' + text).rstrip('\n') + '\n'

    bad = [l for l in text[len(INTRO):].split('\n') if FOREIGN.search(l)]
    if bad:
        stop('not plorp\'s:\n  ' + '\n  '.join(bad))
    slugs = {slug(m[2]) for m in HEAD.finditer(text)} | set(re.findall(r'<a id="([^"]+)"', text))
    there = {slug(m[2]) for m in HEAD.finditer((ROOT / 'docs/guide.md').read_text())}
    for link in re.findall(r'\]\(([^)]+)\)', text):
        page, _, name = link.partition('#')
        if not (link.startswith('https://') or (page == '' and name in slugs) or (page == 'guide.md' and (not name or name in there))):
            stop(f'a link to nowhere: {link}')
    return text


text = make()
if '--check' in sys.argv[1:]:
    if not OUT.exists() or OUT.read_text() != text:
        sys.exit('make-manual: docs/manual.md is out of date: run tools/make-manual.py')
else:
    OUT.write_text(text)
    print(f'{OUT.relative_to(ROOT)}: {len(text.splitlines())} lines')
