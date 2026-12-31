# Testing Screen Presence

This page says what the tests check, how to run them, and what has to be looked at in the game.

## The plugin's tests

`python tools/sp.py test` builds and runs all of them; `--only <name>` picks some, and `--list` lists them. They need a
workspace ([WORKSPACE.md](WORKSPACE.md)), the face files with the pictures of the cameras (`python tools/sp.py faces
all`, `cameras`), and ffmpeg. Some measure how long something takes, and want a computer that has nothing else to do.

Each test program makes up a piece of the game in memory, at the addresses at which the real one has it: textures,
robots with their models and animations, a player who walks around, an audio manager with voices that come and go. Then
it calls the plugin's own frame function, as the game does, and looks at what is on the screens.

### Robots and screens: `robot_tests`

Each of these plays with one kind of robot, or one place of the game. `ok` lines of a finished run say in full what is
checked; the sources are in [tests/plugin/robot_tests/](../tests/plugin/robot_tests/).

| test | what it checks | takes |
|---|---|---|
| `solo-victor`, `solo-jane`, `solo-marilyn`, `solo-marilyn-trooper`, `solo-yes-man`, `solo-yes-man-screen` | A face that only one robot has: it is there when the player comes near, waits with a closed mouth, says its lines and no others, stops when it is cut off, stands still while the game is paused and is in step again after it. Red in a fight, and grey when that has been over for a moment (the big screen stays as it is). The game's own picture comes back when the player leaves or loads a save. | ½ min each |
| `group-police`, `group-army`, `group-muggy`, `group-berserk` | Nine robots with the same face: each has a picture of its own, blinks in its own time, and only those move their mouths that talk. They turn red and chirp one after the other. One dies, gets another face, is deleted, loses its 3D: nothing of the game is touched that is gone, and everything it lent is given back. | ½ min each |
| `life-police`, `life-army` | What happens to a robot shows on its screen: its eyes follow the player and its own body, look around when something alerts it, shut when it is hit; the picture slips after a heavy hit and with little life left; the screen goes off when it dies; it snows before a new face. Then the settings menu: what is changed there counts at once, and only that changes in `ScreenPresence.ini`. | 1 min each |
| `effects-police`, `effects-army`, `effects-berserk` | Every setting of the effects does what the menu says about it, and so do the colours of the screens. `ScreenPresence.ini` as it is delivered says the same as the program without it. | 1 min each; `effects-berserk` ¼ min |
| `screen-damage-police`, `screen-damage-army` | The glass cracks when the screen is hit, further with each hit, in a different way on each robot, and still after loading a save and on a dead one; it is whole again when the robot is repaired, and not before. A pulse leaves only snow, through which the face comes back; other magic effects don't. | 1 min each |
| `wrong-faces` | Another mod has put Victor on Jane's and Marilyn's screens: they show their own faces all the same, after snow, a save and a while away as well. Any other picture stays. A script that puts Victor back all the time wins, without a flicker. The game gets its textures back. | 10 s |
| `smoke-army`, `smoke-muggy` | All of nine robots have smoke or steam, it moves, never two are alike, and it doesn't jump when a robot begins or stops being drawn live. | ½ min each |
| `glitches` | Two hours of random glitches on five robots: how often, in which order, never two at once, with which crackle. What the game's own animations do is held back, or shown when it belongs to a hit. The animations get everything back. | 1 s |
| `death-screen` | The glass of a robot that dies stays in its place, whatever the game's animation wants. | 1 s |
| `house-console` | Mr. House's console: his picture rolls, the small screens beside it stay on their cameras, his light flickers as much as the setting says, the light line and the reflection can be hidden. | 1 s |
| `screen-keeper` | Mr. House is brought back when the game leaves "Connection Lost" on his screen, and only then. The same for Yes Man. | 1 s |
| `vegas-shaders` | With Vegas Shaders, a texture that isn't needed any more is kept and used again, until the player has been in another cell for a while. Without it, it is released at once. | 1 s |
| `cameras` | The security cameras change, pan and have grain, each as its setting says. | 20 s |
| `dam-screens` | At Hoover Dam Mr. House or Yes Man turns up on the screens; Mr. House's robot, which has the same picture in the game, and the screens don't fight over it. | 15 s |
| `video-screen` | A video on any other screen: which line has one, waiting, leaving, coming back. | 10 s |
| `fight-lines` | Victor's fight lines get the marks that let the game choose from all of them, and nothing changes if anything isn't as expected. | 1 s |

The time in these tests is made up as well: it stands still while the plugin works on a frame and while its threads
draw, and then jumps to the next one. So they are faster than the game, and don't mind a slow or busy computer. Beside
its output, each leaves films and pictures of what it has seen in `build/test-results/<name>/`, and the plugin's log.

The random numbers are the same in every run, so what a test has seen can be repeated. Another number in the environment
variable `SCREEN_PRESENCE_SEED` gives other ones: a check that only holds for some of them fails by chance, and is to be
mended.

The program can do more than that: `robot_tests packed main|videos` tries out an unpacked download (`package` does
that), and `death-film`, `glitch-film` and `glitch-shapes-film` make films of how a robot dies and of the random
glitches. Without arguments it lists all of it, with what it wants to know.

**A new test** is a function in a file of its own in `tests/plugin/robot_tests/`, an entry in the list of
`robot_tests.cpp`, and one in `tools/screenpresence/testing/plugin_tests.py`. It puts what it needs into a
`made_up_game::Game`: robots, screens, textures, voices ([tests/plugin/made_up_game/](../tests/plugin/made_up_game/)
explains each piece), lets time pass, and says with `Check` what it expects. `GroupScene`, `LifeScene` and
`SoloFaceScene` already have robots, a player and somebody who reads mouths and eyes.

### Mr. House's videos: `house_tests`

A made-up conversation goes by, and the player of the videos has to keep step with it. These need his videos in the
workspace, decode them for real, and take as long as the conversation.

| test | what it checks | takes |
|---|---|---|
| `house-lines` | His videos keep step with his voice: lines that follow each other, are skipped, start late or early, are paused, or have no video. | 1 min |
| `house-jumps` | A glitch hides the jump when he is interrupted, but only if there is no time to move him. | ½ min |
| `house-waits` | His last picture stays when the player leaves; in his room he always waits, alive; and he never jumps. | ½ min |
| `house-folders` | Clips without a list of their order, and clips of different sizes: nothing hangs, and nothing reads past the end of a picture. | ¼ min |

### The rest

| test | what it checks | takes |
|---|---|---|
| `glass` | The curved glass: what it changes and what not, from the front and from the sides, and whether there is time for it. | 10 s |
| `decoder` | Every picture of a video comes at its time and in the right colours; loops; a missing file. | 10 s |
| `units` | Shuffled choices, the limits of the settings, lists of clips, rolling pictures, cracks. Needs neither the game nor a workspace, and also runs on GitHub. | 1 s |

What a test prints: `ok` or `FAIL` with what was expected, and before it the numbers it was judged by.

## The tools' tests

`python tools/sp.py test --only tools` needs neither the game nor a workspace.

## Looking at lines

No test can say whether a face looks right while it speaks. A person judges every line:
[JUDGING-LINES.md](JUDGING-LINES.md).

## In the game

What no test can show, because only the game has it: how it looks in the light of the room, the game's own animations,
other mods. Before a release, and after a change that can be seen, go through this list once with nothing but xNVSE, and
once with a large mod list. [tests/ingame/](../tests/ingame/) has console files that take you there.

| where | what to look at |
|---|---|
| the penthouse | talk to Mr. House; skip a line; interrupt him while he waits; go away and come back; talk to him a second time |
| | the small screens beside him show moving views, each in its place |
| | walk around him: the light on the glass follows you |
| Goodsprings | Victor by his shack: smoke, eyes, a random glitch within half a minute |
| the Strip | the police: several together, one of them talking; shoot in the air; hit one lightly, hit one hard; let one die |
| after the upgrade | the army, with their cigars |
| Benny's workshop | Yes Man |
| the Sink (Old World Blues) | Muggy; the broken Securitrons in the Big MT |
| Hoover Dam, at the end of the story | Mr. House on the control panels and on his robot |
| the pause menu | Mod Configuration > Screen Presence: change something on each page and see that it counts at once |

Some of this can be filmed by itself, to be watched afterwards: random glitches, interrupting Mr. House, Yes Man on his
screen, the screens at Hoover Dam, a berserk robot, and the curved glass from both sides. See
[FILMING.md](FILMING.md#looking-at-the-mod).

If something looks wrong, `ScreenPresence.log` in the folder of `FalloutNV.exe` says what the plugin saw and did.
