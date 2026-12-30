# Filming in the game

This page is for anyone who wants to film the mod in the running game: for a trailer, or to look at something that no
test can show.

The tools start the game, go from place to place, move the camera, let a robot speak, record it, check the recording,
and cut the trailer from the takes. Nobody has to touch anything meanwhile. They are in `tools/screenpresence/filming`:

```
python tools/sp.py film <command>
```

## What you need

- The game with xNVSE, JIP LN NVSE and JohnnyGuitar NVSE, in a Mod Organizer 2 profile in which Screen Presence is on;
  Old World Blues for the shots of Muggy.
- A saved game that lets you go everywhere, best in the Lucky 38.
- OBS Studio 30.1. It is copied, and your own OBS and its settings are never touched.
- A screen of at least 2560 x 1440 and an NVIDIA graphics card: OBS and ffmpeg use its encoder.
- ffmpeg on the path, and the settings in the section `[filming]` of `local.toml`
  ([local.example.toml](../local.example.toml) explains them).

## Keyboard and mouse are locked

While the game is filmed, a key or a movement of the mouse would be in the picture. So they are locked from the start
of the game to its end. A sign at the top left of the screen counts down 15 seconds before, says how to get out, and
stays there.

**Esc three times** ends everything and gives the computer back. So do Ctrl+Alt+Del, Ctrl+Shift+Esc, Ctrl+Shift+End
and the Task Manager. All of this counts from the moment the sign appears: during the countdown it stops everything
before anything is locked. The lock also opens when the filming is over, when the game is gone, and after 40 minutes
at the latest. If Windows doesn't allow the lock, nothing is filmed, and the message says why.

With a remote control program, the keys and the mouse are not locked, because Windows takes them for those of a program.
The ways out above work there too.

Four rules are built in, and a change must keep them:

- The way out is told before the lock closes, it works from that moment on, and everything somebody would try is a way
  out.
- The game runs in a window, never in full screen: in full screen it covers the sign.
- After you have asked for the computer, nothing pulls the game in front again.
- Only a game that these tools have started is ever closed.

## The trailer

```
python tools/sp.py film install        once, and after each new version of the mod
python tools/sp.py film all            films every shot: about eight minutes
python tools/sp.py film cut            puts the trailer together
```

Close the game and Mod Organizer before `install` and `all`. `install` makes a mod and a profile "Screen Presence
Filming" in Mod Organizer. The profile is a copy of the one that `local.toml` names, with the game in a window. The mod
has its usual settings there, whatever you have chosen in the menu, but its own glitches are off: so every take looks
the same.

Everything is written into the folder `filming` of the workspace: `takes` has the recordings, `trailer` the finished
film and a picture of every shot for the mod's page.

`cut` takes the newest good take of each shot. `cut vic=2` takes another one, `cut --sound` makes only the sound anew.
Music: put a file `music.mp3` (or .wav, .ogg, .flac) into `filming`; it goes under the voices by itself. If
`local.toml` names a teaser, a card announces it at the end; `cut --no-teaser` leaves it out.

Before you upload a film, read Bethesda's rules for videos with the game's sound.

### Shot by shot

The game can stay open while you change a shot and film it again:

```
python tools/sp.py film start
python tools/sp.py film still vic      two pictures: where the camera starts, and where it ends
python tools/sp.py film film vic       films it (without a name: every shot)
python tools/sp.py film stop
```

`list` prints the names. A shot is a few lines in `shots.py`: a place, the hour, how the camera looks at the screen at
the start and at the end, and the voice files. `ScreenView(145, -18, -7, 50)` means: 145 units away, 18 degrees to one
side, 7 degrees below, with a field of view of 50. The camera is worked out from where the robot's screen is, so the
first try is usually nearly right.

## Looking at the mod

The checks film things that somebody has to look at. They are not for the trailer. `glitches on` switches the mod's
own glitches on, which `install` has switched off.

```
python tools/sp.py film glitches on    before "start"; "off" again for the trailer
python tools/sp.py film start
python tools/sp.py film check waiting interrupting
python tools/sp.py film stop
```

| check | what to look at |
|---|---|
| `waiting`, `soldiers` | the glitches that come now and then; each of the four soldiers has his own times |
| `interrupting` | Mr. House is interrupted, in the middle of a word and while he waits: a glitch hides the jump |
| `yes_man_screen` | Yes Man on Mr. House's screen |
| `house_robot`, `dam_screens`, `dam_screens_behind` | Mr. House at Hoover Dam: his robot, and the screens from both sides |
| `berserk` | a berserk robot of Old World Blues |
| `glass_robot`, `glass_house` | the camera goes round a screen: the curved glass from both sides |

Each gives a video and what the plugin has written into its log meanwhile, in `filming/checks`.

`cries <recording>` tells whether the player cries out in a recording, which must not happen in a shot with an
explosion.

## How it works

**Talking to the game.** The helper mod in `game_scripts` has only text scripts, which JIP LN's script runner starts.
`Poll.gek` looks every frame for the next numbered file in `<game>/ScreenPresenceFilming/live`, runs it, and writes
how the game is into `state.txt`. So Python can let the game do anything a script can do, and knows when it is done.
All of that is kept in temporary variables: nothing gets into a save.

**The camera** is the player, in first person, without collision, unseen and unhurt. `Glide.gek` moves them from one
place to another; for a longer way `Track.gek` follows a list of views, twenty a second, which Python has worked out:
a walk with its steps, or being thrown back by an explosion.

**The voices** are the game's own files, played at the robot (`PlaySound3DFromPath`), so the plugin sees them as it
always does. Mr. House in the shot `meet` is different: there the game lets him greet by itself. When he speaks by
himself, the plugin knows it half a second before the first sound and moves him into the line; a voice that a script
plays comes without notice, and he jumps.

**The recording.** `obs_control.lua` runs in the copy of OBS and starts and stops it. OBS takes the picture from the
game itself, so no other window is ever in it, and only the game's sound.

**The check of a take.** A script can't tell whether a voice was really played. So the voice is looked for in the
recording. If it is there, its likeness is between 0.65 and 1, otherwise below 0.1. A take also must not stutter:
fewer than 1 % of its pictures are repeated, and none stands still for longer than two. And in quiet places nobody else
may speak right before or after the line: sometimes somebody in the next room does. A take that isn't good is
filmed again; after three takes the best one counts.

**The cut** lies at the voices that were found. Nothing is set by hand.

## Good to know

- A save is loaded before the player goes anywhere. From the main menu, the game first shows a dozen message boxes of
  the add-on packs.
- The game is silent while another window is in front. That is why its window is brought to the front before each
  take.
- Things that only exist while their room is loaded, for example a lamp, can't be named in quotes in a script: it
  wouldn't compile. `GetFormFromMod` finds them, once the player is there.
- The game keeps a script it has read until it is closed. So each number is used once, and a change in `game_scripts`
  needs `install` and a new start.
- The hour is set for every shot. The camp needs the morning sun for the General's hat, and the evening sun for the
  red screens.
- The red screens are switched on with the game's own command for faces (`SetSecuritronExpression`), not by a fight:
  nobody shoots.
- A real explosion fills the whole picture for almost a second and makes the player cry out. The one in the trailer is
  one of the game's "fake" explosions, and the soldiers die half a second later by script.
- After a shot in which somebody dies, the save is loaded again.
- Takes stutter while another program uses the graphics card. A higher priority for the game doesn't help.
- OBS records the sound one to three pictures after the picture. The cut moves the picture by two.

## If something goes wrong

- **Mod Organizer has not started the game:** start the command from an ordinary PowerShell or command prompt. From a
  program with fewer rights, Windows doesn't let Mod Organizer start the game.
- **The game did not carry out a script:** the script has an error. Its name and its purpose are in the message.
- **No voice in a take, or the lips stay still:** see `ScreenPresence.log` in the game's folder.
- **Keyboard and mouse can't be locked:** Windows has refused it, or something else keeps the sign from being shown. The
  message says which.
- **OBS did not answer:** its log is in `filming/obs/config/obs-studio/logs` of the workspace.
- **A game is left open:** it was not started by these tools, or it never came to its main menu. Close it yourself.
