# Glossary

This page explains the words that the code of Screen Presence uses in a meaning of its own, and the few of the game's
engine one has to know. Each has the file where it is at home. Paths of the plugin begin at
`plugin/ScreenPresence/src/`, those of the tools at `tools/screenpresence/`.

## Mr. House's videos

| word | what it means | at home in |
|---|---|---|
| **clip** | one video file without sound. It has the name of the voice file it belongs to | `video/clip_library.h` |
| **line** | what somebody says in one go: one voice file of the game. For Mr. House a clip belongs to it, for a robot a list of steps | `video/clip_player.h`, `faces/spoken_line.h` |
| **speech** | lines that follow each other without an answer in between: the responses of one record of the game | `video/clip_library.h` |
| **piece** | several speeches in one recording for the video generator, up to about a minute | `house/screens.py` |
| **lead** | the time from the moment when the game lists a voice until it can be heard. He uses it to get into the first pose of the line | `video/clip_library.h`, `house/leads.py` |
| **sentence pause** | what he does between two lines of a speech: he is slowed down, and speeds up again for the next word | `video/sentence_pause.h`, `house/pauses.py` |
| **rest** | what he does after a line while he waits for an answer: a short loop that begins where the line ends, `<name>_rest.mp4` | `video/clip_library.h`, `house/rests.py` |
| **wait** | a rest that was made lively, with blinks and a gentle movement of his head | `house/waits.py` |
| **idle** | the longer loop for when nobody talks to him, `_idle.mp4`. The game has idles, too, see below | `video/clip_library.h`, `house/idle.py` |
| **still picture** | the first picture of the idle: what the screen shows without the videos | `video/clip_library.h`, `house/still_picture.py` |
| **to cue** | to get ready for a line whose voice is listed but can't be heard yet | `video/clip_player.h` |
| **to settle** | to go over into a rest because nobody speaks any more | `video/clip_player.h` |
| **morph** | the way from one picture of a face to another by moving its parts, not by fading | `video/face_morph.h` |
| **arrival** | how he gets into the next clip: how long it takes, and when its own pictures begin to be seen | `video/clip_change.h` |
| **jump** | a change for which there is no time: he would have to move too fast. A **jump glitch** hides it | `video/jump_glitch.h` |
| **media time** | time in units of 100 nanoseconds, as Windows counts it in videos | `video/media_time.h` |

## The drawn faces

| word | what it means | at home in |
|---|---|---|
| **face file** | `ScreenPresence_<Name>.dat`: the drawings of one face and what it does in each of its lines | `faces/face_file.h`, [FACE-FILES.md](FACE-FILES.md) |
| **step** | 0.08 seconds: so long one drawing is seen. A line has a list of steps, each with mouth, eyes, brows and head | `faces/spoken_line.h` |
| **pose** | everything that one drawing shows | `faces/pose.h` |
| **expression** | the part of it that shows how somebody feels: mouth, eyes and brows | `faces/pose.h` |
| **mood** | how a robot feels, from a certain word of a line on. Written by hand in `data/faces/<name>/moods.txt` | `faces/acting/vocabulary.py` |
| **manners** | how a kind of robot looks while it says nothing | `faces/manners.h` |
| **grim** | the same mouth without the smile | `faces/face_limits.h` |
| **live drawing** | a face that is drawn anew for its robot, up to 12.5 times a second: the robots that are one of a kind, and in a group the one that talks and the closest one | `faces/face_painter.h`, `robots/` |
| **finished drawing** | a picture that is drawn once and then shown by many robots of a group | `robots/` |
| **group** | all robots that wear the same face: the police, the army, ... A **solo face** belongs to one robot | `robots/` |
| **smaller copies** | the same picture at half the size, a quarter and so on; the graphics card shows them from further away | `faces/drawing/smaller_copies.h` |

## What happens on a screen

| word | what it means | at home in |
|---|---|---|
| **big screen** | one of the large screens on a wall on which Mr. House or Yes Man is seen: penthouse, basement, vault | `engine/game_data.h` |
| **house screen** | Mr. House's big screen, with everything that plays on it | `screens/house_screen.h` |
| **small screens** | the security cameras beside him. Their **glow** is the same picture once more, a little lighter | `screens/security_cameras.h` |
| **dam's screens** | those in the power plant of Hoover Dam, on which one face of several is lit | `engine/game_data.h` |
| **glass** | the front of a screen, and its curved look, which is drawn into the picture | `glass/glass_shape.h` |
| **lens** | what bends and shades a picture for that look, and gives it scan lines. It is made once for each size | `glass/lens.h` |
| **view** | from where the player looks at the glass, how the picture rolls behind it, and how broken it is | `glass/picture_view.h` |
| **cracks** | the broken glass of a robot's screen: a **stage** says how badly, a **pattern** in which of eight ways | `glass/cracks.h`, `robots/cracked_screens.h` |
| **pulse** | a hit by a weapon with an electromagnetic pulse; the picture is **scrambled** for a while | `engine/pulse_hits.h`, `robots/pulse_scramble.h` |
| **roll** | the picture runs through, up or down, and is squeezed or stretched meanwhile | `glass/picture_view.h`, `effects/` |
| **slip** | the picture is pushed aside in bands for a moment | `faces/drawing/picture_faults.h` |
| **tear** | the picture is torn into strips while it changes to the red of an alert, or back | `faces/drawing/picture_faults.h` |
| **snow** | grey noise instead of a picture: while a robot gets another face, after a pulse, and when a camera has no signal | `robots/`, `screens/cameras/camera_painter.h` |
| **glitch** | any of these when it comes by itself, for each robot at a time of its own | `effects/` |
| **crackle** | the sound that goes with one | `effects/crackles.h` |
| **alert** | a robot is in a fight: its picture is red | `faces/acting/screen_state.h` |
| **look** | how a face is shown, whatever it does: its brightness, and the colour of its screen. Both are settings | `faces/face_look.h` |
| **wary**, suspicious | something has alerted a robot, but it doesn't fight yet: it narrows its eyes and looks around | `faces/manners.h`, `robots/` |

## Between the plugin and the game

| word | what it means | at home in |
|---|---|---|
| **stand-in** | a copy of something that the game's animations write into. They get the copy; what is really seen is up to us | `engine/controller_stand_in.h` |
| **picture place** | where a picture lies on its glass: moved, turned, stretched. The same trick for that | `engine/picture_place.h` |
| **texture copy** | a copy of a texture object of the game for the screen of a single robot | `engine/texture_copy.h` |
| **to apply** | to put our texture in the place of the game's, wherever it is loaded | `screens/screen_texture.h` |
| **to leave** | to stop and give everything back: every screen has a `Leave(why)` | `screen_presence.cpp` |
| **guarded** | a read of the game's memory that finds nothing, instead of crashing, when the object is gone | `engine/memory.h` |
| **voice** | a sound of the game from a folder of voices. It is **listed** first, and **heard** a moment later | `engine/voices.h` |
| **workspace** | a folder outside of the repository with everything that can't be public | `config.py`, [WORKSPACE.md](WORKSPACE.md) |

## Words of the game's engine

| word | what it means | at home in |
|---|---|---|
| **form** | a record of the game's data while the game runs: a character, an idle, a line of dialogue, a thing in the world | `engine/references.h` |
| **form id** | its number, for example `001264C5`. The first two digits are the place of its plugin file in the load order | `engine/game_data.h` |
| **reference** | a thing at a place in the world: this robot, that screen. "Ref" in names | `engine/references.h` |
| **base form** | what a reference is an instance of. Many references can have the same one | `fnv/dialogue.py` |
| **cell** | a room, or a square piece of the land. The player is in one, and so is every reference | `engine/references.cpp` |
| **actor**, creature | a reference that can move and act. All robots are creatures, and for the game a big screen is an actor as well | `engine/actors.h` |
| **idle** | a movement that an actor makes while it has nothing else to do. On a big screen it decides which face is seen | `engine/idles.h` |
| **NiSourceTexture** | the engine's object for a texture from a file. All of them are in one list | `engine/textures.h` |
| **texture data** | its part on the graphics card (NiDX9SourceTextureData), which holds the picture: a Direct3D texture | `engine/textures.h` |
| **shader property** | what a part of a model is drawn with; it says which texture is on it | `engine/scene.h` |
| **texturing property** | says how the texture lies on the part. In it is the **map**, where the numbers of the place are | `engine/scene.h`, `engine/picture_place.h` |
| **material** | says how much a part shines and how transparent it is | `engine/scene.h` |
| **controller** | a small object by which an animation changes one thing: a bone, a light, a place | `engine/controller_stand_in.h` |
