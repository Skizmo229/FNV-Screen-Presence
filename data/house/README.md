# Tables for Mr. House's videos

What was written by hand for the videos of Mr. House, and for Father Elijah's, who has no videos yet. This page explains
the columns; [docs/MAKING-VIDEOS.md](../../docs/MAKING-VIDEOS.md) says when each table is used.

A **line** is one voice file of the game and is called like it, without the ending. A **speech** is one dialogue record:
its lines are said one after the other. Speeches are numbered from 1 on, in the order of the cut list,
which `python tools/sp.py house speeches` writes. A **piece** is the sound of one generated video.

The tables are text files with a header, and with `|` between the columns, because a direction may have commas in it.

## Which speeches make a piece

`pieces_lucky38.csv` (the big screen in the Lucky 38) and `pieces_hoover_dam.csv` (his robot at Hoover Dam):

| column | what |
|---|---|
| `piece` | the first part of the piece's name; `h01` becomes `h01_096-117` |
| `speeches` | the numbers of its speeches, in the order in which he says them. `228.3` is only the third line of speech 228, to make that line again |
| `last_silence_s` | seconds of silence at its end, if it isn't the usual one. The generator charges for every 3 seconds begun, so up to there more silence costs nothing |
| `direction` | how he feels, in the words the generator gets |

## How he feels in the automatic pieces

`directions_lucky38.csv`, `directions_hoover_dam.csv`, `directions_power_plant.csv`, `directions_elijah.csv`, for the
pieces that `speeches --packed` fills by itself:

| column | what |
|---|---|
| `piece` | the first part of the piece's name |
| `priority` | 1 is made first: what most players meet, or meet early |
| `direction` | how he feels, in the words the generator gets |

## `into_idle.json`

Lines whose own silence is no good to go on with: half shut eyes, a grin that grows, a blink that would be cut off.
After these the plugin moves him over into the idle.

| field | what |
|---|---|
| `leave_s` | when he leaves for the idle, in seconds after the end of the voice. Below zero, he leaves while the voice fades |
| `stop_s` | from here on nothing of his own is used, in seconds after the end of the voice. Only where a blink begins |

## `blinks.json`

The blinks that are used in his rests, taken from the generated videos; the ones that are liked best come first.
`python tools/sp.py house learn-blinks` collects them.

| field | what |
|---|---|
| `video` | the file, in the workspace's `house/generated` |
| `first`, `last` | the pictures in which his eyes begin and end to be shut, counted from 0 |
