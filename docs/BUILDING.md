# Building Screen Presence

This page is for anyone who wants to build the plugin, make its data, run the tests, or pack the mod.

Everything goes through one command line: `python tools/sp.py <command>`; `python tools/sp.py --help` lists the
commands. What the tools make goes into `build/` and `dist/`, which are not in git.

## What you need

| for | |
|---|---|
| the plugin and its tests | Visual Studio 2022 or newer, or its Build Tools, with "Desktop development with C++" |
| the tools | Python 3.11 or newer; `python -m pip install -r requirements.txt` |
| faces, videos | [ffmpeg](https://ffmpeg.org/) on the path; the installed game; a workspace ([WORKSPACE.md](WORKSPACE.md)) |
| Mr. House's videos, finding sounds in recordings | more packages, see the end of `requirements.txt` |

Copy `local.example.toml` to `local.toml` and write into it where the game, the workspace and Mod Organizer are.

The faces are made from the game's pictures and from the times at which every word and sound is spoken. Both have to be
in the workspace before `faces` can run, and [WORKSPACE.md](WORKSPACE.md) says how they get there. Finding the times
(`python tools/sp.py lips --help`) needs a graphics card that PyTorch can use.

## Step by step

```
python tools/sp.py build            the plugin, the test programs, the small tools
python tools/sp.py faces all        the file of every face: build/faces/ScreenPresence_<Name>.dat (some minutes)
python tools/sp.py cameras          the pictures of the security cameras
python tools/sp.py mod              the mod as it is installed: build/mod
python tools/sp.py test             the tests of the plugin and of the tools
python tools/sp.py package          the two downloads: dist/ (with --main only the first, without the videos)
```

Building only the plugin (`python tools/sp.py build -Target Plugin`) takes half a minute and needs neither the game nor
a workspace.

`python tools/sp.py install` says how it would put the mod into the Mod Organizer that `local.toml` names, for trying it
in the game; `install --apply` does it. [RELEASING.md](RELEASING.md) is the checklist for a new version.

## The tests

The plugin can be tested without the game: the test programs make up a piece of it in memory, and look at what the
plugin puts on the screens there. [TESTING.md](TESTING.md) says what each one checks, and what can only be seen in the
game.

The tools have unit tests of their own. `python tools/sp.py test --only tools` runs them, without the game and without a
workspace.

## Changing something

| you want to change | edit | then |
|---|---|---|
| how a robot feels in a line | `data/faces/<who>/moods.txt` | `faces <who>`, `mod` |
| how a word is pronounced | `data/faces/<who>/lexicon.txt` | `lips`, `faces <who>`, `mod` |
| a drawing | `tools/screenpresence/faces/drawing/` | `faces <who>`, `mod` |
| a setting | `settings/config.*`, `ScreenPresence.ini`, `packaging/settings.py` | `build`, `menu`, `menu docs`, `mod` |
| one of Mr. House's videos | [MAKING-VIDEOS.md](MAKING-VIDEOS.md) | `mod` |
