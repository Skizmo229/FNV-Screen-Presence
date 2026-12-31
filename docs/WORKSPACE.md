# The workspace

This page is for anyone who wants to run the tools: it says what the workspace is and what has to be in it.

Some of what the tools need can't be in this repository, because it belongs to the game, or is made from the game's
dialogue, or is simply too large. It lives in a folder of your own, the workspace. `local.toml` names it (copy
`local.example.toml`). The tools read the rest straight from the installed game.

You need no workspace to build the plugin and to run the unit tests of the tools. You need it to draw the faces, to cut
videos, to run the plugin's tests, and to pack the mod.

Commands that begin with `python -m screenpresence` have to be started in the folder `tools`.

## Faces

The game's pictures. They are in three archives in its `Data` folder: `Fallout - Textures.bsa`, for Yes Man's big screen
`Fallout - Textures2.bsa`, and for the robots of Old World Blues `OldWorldBlues - Main.bsa`. This unpacks every file of
an archive that has `securitron` in its path:

    python -m screenpresence.fnv.bsa "<Data>/Fallout - Textures.bsa" securitron --extract <folder>

| in the workspace | in the game, below `textures\` |
|---|---|
| `faces/victor/neutral.dds`, `alert.dds` | `creatures\securitron\victor_neutral.dds`, `victor_alert.dds` |
| `faces/jane/neutral.dds`, `alert.dds` | `creatures\securitron\jane_neutral.dds`, `jane_alert.dds` |
| `faces/marilyn/neutral.dds`, `alert.dds` | `creatures\securitron\marilyn_neutral.dds`, `marilyn_alert.dds` |
| `faces/police/neutral.dds`, `alert.dds` | `creatures\securitron\police_neutral.dds`, `police_alert.dds` |
| `faces/army/neutral.dds`, `alert.dds` | `creatures\securitron\infantry_neutral.dds`, `infantry_alert.dds` |
| `faces/yes_man/neutral.dds`, `alert.dds` | `creatures\securitron\yesman_neutral.dds`, `yesman_alert.dds` |
| `faces/yes_man/big_screen.dds` | `dungeons\nvlucky38\nvpenthousemetalconsolescreenyesman.dds` |
| `faces/muggy/neutral.dds` | `nvdlc03\creatures\nvsecuritron\muggy_d.dds` |
| `faces/broken/berserk.dds`, `no_signal.dds` | `nvdlc03\creatures\nvsecuritron\beserksecuritron_d.dds`, `nullsecuritron_d.dds` |

Victor's two pictures have to be enlarged to 1024 x 1024 points, because the lines of his hat and face are traced from
them; the game's have 256 x 256. The others are used as they are.

Marilyn only talks if a mod gives her a voice. Her lines are those of [Marilyn Vanilla Restoration -
Improved](https://www.nexusmods.com/newvegas/mods/72209): the folder `other_mods/marilyn_restored` has that mod's files
as they are installed, `Marilyn Restored.esp` and `Sound`. In [Trooper's Uncut
Merge](https://www.nexusmods.com/newvegas/mods/95700) she says the same in other recordings, and two short lines more:
the folder `other_mods/trooper_uncut` has its `Trooper Uncut.esm` and `Trooper Uncut.bsa`. None of these files is in our
download.

What was found out about the recordings. The game's dialogue can be read from the first four of these files, in words or
in sounds ("HH EH L OW"), so they can't be in the repository. The faces can't be made without the first two.

| in the workspace | what | made by |
|---|---|---|
| `faces/<who>/words.json` | when each word is heard: `{line: [[from, to, word], ...]}` | `python tools/sp.py lips words <who>` |
| `faces/<who>/sounds.json` | when each sound is spoken: `{line: [[from, to, sound, word number], ...]}` | `python tools/sp.py lips finish <who>`, after `hear`, `locate` and `align` |
| `faces/<who>/sounds_by_hand.json` | the same for lines whose sounds had to be put right; they come before those of `sounds.json` | written by hand, with the help of `lips listen` and `lips picture` |
| `faces/<who>/heard_otherwise.json` | where a voice says something else than the script, for `lips repair` | written by hand |
| `faces/<who>/approved.json` | a fingerprint of every line that was judged good, so that it doesn't change by accident | `python -m screenpresence.faces.acting.check <who> --approve <line>` |
| `lips/` | what the steps of `lips` hand to each other, and the speech models; can be deleted | `python tools/sp.py lips --help` says how |

## Mr. House

| in the workspace | what |
|---|---|
| `house/clips/` | the finished clips: one `<voice file>.mp4` per line, `<voice file>_rest.mp4` for his rest after it, `_idle.mp4` |
| `house/clips_new/` | clips that nobody has approved yet |
| `house/dam/clips/`, `house/dam/screens/` | the same for his robot and for the screens at Hoover Dam |
| `house/*.csv` | his script, and the lines that nothing in the game plays; made by `house script` and `house unheard` |
| `house/audio/` | every recording as a WAV file |
| `house/chunks/`, `house/chunks_1min/` | recordings joined to speeches, and to pieces of about a minute |
| `house/chunks_short/`, `house/dam_short/`, `house/panel_short/` | the pieces that were put together by hand (`data/house/`), with what the generator is asked for |
| `house/heygen_queue/` | the list of what is still to be made |
| `house/generated/` | the videos as the generator gave them, whole |
| `house/elijah/` | the same for Father Elijah |
| `house_inputs/` | the portrait for the generator, the tint table, the still body for hiding hands |
| `release/` | the small copies of the clips that go into the download |
| `mod_textures/` | the two still pictures of the main download |

[MAKING-VIDEOS.md](MAKING-VIDEOS.md) says how they are made.

## Judging lines

`review/<who>/` keeps the verdicts and notes, and which version of a line they belong to.
[JUDGING-LINES.md](JUDGING-LINES.md) lists its files.

## Filming

Only for filming the mod in the game. The tools make all of it, except for the music.

| in the workspace | what |
|---|---|
| `filming/takes/` | the recordings of the trailer's shots, each with notes and a few of its pictures |
| `filming/trailer/` | the finished trailer, and a picture of every shot |
| `filming/checks/` | recordings of things that no test can show |
| `filming/voices/` | the voices of the shots, taken out of the game's archives |
| `filming/obs/`, `filming/raw/`, `filming/control/` | the copy of OBS, what it is recording, and the signals between the tools |
| `filming/music.mp3` | music for the trailer, if you want some (or .wav, .ogg, .flac) |

[FILMING.md](FILMING.md) says how it is done.
