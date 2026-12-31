# Architecture

This page is the map of Screen Presence for anyone who wants to change something: which folder does what, how a frame
goes through the plugin, which thread may touch what, and where to begin.

The ideas behind it are in [HOW-IT-WORKS.md](HOW-IT-WORKS.md), the words in [GLOSSARY.md](GLOSSARY.md), the conventions
in [CONTRIBUTING.md](../CONTRIBUTING.md). Every file begins with a comment that says what it does; this page only says
which one to open.

## The repository

| folder | what is in it |
|---|---|
| `plugin/ScreenPresence/` | the xNVSE plugin, `ScreenPresence.dll`: C++, 32 bit. `src/` is the code, `build.ps1` builds it, `ScreenPresence.ini` holds the settings as they are shipped |
| `tests/plugin/` | programs that run the plugin without the game, see [TESTING.md](TESTING.md) |
| `tests/tools/`, `tests/ingame/` | unit tests of the Python tools; console files that take you to the places in the game |
| `tools/sp.py`, `tools/screenpresence/` | the Python tools: they make everything the plugin shows, and pack the mod |
| `tools/morph_loop/`, `face_distance/`, `film_player/`, `measure_videos/` | small C++ programs with the plugin's own code: they close loops of video, measure how far a face moves, film the player, and measure how fast videos are decoded |
| `data/` | what was written by hand: the moods and pronunciations of the faces, the directions for Mr. House's videos |
| `docs/` | this page and the others |

`build/` and `dist/` are made by the tools and are not in git. What can't be public is in a [workspace](WORKSPACE.md)
outside of the repository.

The plugin and the tools meet in files: the [face files](FACE-FILES.md), the folders of clips (described in
`src/video/clip_library.h`), the pictures of the security cameras (`tools/screenpresence/packaging/cameras.py`), and the
settings.

## The plugin: its folders

All of them are below `plugin/ScreenPresence/src/`.

| folder | its job |
|---|---|
| `plugin_main.cpp` | what xNVSE calls: says who we are, opens the log, asks for messages |
| `screen_presence.*` | the whole plugin in one place: every screen and every kind of robot, what happens in a frame, and when everything is given back |
| `screens/` | the screens on walls and those with videos: Mr. House's big screen, his robot, the screens at Hoover Dam, the small screens beside him (`cameras/`). Also `screen_texture.*`, which puts a picture of ours in the place of one of the game's; the robots use it too |
| `robots/` | the Securitrons with drawn faces: those that are one of a kind (Victor, Jane, Marilyn, Yes Man), the groups (police, army, Muggy, the broken ones), what happens to a robot and to the glass of its screen, and when it gets another face |
| `effects/` | what happens to a picture on its glass: the rolls, the flicker and the band of light of the game's own animations, the random glitches, the last look of a dying robot |
| `faces/` | a drawn face, without the game: `face_file.*` reads it, `acting/` decides what it does, `drawing/` makes the picture, `face_painter.*` does that on a thread |
| `video/` | the player of the clips, without the game: which clips there are, decoding, the change from one to the next |
| `glass/` | the curved glass over a picture, the scan lines on it, and its cracks, without the game |
| `engine/` | everything that knows the game: addresses, ids, reading its lists, replacing its pictures, calling its functions |
| `settings/` | `ScreenPresence.ini`, and the menu in the game |
| `util/` | clock, log, folders, random numbers |
| `nvse/` | the declarations of xNVSE |

Who may use whom:

- `engine/` is the only folder with numbers of the game in it. It knows nothing of faces, videos or screens.
- `faces/`, `video/` and `glass/` do the work that has nothing to do with the game. They don't look for robots or
  screens and don't replace anything in the game, so programs can run them without one. (Two small bridges:
  `faces/line_listener` gets the list of voices from `engine/`, and `video/playback` hands the settings to a player.)
- `screens/`, `robots/` and `effects/` join the two sides.
- `screen_presence.cpp` knows all of them, and nothing knows it but `plugin_main.cpp` and the tests.

## The way of a frame

xNVSE sends a message at the beginning of every frame of the game, and `HandleMessage` calls `RunFrame`, both in
`screen_presence.cpp`. All of the plugin's work on the game's thread happens in there, in this order:

1. **Settings and keys.** `SettingsMenu::TakeChanges` says what has been changed in the menu; `ApplyChangedSettings`
   reads the settings again and tells everybody who has drawn something with the old ones.
2. **The big screens.** A `ScreenKeeper` for Mr. House and one for Yes Man look whether the game has hidden the face.
   `HouseScreen::Follow` looks at the voices and tells the player what comes next.
3. **What the game's animations want.** The objects of `effects/` take it over before the faces are drawn: the rolls,
   the reflections, the light, the glass of dying robots, the crackles. Then come the robots that are getting another
   face, and which robot is closest to the player.
4. **The faces of the robots.** Every `SoloFace`, then every `RobotGroup`: who is there, what do they say, what has
   happened to them, is a new drawing ready?
5. **The videos and the cameras.** Every `VideoScreen`, the `SecurityCameras`, and last `HouseScreen::Show`.

Each of them begins by looking whether there is anything to do, and most look only a few times per second. Away from all
screens a frame costs next to nothing.

Two more messages matter. When the game has loaded its data, Victor's lines in a fight are unlocked. Before a game is
loaded, or left, `LetGoOfEverything` gives everything back.

## Threads

The game's thread never waits for a picture. What takes longer than a moment is done on another thread, and the game's
thread takes the result in a later frame.

| thread | who has it | how many | what it works on |
|---|---|---|---|
| the game's own | everything that isn't named below | 1 | the game's memory, Direct3D, the settings, all objects of `screens/`, `robots/`, `effects/` |
| decoder | `video/video_decoder` | one for each clip that is open | the video file; it keeps a few pictures ready |
| morph | `video/face_morph` | one or two for each player, while he moves | copies of the pictures between which he moves |
| glass | `glass/glass_worker` | one for each screen with videos that has curved glass or scan lines | a copy of the picture |
| painter | `faces/face_painter` | one for each face that is drawn live | the face file and its drawing |
| finished drawings, smoke | `robots/` | one for each set, until it is done | the face file |
| cracks | `glass/cracks` | one, for a tenth of a second, when a glass breaks in a new way | nothing but the cracks |
| cameras | `screens/cameras/camera_worker` | 1 | the file of the cameras and all of their pictures |

A large picture under the lens or in a morph is shared among a few helpers that live only as long as the drawing of that
picture.

The rules:

- **Only the game's thread touches the game**, Direct3D, and `g_config`. The others get copies of what they need. (The
  strength of the glass can be read by all, see `glass/glass_shape.h`.)
- **Each worker has a mutex of its own**, held only to swap a buffer or a few numbers. The comment beside its members
  says which of them belong to the mutex.
- **`Log` is for everybody**, `Notify` only for the game's thread. Every thread has random numbers of its own
  (`util/random.h`).
- **Stopping waits**, but at most for the piece of work that has been begun. Where that could be noticed, the object is
  given to somebody who can wait: old clips end in `video/open_clips`, old painters in `face::Retire`.
- **What has a thread is never destroyed when the game exits**: the objects in `screen_presence.cpp` are made with `new`
  and stay. Windows ends the threads, and nothing waits for them.
- The game has threads, too. One of them changes the list of sounds while `engine/voices` reads it, so that takes the
  game's own locks, without waiting for any.

## A line of Mr. House, from his voice to the screen

1. The player chooses an answer, and the game puts his next voice into its list of sounds, up to a second before it can
   be heard. `engine::VoiceReader` finds it by its folder.
2. `screens/dialogue_follower` sees that it is new and tells the `ClipPlayer`: `Cue`. The name of the voice file is the
   name of the clip.
3. `video/clip_player` opens the clip; a `VideoDecoder` begins to decode it. `clip_library` knows how long this voice
   takes to begin (the lead), so `clip_change` moves him into the first picture in just that time. `face_morph` draws
   the pictures between. Many clips begin in the middle of a nod: his head begins with it before the voice
   does (only the head as a whole: `FindHeadMovement` leaves out what his brows, eyes and lips do). If a clip
   begins with his eyes shut, they are the last to change. If he is cut off, or was waiting and can't get there in
   time, `jump_glitch` hides a cut. Between two sentences of a speech he is still in the same piece of footage, only the
   game pauses for longer: `sentence_pause` plays the end of the clip slower instead.
4. The game marks the voice as heard: `StartLine`. From now on each frame `ClipPlayer::Tick` takes the picture that is
   due. The time comes from `engine/voice_clock` and stands still while the voice is paused.
5. `screens/video_picture` hands the picture to the `GlassWorker` and takes back what is ready. How the player stands to
   the glass comes from `engine/player_view`, and whether the picture rolls from `effects/`.
6. `screens/screen_texture` copies it into our texture, and puts that in the place of the game's. If Vegas Shaders is
   there, `screens/vegas_shaders` sends it to the graphics card at once: some versions of it would show the first one
   for ever.
7. What will follow is opened while the line still plays: the next line of the same speech, or the rest that belongs to
   this one. After a while without a new line he goes on with the idle. If the voice ends too early, the follower says
   `BreakOff`, and then `Settle` if no other line comes at once.

On his robot and at Hoover Dam it is the same, only that `video_screen` takes the place of `house_screen`.

## A line of a robot, from its voice to the screen

1. The screen or group in `robots/` reads the voices of its folder, as above.
2. `faces/line_listener` finds the line in the face file by the name of the voice file. Other people use the same
   folders, so only the lines in the file count. In a group, the voice says which robot it comes from.
3. `faces/acting/face_acting` says every 0.08 seconds what the face looks like now: a `Pose`. In a line it takes mouth,
   eyes, brows and head from the step of the line. On top come the eyes that follow the player, hits, the red of a fight
   and whatever swings along. What goes on around the robot is told to it by `robots/`.
4. `faces/face_painter` gets the pose. On its thread `drawing/face_drawing` puts the parts together, `glass/` lays the
   glass over them, and the smaller copies are made.
5. Some frames later the game's thread takes the finished picture and copies it into a texture.
6. A robot that is one of a kind shows it like Mr. House, through a `ScreenTexture`: all screens with that picture of
   the game show ours. In a group each robot needs a picture of its own, so it gets a copy of the game's texture object
   (`engine/texture_copy`), and that copy shows our texture.

In a group only a few robots are drawn live: the one that talks and the one that is closest. The others switch between
finished drawings, which they share.

## What is taken from the game, and when it is given back

| what | how | given back |
|---|---|---|
| the picture of a texture | `ScreenTexture` puts another Direct3D texture into the game's texture data | soon after the player has left, or when the setting is switched off |
| the texture object on one robot's screen | `engine/texture_copy` | when the robot is gone, or shows another face |
| the controllers that move a picture on its glass | `engine/picture_place`: they write into a map of ours | when the robot or screen is gone |
| the controllers of a light or a bone | `engine/controller_stand_in`: they write into a stand-in | when the robot is gone or alive again, or the setting is back at the original |
| the "hidden" mark of reflections and of the light line | `engine/scene` | when the setting is on again |
| which idle plays on a big screen | `engine/idles`, with the game's own function | nothing to give back |
| crackles that belong to a roll nobody sees | `engine/sounds`: they are stopped, or made louder or quieter | nothing to give back |
| what magic effects hit | `engine/pulse_hits`: xNVSE tells it, nothing is replaced | nothing to give back |
| the "random" mark on Victor's lines in a fight | `engine/fight_lines` | stays until the game exits; it is only in memory |

Everything that is held is also given back before a game is loaded and when the player leaves for the main menu or for
Windows (`LetGoOfEverything`). Three things to keep in mind:

- The game may load a picture or a robot again at any time, so what was replaced is looked for again and again.
- Something of the game that we point to may be gone in the next frame. Look it up again, or hold it
  (`engine/memory.h`), and read it guarded.
- A stand-in, a map or a copy of a texture that the game has seen is never freed, only used again: the game may have
  copied the pointer.

## Where to begin

[BUILDING.md](BUILDING.md#changing-something) says what to run after a change of the data. For changes of the code:

| you want to | begin with |
|---|---|
| show videos on another screen | a `VideoScreenInfo` in `screen_presence.cpp`, and a setting for the folder of its clips |
| give a robot of its own a face | a `SoloFaceInfo` there and its ids in `engine/game_data.h`; the drawing in `tools/screenpresence/faces/`, as kind `FACE0002` ([FACE-FILES.md](FACE-FILES.md)) |
| give many robots a face | a `RobotGroupInfo` there; the rest is the same |
| add a setting | `settings/config.*`, `ScreenPresence.ini` and `tools/screenpresence/packaging/settings.py`; a test compares them |
| change how Mr. House gets from one clip to the next | the numbers in `video/player_tuning.h`; the decisions in `video/clip_player.cpp` |
| change when he starts, rests or is interrupted | `screens/dialogue_follower.cpp` |
| change what a face does while it says nothing | `faces/manners.cpp` for how it looks, `faces/acting/waiting_face.cpp` for when |
| change how a face reacts to the player or to a hit | what is noticed: `robots/`; what the face makes of it: `faces/acting/` |
| add or change a colour of the screens | what it is in `faces/face_look.h`, its number in `settings/config.*`, its name in `tools/screenpresence/packaging/settings.py`; how the greys get it: `faces/drawing/screen_colours.cpp` |
| let a setting count while the menu is still open | its `script` in `tools/screenpresence/packaging/settings.py`; the scripts are in `menu_scripts/` |
| change when a picture glitches | `effects/`; how it looks: `faces/drawing/picture_faults.cpp` |
| change the curved glass or the scan lines | `glass/glass_shape.cpp` for where the glass lies, how round it is and how many lines there are, `glass/lens_tables.cpp` for light and shade |
| change how a glass breaks | `glass/cracks.cpp` for how it looks, `robots/cracked_screens.cpp` for when |
| change what a pulse weapon does | `robots/pulse_scramble.cpp`; which effects are pulses: `engine/game_data.h` |
| change what happens when another mod puts Victor on somebody's screen | `robots/wrong_faces.cpp`; for whom: `isKept` in `screen_presence.cpp` |
| change the small screens beside Mr. House | `screens/cameras/camera_wall.cpp` for what happens on them, `camera_painter.cpp` for how it looks |
| find out why something isn't seen | `ScreenPresence.log`; every screen writes when it comes, when it leaves and why |
| support another version of the game | `engine/fallout_nv_1_4_0_525.h` has every address, with its source; `plugin_main.cpp` refuses all other versions |

A change of the plugin is tried out with `python tools/sp.py test` before anybody starts the game.

## The tools

`python tools/sp.py --help` lists the commands. Each belongs to one part of `tools/screenpresence/`, whose `__init__.py`
says what its modules do:

| part | what it does | command |
|---|---|---|
| `fnv/` | reads the game's files: plugins, archives, models, dialogue. Uses nothing else of the package | |
| `faces/` | the Securitrons' faces: `characters/` describes them, `acting/` works out what they do in each line, `drawing/` draws their parts, `export/` writes the face files | `faces`, `preview` |
| `lips/` | finds out which sound is spoken when, for the mouths; needs a GPU | `lips` |
| `house/` | turns the generated videos of Mr. House into clips, rests and the idle ([MAKING-VIDEOS.md](MAKING-VIDEOS.md)) | `house` |
| `packaging/` | the settings and their menu, the cameras' pictures, the mod's folder, the downloads | `menu`, `cameras`, `mod`, `install`, `package` |
| `review/` | pages on which every line can be watched and judged | `review` |
| `testing/` | runs the tests that need no game | `test` |
| `filming/` | films the mod in the running game ([FILMING.md](FILMING.md)) | `film` |
| `config.py` | where the game, the workspace and the build folders are, as `local.toml` says. No other file knows a path | |
| `ffmpeg.py`, `json_files.py` | start ffmpeg; read and write the small files with something about every line | |
| `cli.py`, `plugin_build.py` | the command line itself; starts the plugin's `build.ps1` | `build` |

How a drawn face comes about: the recordings and lip files of the game (`fnv/`) and what is in `data/faces/<name>/` go
through `lips/` and `faces/acting/`, which gives the steps of every line. `faces/drawing/` makes the parts.
`faces/export/` packs both into `ScreenPresence_<Name>.dat`, and `packaging/` puts that beside the plugin.

How a clip of Mr. House comes about: `house/` joins his recordings to pieces for the video generator, and cuts what
comes back into one clip for every line, with a rest behind it. It also writes the small text files beside them that
`video/clip_library` reads. `morph_loop.exe` closes the loops.
