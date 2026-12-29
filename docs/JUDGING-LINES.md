# Judging lines

This page is for whoever changes how a face acts, or makes new videos of Mr. House: it tells how every line is watched
and judged before it goes into the game, and what the verdicts mean.

No test can say whether a face looks right while it speaks. So a person watches each line, says "right", "a small flaw"
or "needs a fix", and writes notes at exact moments. What was judged right is remembered, and the tools refuse to change
it by accident.

There are two kinds of lines:

- **The drawn faces.** Their lines are filmed with the plugin's own drawing code and the game's voices, without the
  game. What is judged is what is played.
- **Mr. House.** His page shows the clips that the game shows, each with its voice and with his wait after it.

## A round

You need a workspace ([WORKSPACE.md](WORKSPACE.md)), the plugin's test programs (`python tools/sp.py build`), and for a
drawn face its file as it is now (`python tools/sp.py faces jane`).

    python tools/sp.py review make jane         films what has changed, and writes the page
    python tools/sp.py review serve             shows it: http://127.0.0.1:8380/jane/
    python tools/sp.py review approve jane      takes over what is right, and lists what needs work

Then change what needs work, and begin again. The next page marks what is new since the last time.

`make` films only the lines that have changed; the first time that takes some minutes for a face. `make jane 11a9e7_1`
films just that line. For Mr. House it is `make house`, also with pieces: `make house h12`.

The faces are `victor`, `jane`, `marilyn`, `police`, `army`, `yes_man` and `muggy`. The army robots share nearly all recordings
with the police, so their page has only the lines that nobody else says.

## The page

One line at a time: its film, its words, the verdict and a note. The list has all others, in tabs by occasion.

- **Click a word** to go to it. **Drag across words** to select them, or hold Shift and click.
- **Pick a mood** from the small faces. It is written into the note for the selected words; without any, for the moment
  at which the film stands; and for the whole line before it starts or when it is over. Pick it again to take it out.
  Mr. House's page has words instead of faces, and also a list of what can be wrong.
- **Note this moment** writes the time and the word into the note, and you write on behind it.
- **A wait repeats by itself**, as in the game, until you do something. "Keep going" plays it once and goes on to the
  next line.
- **New** marks lines that have to be judged: they are acted differently, or come from another video. **Other pictures**
  marks lines whose verdict stands although something else has changed, such as the lips or a drawing.
- An answer to a note, for example what was changed after it, is in a box below the words.

The page remembers where you stopped. Notes are saved while you write. If that fails, the page says so, keeps them in
the browser, and tries again.

| key | what it does |
|---|---|
| Enter | right, and on to the next line. A verdict that is already there stays |
| 1, 2, 3 | right, a small flaw, needs a fix. The same again takes it back |
| J, K, or down, up | next line, line before |
| Space | play, stop |
| R | from the start |
| left, right | one drawing back or on |
| S | full speed, half, a quarter |
| G | keep going to the next line |
| L | a larger film |
| M | note this moment |
| N, Escape | write a note, stop writing |
| Shift and left, right | select words |
| O, C, Z | with two versions: loop the change, next change, only the mouth |

## What the verdicts mean

| verdict | a drawn face | Mr. House |
|---|---|---|
| **Right** | The line stays as it is. `approve` writes how it is acted into `approved.json`, and from then on `python tools/sp.py faces` stops with an error if it would be acted differently. | His clip goes into the game. `make house` says if an approved line has another video later. |
| **A small flaw** | Good enough for the game, but nobody will mind if it changes. It isn't protected. | The same: the clip goes into the game. |
| **Needs a fix** | The note says what. Change `moods.txt`, the lips or the drawing. | The speech has to be generated again. The page says what that costs. |

A verdict belongs to a **take**: one way of acting a line. The moods, the brows and the movements of the head make a
take, the lips, the blinks and the drawings don't. So when a drawing gets better, all verdicts stand. When a line gets
another mood, it has a new take, and has to be judged again; what you said about the one before can still be read below
the note. For Mr. House, a take is the generated video that the line was cut from.

Some recordings of the police and of Yes Man have the words and moods of another one. They have a tab of their own, and
count as right as soon as the first one does, unless you judge them yourself.

To change an approved line on purpose, take it out of `approved.json` first.

## Two versions side by side

**Before and now.** Keep the old file of a face, make the new one, and compare them:

    python tools/sp.py review make jane --beside <old ScreenPresence_Jane.dat>

Every line that is different shows both versions. They run together, and only the part that changed is played, over and
over. Below the words stands what differs; if `python tools/sp.py lips repair` made the change, also why.

**On trial.** To try another direction for a line without changing `moods.txt`, write it into the workspace, in
`review/<who>/trials.json`:

```json
{"11a9e7_1": {"moods": "happy; wink @sugar", "name": "happier"}}
```

`make` then shows the line as it is and as it would be. For the one you like better, press its button. `approve` tells
which trials won; write those into `moods.txt`, and empty `trials.json`.

A pair has its own verdict. The line's usual one is still there when the comparison is over.

## Mr. House

A line comes from the folder of new clips (`house/clips_new`) if it is there, else from the clips in the game. The new
ones are shown larger. After `approve`, move the clips it names into the game's folder, with their `_rest` clips
([MAKING-VIDEOS.md](MAKING-VIDEOS.md)).

- `python tools/sp.py review words` finds out when he says each word. It listens to new recordings with a small speech
  recognition model (`python -m pip install faster-whisper`). Without it, the words are marked about in time.
- If only a wait was made again, the video is still the same, and so would be the take. Raise the line's number in
  `review/house/waits.json`, and the page asks for a new verdict.

## Where the notes are

`serve` runs only on your computer: no other one can open the page. It saves the notes in the workspace, in
`review/<who>/notes.json`.

The folder `build/review/<who>` is complete by itself, so it can also be put on a private site. Published as an artifact
on Claude's site, with a database, it keeps the notes there; the page finds that out by itself. To take them over, save
the database in the form below, and name the file: `python tools/sp.py review approve jane notes.json`. When you publish
a new version, `make` says which films are new and which are no longer used. Send the new ones first and `lines.json`
last, then a page that is open somewhere goes on working. Remember that the films and the words belong to the game:
never make such a page public.

```json
{
  "notes": {
    "11a9e7_1@448ffecb": {"line": "11a9e7_1", "take": "448ffecb", "choice": "fix", "text": "1.2s \"sugar\": wink"}
  },
  "rounds": {"all": {"text": "what goes for all lines"}}
}
```

`choice` is `good`, `minor` or `fix`. With two versions, `version` says which one is good: `first` or `second`.

## What the workspace remembers

In `review/<who>/`:

| file | what | written by |
|---|---|---|
| `notes.json` | verdicts and notes | the page |
| `takes.json` | the take of each line, and how it is acted in it | `make` |
| `judged.json` | the take and the film that were last judged; everything else is new | `approve` |
| `answers.json` | `{line: text}`, what the page says back about a note | you |
| `trials.json` | other directions to compare | you |
| `approved.json` | only for Mr. House: the approved takes. For a drawn face it is `faces/<who>/approved.json` | `approve` |
| `waits.json` | only for Mr. House: which waits were made again, and how often | you |
| `word_times.json` | only for Mr. House: when each word starts | `words` |

Don't delete `takes.json` and `approved.json`: without them, every line would have to be judged again.

## The code

`tools/screenpresence/review/`. Its `__init__.py` says which module does what; the page itself is in `page/`, plain
HTML, CSS and JavaScript without a framework. `occasions/` says in which tab each line belongs. A new face needs a
module there.
