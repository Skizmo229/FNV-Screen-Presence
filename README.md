# Screen Presence - Animated Mr. House and Securitrons

This README is for players: what Screen Presence does, what it needs, and how to install, set up and remove it.

Screen Presence is a mod for Fallout: New Vegas. Mr. House's still picture on his big screen becomes a video portrait
whose lips move with every line he says in the game, and the Securitrons get living faces: Victor, Jane, Yes Man, Muggy,
the police and the army talk in time with their voices, show what they feel, and look at you.

It is an [xNVSE](https://github.com/xNVSE/NVSE) plugin. There is no .esp: it takes no slot in your load order, edits no
records, and stores nothing in your saves.

**Download:** [Screen Presence on Nexus Mods](https://www.nexusmods.com/newvegas/mods/101292). What is new is in
[CHANGELOG.md](CHANGELOG.md).

## What it does

- **Mr. House** has a lip-synced video for every line: 555 on the big screen in the Lucky 38, and 21 more on his robot
  at Hoover Dam and on the screens in the dam's power plant. While he waits for your answer he watches you and blinks.
  Conversations run without cuts or gaps.
- **Victor, Jane, Yes Man, Muggy, the police and the army** are animated in their own cartoon style: lips drawn to every
  line, moods that follow what they say, and smoke from Victor's cigarette and the soldiers' cigars.
- **Marilyn** has a face too, for those who have her: the game never shows her, but [Marilyn Vanilla Restoration -
  Improved](https://www.nexusmods.com/newvegas/mods/72209) and [Trooper's Uncut
  Merge](https://www.nexusmods.com/newvegas/mods/95700) bring her back beside Jane, and her lips move to the voice lines
  of both.
- **They live when nobody talks.** They blink, look around, follow you with their eyes, and scan the place when
  something has alerted them.
- **Red alert.** In a fight their screens turn red, and the police siren chirps. The siren is the game's own sound,
  which the game itself only uses in its intro film.
- **Hits count.** They flinch, heavy damage tears the picture, and when they die the screen goes off like an old
  television.
- **Screens break.** Hit the screen itself and the glass cracks, worse and worse until pieces are missing. A pulse
  weapon leaves only snow on it, until the face fights its way back.
- **Curved glass.** The screens look like the thick glass of an old television: darker towards the edge, with light on
  the rim. On the robot closest to you and on the big screens, it changes as you walk around them.
- **Scan lines.** Fine lines across the pictures, as on an old television. They can be darker, or switched off.
- **Colored screens,** if you like them: amber, green, blue or any color you pick instead of grey, for all Securitrons
  or for each kind by itself.
- **Calmer screens.** In the original game every robot's picture rolls and crackles about every seven seconds, and
  robots that stand together do it in the same moment. Here each robot has moments of its own, every 16 to 24 seconds.
  You decide how often, how strong, or never; the original's way can be switched back on.
- **Small things.** Snow while a robot gets another face, flickering broken Securitrons in Old World Blues, moving
  security cameras beside Mr. House, and Victor's lines in a fight, most of which the original game never plays.

Father Elijah's two screens in Dead Money are not in it yet.

## Requirements

| | |
|---|---|
| Fallout: New Vegas | `FalloutNV.exe` 1.4.0.525. On any other the plugin stays inactive. |
| [xNVSE](https://github.com/xNVSE/NVSE) | 6.4 or newer |
| Windows | Its own video decoder is used for Mr. House. The "N" editions of Windows need Microsoft's Media Feature Pack. Linux and Proton are not tested. |
| Old World Blues | only for Muggy and the broken Securitrons |
| The Mod Configuration Menu, MCM Extender and UIO | only for the settings menu in the game. Without them, edit the settings file. |

## Install

There are two downloads. Install both with your mod manager, like any other mod:

1. **Screen Presence**: the faces of the Securitrons, the effects and the settings menu. Mr. House keeps a still
   picture.
2. **Screen Presence - Mr. House's videos** (about 2.9 GB): his videos. It needs the first one.

The order in the mod list doesn't matter, except that no other mod may replace Screen Presence's own files.

**With Wrye Bash** there is one more step, because it leaves out folders that it doesn't know. Here those are
`ScreenPresence`, which has Mr. House's videos, and `MCM`, which has the settings menu. In the Installers tab,
right-click each of the two packages, tick "Has Extra Directories", and then choose "Anneal", or "Install" if it isn't
installed yet. Afterwards there are about 600 files in `Data\ScreenPresence\clips`.

## Settings

All 86 settings are in the pause menu under Mod Configuration > Screen Presence, on six pages. Most changes count as
soon as you leave the menu. The same settings are in `Data\NVSE\Plugins\ScreenPresence.ini`, with a comment on each.
[docs/SETTINGS.md](docs/SETTINGS.md) lists them.

- Every face can be switched off by itself; then you see the game's own picture, or that of another mod.
- Every effect can be made rarer, weaker, or switched off, the original game's as well.
- **If flickering pictures are a problem for you,** set `ScreenEffects=0` (in the menu: "All screen effects"): nothing
  on any screen flickers, slips, tears, rolls or snows any more.

## Compatibility

- Works with [YUP](https://www.nexusmods.com/newvegas/mods/51664) and with [Viva New
  Vegas](https://vivanewvegas.moddinglinked.com/) (tested with its extended list).
- Works with [Marilyn Vanilla Restoration - Improved](https://www.nexusmods.com/newvegas/mods/72209) and with [Trooper's
  Uncut Merge](https://www.nexusmods.com/newvegas/mods/95700): Marilyn's face moves and talks as the others do. The mods
  can be installed in any order. Mr. House's videos fit the voices of the second one too; only one line, which it lets
  him say once more, has none.
- Works with [Vegas Shaders](https://www.nexusmods.com/newvegas/mods/100538) 1.1.8, and since 1.0.6 also with its test
  version "Beyond Edition" (tried with alpha 14).
- Mods that only replace the pictures on these screens are covered while a face is on.
- **Not together with** [NV Securitrons Lip Sync](https://www.nexusmods.com/newvegas/mods/74232) and [Securitrons On
  Alert](https://www.nexusmods.com/newvegas/mods/69245): they change the same screens. Screen Presence has lip sync and
  red alert screens of its own.
- It is made for the English voices. In another language the lips don't match.

## If something is wrong

The plugin writes `ScreenPresence.log` into the folder of `FalloutNV.exe`.

| What you see | What to do |
|---|---|
| No `ScreenPresence.log` | xNVSE isn't running, or the mod isn't enabled. In the console, `GetNVSEVersion` has to answer with a number. |
| Mr. House doesn't move | The second download is missing, Wrye Bash has left out its folder (see [Install](#install)), or `AutoPlay=0`. The log says how many of his clips it has found. |
| There is no settings menu | One of the three mods for it is missing (see [Requirements](#requirements)), or Wrye Bash has left out the folder `MCM` (see [Install](#install)). |
| A robot keeps its old face | It is switched off in the settings, or another mod gives that robot a picture with another name. |
| "Media Foundation failed to start" | Install the Media Feature Pack for your edition of Windows. |

For a report, see [CONTRIBUTING.md](CONTRIBUTING.md#reporting-a-problem).

## Uninstall

Remove the two mods. Nothing stays behind.

## How it was made

- **Mr. House's videos** were generated with [HeyGen](https://www.heygen.com/) from one picture of him and the game's
  own recordings. Every line was watched and approved by hand.
- **The faces of the Securitrons** are drawn by the programs in this repository, after the pictures of the game.
- **No voice is generated.** Every word is the game's original recording, played by the game. No actor's voice was
  copied, and no voice files are in the downloads.
- The code was written with an AI assistant, directed and tested by the author.

[docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md) explains it. To build the mod yourself, start with
[docs/BUILDING.md](docs/BUILDING.md).

## Credits

- [Mr.House Upscale](https://www.nexusmods.com/newvegas/mods/69448) by Afterwards: the picture that all of Mr. House's
  videos were made from.
- [Nehred](https://www.nexusmods.com/newvegas/users/2867679): the enlarged picture of Victor that his hat and face were
  traced from.
- [Marilyn Vanilla Restoration - Improved](https://www.nexusmods.com/newvegas/mods/72209), which brings Marilyn back and
  gives her a voice. Her lips are drawn to its recordings, and to those of [Trooper's Uncut
  Merge](https://www.nexusmods.com/newvegas/mods/95700).
- The xNVSE team; and jazzisparis for JIP LN NVSE, whose published source showed how the game keeps its screens and
  sounds.
- Pelinor for MCM, Stentorious for MCM Extender.
- Obsidian Entertainment, and the voices of New Vegas.

## Licence

The code is free software under the GPL-3.0-or-later ([LICENSE](LICENSE)). Parts of other origin are listed in
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). Fallout: New Vegas and everything in it belong to Bethesda Softworks;
this is a fan project without any connection to them.
