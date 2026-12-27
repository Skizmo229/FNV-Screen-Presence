# How Screen Presence works

This page explains the ideas behind the mod, for anyone who is curious or wants to change it. Which file does what is in
[ARCHITECTURE.md](ARCHITECTURE.md).

## Putting a moving picture on a screen of the game

A screen in Fallout: New Vegas is a piece of glass in a 3D model with a texture on it: `victor_neutral.dds`,
`nvpenthousemetalconsolescreenhouse.dds` and so on. The game loads the texture once and never changes it.

The plugin looks for that texture in the game's list of loaded textures and puts another Direct3D texture in its place,
one of its own. Whatever it copies into that texture is what the player sees. When the player walks away, or the mod is
switched off, the game gets its original back.

That is all it takes: no model is changed, no record is edited, and **no code of the game is patched**. It also means
that the mod works on every robot that carries one of those pictures, wherever it stands and whatever script put it
there.

Where many robots share a picture (the police, the army), each robot needs a texture of its own, or they would all speak
at once. So each of them gets a copy of the texture object in its own material.

## Knowing who says what

The game keeps a list of the sounds it is playing. For each one it knows the file and the object it comes from. In every
frame the plugin looks through that list for voices. The name of the file tells which line it is
(`vdialoguemrhouse_greeting_00116b50_1`), and the object tells which robot says it.

The game lists a voice up to a second before it can be heard, while it prepares the lip data. That time is used: Mr.
House already moves into the first pose of his next line. How long it will take can be worked out from the size of the
lip file, so he moves for exactly that long and is there with the first sound.

When the game is paused, the voice stops, and so does the face.

## Mr. House: videos

For every line there is a small video, without sound, that was generated from the original recording and one picture of
him. Windows decodes it on a thread of its own, and the plugin shows the picture that is due.

A conversation is more than its lines. Between them he has to be somewhere:

- After a line that waits for your answer, a **rest** plays: a few seconds of him listening, which begin where the line
  ends and repeat without a seam.
- When nothing is said for longer, he goes over into the **idle**, a longer loop.
- From one to the next, one picture is **morphed** into the other: the plugin finds out which part of his face went
  where and moves it there. The further he has to go, the longer it takes.
- When there is no time for that, because you interrupt him or skip a line, the picture glitches for a moment, as an old
  television would, and behind the glitch he jumps.

## The Securitrons: drawings

Their faces are not videos. The mod brings the parts of each face as cut-out drawings: head, hat, 32 mouths, 20 pairs of
eyes, brows, a cigar. The plugin puts them together 12.5 times a second, as cartoons do, on threads of its own. That
needs 50 MB for all of them instead of many gigabytes, and lets them react to what happens.

What a face does while it talks is prepared: for every line, a list says which mouth, eyes, brows and position of the
head are seen in which twelfth of a second. The Python tools work that out from four things:

1. **The sounds.** Speech recognition finds out when which sound is spoken; each sound has a mouth.
2. **The game's own lip file.** Its mouths are often off, but its blinks and movements of the head are good.
3. **How loud he is.** Louder means a mouth that is open wider.
4. **The mood.** A text file says, for every line, how the robot feels from which word on. That part was done by hand,
   by reading the script.

What a face does while nobody talks is decided in the game: it blinks, looks around in its own way, follows the player
with its eyes, narrows them when something has alerted it, winces when it is hit.

Robots further away share a few finished drawings, so that a street full of police costs no more than one of them.

## The effects

The original game has effects of its own: its idle animations roll the picture, let the light flicker, and crackle. They
do it by moving the texture on the glass. The plugin gives those animations a place of its own to write to. So the game
goes on as before, but what is seen of it is up to the plugin: nothing, the original, or the mod's own glitches, at a
time of each robot's own.

The same trick keeps the screen in its place when a robot dies: the game's animation pulls the glass back into the
casing, and nobody would see the picture shrink to a dot.

## The curved glass

The glass of the screens is curved in the models, but the picture on it glows evenly right to the frame, so it looks
flat. The plugin lays the look of a thick glass over every picture: it bends it a little outwards, darkens it towards
the edge, and puts light on the rim. On the robot closest to the player and on the big screens, the light and the
picture behind the glass shift as the player walks around them.

## Being a good guest

- The game's thread never waits for the plugin. Decoding and drawing happen elsewhere; a frame takes what is ready. The
  cost per frame is a few tenths of a millisecond.
- Everything that is taken from the game is given back: when the player leaves, when a game is loaded, when a setting is
  switched off.
- Reading the memory of a running game can go wrong when an object vanishes. Such reads are guarded, and then simply
  find nothing.
- All addresses belong to one version of the game. On any other the plugin refuses to start.
