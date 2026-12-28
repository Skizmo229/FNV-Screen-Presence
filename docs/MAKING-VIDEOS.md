# Making Mr. House's videos

This page tells how Mr. House's videos are made, from the game's recordings to the clips that the plugin plays, and what
was learned on the way.

The lips, the eyes and the movements of the head come from a video generator, [HeyGen](https://www.heygen.com). It gets
a recording and one picture, and returns a video of the picture saying it. Everything before and after that is done by
`tools/screenpresence/house`. Nothing in it talks to the generator: you upload and download on its website, and you
decide what is worth its credits.

The recordings, the pictures and the videos belong to the game or are made from it. They stay in your
[workspace](WORKSPACE.md), and never go into the repository.

## Words

- A **line** is one voice file of the game. Its clip has the same name.
- A **speech** is one dialogue record of the game: its lines are said one after the other.
- A **piece** is the sound of one generated video: some speeches with silence between them, about a minute at most.
- A **clip** is the video of one line, cut from the video of its piece.
- A **rest** is what he does after a line while he waits for the player's answer. The **idle** is the loop for when
  nobody talks to him.

## What you need

- The game, a workspace, and `local.toml` ([WORKSPACE.md](WORKSPACE.md)).
- `ffmpeg` and `ffprobe` on the path.
- The Python packages in `requirements.txt`, and for the rests and the idle also [PyTorch](https://pytorch.org). It
  works without a graphics card, but slowly.
- `build\tools\morph_loop.exe`: `python tools/sp.py build -Target Tools`.
- An account at HeyGen with credits. The big screen's lines that are heard in the game make a bit more than an hour of
  video, at 20 credits a minute.

## The steps

`python tools/sp.py house` lists them all, and `python tools/sp.py house <step> --help` says more about one. From the
folder `tools`, `python -m screenpresence.house <step>` does the same.

| | step | makes |
|---|---|---|
| 1 | `script` | `house/house_dialogue.csv`: every line, what it says, who shows it, what follows it. `script dam` does it for his robot at Hoover Dam |
| 2 | `unheard` | `house/unused_lines.csv`: lines that the game never plays. Name a patch such as YUP's `.esm` to take its changes into account |
| 3 | `speeches lucky38` | `house/chunks`: one recording for each speech |
| 4 | `group lucky38` | `house/chunks_short`: the pieces that `data/house/pieces_lucky38.csv` describes, with their requests |
| 5 | `portrait` | `house_inputs`: the picture for the generator, and the table that puts the colour back |
| 6 | `to-make 600 --left 350` | `house/heygen_queue`: what is still to be made, and which month's credits it fits into |
| 7 | *HeyGen* | save each video as `house/generated/<piece>.mp4` |
| 8 | `cut` | one clip for each line, with his rests |
| 9 | *look at them* | see [What to check](#what-to-check) |
| 10 | `late`, `leads` | two lists for the plugin |
| 11 | `small-copies` | the copies for the download |

### Pieces

A new video costs its length, plus about 1.5 seconds that the generator adds. So the pieces are up to a minute long,
with only 0.8 seconds of silence behind a speech. That is enough for his face to come to rest; his wait for an answer is
made of other material (see [Rests](#rests)).

Which speeches go into a piece is written by hand in [data/house](../data/house/README.md). Put together what belongs
together in story and mood, because one direction holds for the whole video. The step refuses lines that the game never
plays, and a speech that is in two pieces.

`speeches lucky38 --packed` fills pieces automatically, one speech after the other, with 1 to 3 seconds of silence.
Their directions are in `data/house/directions_lucky38.csv`. That is quicker to begin with, but it mixes moods and costs
more.

### The portrait

The generator gets a grey picture of 16:9, with black at the sides. The green of the screen is put back afterwards with
a table that was measured on the original, so it is the same in every video. The videos are as sharp as this picture:
videos made from a texture of 256 pixels were as soft as that. `portrait --picture <file>` takes a sharper version of
the game's texture. All of Mr. House's screens use the same portrait.

## The generator's settings

- **Engine** Avatar 6 Turbo, 16:9, 1080p, default motion.
- **Picture** `house_inputs/house_16x9_grey.png`, **sound** the piece's WAV file from `house/chunks_short/audio`.
- **Motion prompt** the text in `house/chunks_short/prompts/<piece>.txt`. It is always this, and then the piece's
  direction:

  > Head-and-shoulders portrait. Both arms stay down at his sides and his hands stay below the frame, never visible,
  > for the entire video. No hand gestures. He expresses himself only with his face, eyebrows, eyes and natural head
  > movement. When he is silent he looks calmly at the camera with his mouth closed.

Without that text he waves his hands into the picture.

- The setting for the tone of the voice does nothing here: it only changes voices that the generator speaks itself.
- The same sound with the same prompt gives the same video again. For another take, change a word of the prompt.

## Directions

A direction is one mild sentence about his mood, such as "He is dry and patient, explaining something obvious" or "He is
grave and calm, with a steady gaze". It may change once: "calm at first, then quietly threatening".

- **Mild.** "Eyes hard, jaw tight" makes him screw his eyes shut at every loud word, and a "hard stare" becomes a
  squint. "Always composed" keeps him in character.
- **Never order a look to the side.** The generator turns his whole head with it, and that looks wrong even where the
  line gives him a reason. Small glances that it makes by itself are fine.
- **Looking down or away needs a reason in the line**: he remembers, imagines, or thinks something over. Without one it
  looks odd. Then name the reason, and tie the look to the words in whole sentences: "While he says '...' his eyes are
  lowered. On '...' he raises his eyes, and from then on he looks straight into the camera until the end." That is
  followed to the picture.
- **With most pieces, say "with a steady gaze at the viewer".**
- **Don't forbid movement.** "His head stays upright and centred" froze his head completely. Keep the "natural head
  movement" of the text above.
- **Cues for single words are a bonus.** Of four eyebrow cues in one video, one landed, one was faint, and two came out
  the other way round. The mood is what counts.
- The game's own emotions are no help: all but a few of his lines are marked "Neutral". The column `directions` of the
  script has the writers' notes for some lines.

## Cutting

    python tools/sp.py house cut <workspace>/house/generated/h01_096-117.mp4 <workspace>/house/clips_new

It finds the piece's sound in the video, colours the picture, cuts off the black sides, and cuts it into lines. A video
is known by its name, which has to begin with that of its piece. If a line is in several videos, the newest counts.
Don't let two of these run at once into the same folder.

**Hands.** The motion prompt makes hands rare, not impossible. Every line is checked: a hand that stays clear of his
head is hidden behind his still body, and a line in which it reaches his head or neck is `REFUSED`. Then look at the
video, because a deep nod or a tilt of the head can look like a hand too. If there is none, cut it again with
`--ignore-hands`; else generate it again. The check needs two pictures, which `hands --learn` makes from a few videos
without hands.

### Rests

The generator leaves at most a few seconds of silence. In them he mostly doesn't blink, and he never moves his head,
because it only moves with the voice. So a rest is made from what there is:

- **A silence of 2 seconds or more** becomes `<line>_rest.mp4`, a loop of three rounds. Two real blinks of his from
  other moments are put over his eyes, and his head sways gently. He has to blink in every rest: without one, he looks
  frozen.
- **A blink changes only his eyes, his brows and the creases around them.** In a real blink the whole head nods along;
  that nod is taken out before the blink is used, and outside the zones around his eyes not one pixel changes. His eyes
  stay shut for at least 6 pictures: a quicker blink looks like a flicker.
- **A shorter silence**, which is all that the hand-made pieces have, gets no such file. The plugin moves him over into
  the idle, which has blinks of its own, the slower the further he has to go.
- **Some silences are no good to go on with**: half shut eyes, a grin that grows, a blink that the next speech would cut
  off. Name those lines in `data/house/into_idle.json`.

`cut --rests-only` makes only the rests again.

## What to check

Look at every clip from beginning to end, and at what he does after it. The pages in
[JUDGING-LINES.md](JUDGING-LINES.md) show them line by line, with the voice.

- **Hands or arms** in the picture.
- **His eyes**: lids that you can see through, eyes that stay half shut, a squint. The generator's slow or half blinks
  are the usual reason why a rest is bad, so look for them at the end of every speech.
- **A blink in every rest**, and eyes that are fully open in the rest of it.
- **A look to the side or down** without a reason in the line.
- **A frozen head.** `stillness <clip>...` measures it. When he talks calmly, his head moves 11 to 13 pixels a second
  and is never still for more than about 2 seconds. A rest is fine from about 5 pixels a second on.
- **The way back into the idle.** `way-back <file.csv>` lists the speeches after which he has furthest to go. To see one
  as the game shows it: `build\tools\film_player.exe ending <clip folder> <film.mp4> <clip>`.
- **The lips**, above all in loud and quick words.

To make a single speech again, use its own recording in `house/chunks/audio`, with a prompt of its own. Its video is cut
over the piece's, because it is newer. To make only one line again, put it into the table as a piece, for example
`228.3`.

## From a clip to the mod

1. New clips go into `house/clips_new`. When a line is good, move its clip into `house/clips`, and its `_rest` clip with
   it. If the line has no `_rest` clip any more, delete the old one there.
2. `late <workspace>/house/clips` writes `_late.txt`: lines that begin with his eyes shut. The generator often lets him
   blink as he starts to talk. The plugin moves him into a line's first picture before its voice, but with these, his
   eyes stay open until the voice starts.
3. `leads` writes `_lead.txt`: how long the game waits before each voice. The plugin uses that time to move him into the
   line's first pose.
4. `pauses <workspace>/house/clips` writes `_pause.txt`: at which moment he may rest between two sentences of a speech.
   The game pauses for longer there than he does in the videos, so the plugin slows him down around that moment. The
   list is packed with the mod, not with the videos.
5. `small-copies` makes the copies for the download in `release/`, and copies the lists. It compares every copy with its
   clip. It takes its time, but it can be stopped, and goes on where it was.
6. `python tools/sp.py package` packs them.

`cut` also writes `_order.txt`, which says which clips follow each other in a speech.

## The idle

It is made from a video for which the generator got 30 seconds of silence and this prompt:

> Head-and-shoulders portrait. He waits in silence for the entire video and never speaks: his mouth stays closed and his
> lips stay still. Both arms stay down at his sides and his hands stay below the frame, never visible, for the entire
> video. No hand gestures. He looks calmly at the camera with a steady gaze, composed and in control. He blinks normally
> now and then and breathes quietly, with natural head movement, always coming back to face the camera.

Save it as `house/generated/idle_30s.mp4`, or with any other name that begins with `idle`. Then:

    python tools/sp.py house idle <workspace>/house/clips_new/_idle_raw.mp4
    python tools/sp.py house mend-idle <workspace>/house/clips_new/_idle_raw.mp4 <workspace>/house/clips_new/_idle.mp4

The first one finds the stretch that loops best and adds the sway, because in spite of the prompt his head doesn't move
by a single pixel without a voice. The second one takes out half blinks and puts whole ones of the same video where he
would go without one for too long. It compares his eyes with those in `house/clips/_idle.mp4`; for the very first idle,
copy the raw one there.

When the new idle is in `house/clips`, run `still` (the pictures that show before the plugin takes over are its first
one) and `late`.

`learn-blinks` collects the blinks for his rests from the videos that `data/house/blinks.json` names. Slow ones, with
the eyes shut for 6 or 7 pictures, look best. The zones around his eyes (`eye_masks.py`) were drawn on the first picture
of the idle; if he stands differently in a new one, draw them again before you collect the blinks.

## The square screens at Hoover Dam

His robot, and the panels and walls of the power plant, show the same Mr. House on a square screen.

    python tools/sp.py house script dam
    python tools/sp.py house speeches hoover_dam
    python tools/sp.py house group hoover_dam

Generate the pieces with the big screen's portrait, and cut them into a folder of their own. Then copy the big screen's
`_idle.mp4` into it, and make everything in it square:

    python tools/sp.py house cut <video> <folder> --screen hoover_dam
    python tools/sp.py house square <folder> <workspace>/house/dam/clips

`square` gives him the size and the place that he has on the game's own picture. The robot's glass shows only the middle
of that picture; at full size, the top of his head would be cut off. `still --dam` makes the robot's still picture.

For the power plant it is `speeches power_plant`, `cut ... --screen power_plant`, and `house/dam/screens`.

## Father Elijah

The tools also know the two screens of Father Elijah in Dead Money: the hologram at the fountain, and the screen in the
vault. There are no videos of him yet. His pieces are packed automatically (`script elijah`, `speeches elijah_fountain`,
`speeches elijah_vault`), `portrait elijah` makes his picture, and `to-make` lists what they would cost. Begin with a
single piece, because nobody knows yet how the generator copes with his beard. After two or three good videos, run
`hands --elijah --learn <video>...`, so that hands are found from then on. `cut ... --screen elijah_fountain` cuts them.
