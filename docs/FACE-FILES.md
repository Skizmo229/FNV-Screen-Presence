# The face files

This page describes `ScreenPresence_<Name>.dat`, the files the plugin draws the Securitrons' faces from, byte by byte.
It is for anyone who changes what is in them, on either side.

There is one file for each face. The tools write them (`python tools/sp.py faces all`, into `build/faces/`), and the
plugin reads them while the game runs:

| file | face | kind |
|---|---|---|
| `ScreenPresence_Victor.dat` | Victor | `VICTOR03` |
| `ScreenPresence_Jane.dat` | Jane | `JANE0002` |
| `ScreenPresence_Marilyn.dat` | Marilyn | `MARILYN2` |
| `ScreenPresence_Police.dat` | the police robots | `POLICE02` |
| `ScreenPresence_Army.dat` | the soldiers (Mark II) | `ARMY0002` |
| `ScreenPresence_YesMan.dat` | Yes Man | `FACE0002` |
| `ScreenPresence_Muggy.dat` | Muggy | `FACE0002` |
| `ScreenPresence_Berserk.dat` | the robots gone mad in Old World Blues | `FACE0002` |
| `ScreenPresence_Null.dat` | the damaged ones there, "no signal" | `FACE0002` |

`ScreenPresence_Cameras.dat` lies beside them but is something else: the pictures of the security cameras
(`tools/screenpresence/packaging/cameras.py`).

## Who writes and who reads what

| part of the file | written by (`tools/screenpresence/faces/`) | read by (`plugin/ScreenPresence/src/faces/`) |
|---|---|---|
| all of it, in its order | `export/face_file.py` | `face_file.cpp` (`ReadFaceFile`), which also checks it |
| colours, wall, grain, sprites | `export/drawings.py`, from what `drawing/` draws | `drawing/face_drawing.cpp` puts them together, `drawing/face_colours.cpp` looks up the colours |
| cigarette, cigar | `drawing/victor/cigarette.py`, `drawing/army/cigar.py` | `drawing/face_drawing.cpp`; `drawing/smoke_drawing.cpp` for what rises from them |
| earrings, chin straps, hair that swings | `drawing/jane/jewellery.py`, `drawing/army/chin_straps.py`, `drawing/marilyn/hair.py`, `drawing/marilyn/curl.py` | `drawing/earrings_and_straps.cpp` |
| neckerchief | `drawing/victor/neckerchief.py` | `drawing/neckerchief.cpp` |
| the large screen in the penthouse | `drawing/yes_man/screens.py` | `drawing/big_screen_drawing.cpp` |
| how a face waits | `Manners` in `drawing/common_face.py` | `manners.cpp` |
| lines and steps | `export/lines.py`, from what `acting/` works out | `spoken_line.h`, `line_listener.cpp`, `acting/face_acting.cpp` |

The order of the mouths, eyes and turns is the same on both sides: `acting/vocabulary.py` in the tools, `face_limits.h`
in the plugin.

## Conventions

- Numbers are little-endian. `u8`, `u16`, `u32` are unsigned, `i8`, `i16`, `i32` signed, `f32` is a float of 4 bytes.
- The parts follow each other without gaps and without a table of contents: where one begins is known only by reading
  all that is before it. Everything is a multiple of 4 bytes long, so the plugin uses it where it lies in memory.
- A picture is 1024 x 1024 points. (0, 0) is its upper left corner; x goes to the right, y down. Left and right are
  those of the picture, not of the robot.
- Everything lies where it is seen on the robot's screen while the head is upright and hasn't moved. (The drawings are
  made where the game's own picture has the face; the tools add the way from there to the middle of the glass.)
- Brightness is that of the game's texture. The screen in the game shows a texture about twice as bright. It is stored
  times 256, as a `u16`.
- Turns are clockwise, in degrees.

A **sprite** is a cut-out of the picture:

| type | what |
|---|---|
| `i32` x 4 | x and y of its upper left corner, its width w, its height h |
| `u16` x 2 for each of its w * h points, row by row | the brightness times 256, already multiplied by the cover; and the cover, 0 (nothing) to 65535 (solid) |

To lay a sprite over what is there: `new = sprite + old * (65535 - cover) / 65535`, for both numbers.

An **empty sprite** is only the four numbers, all 0. It stands for a part that isn't there. Only the places that are
marked "may be empty" allow it. Any other sprite must be at least one point large and lie within the picture.

A **point** is two `f32`, x and y.

## The beginning: all kinds

| bytes | type | what |
|---|---|---|
| 8 | text | the kind; the last two digits count its versions |
| 24,576 | `f32` x 3 x 2048 | **colours**: red, green and blue (0 to 255) for the brightnesses 0, 1/8, 2/8 ... 2047/8. If the settings give the screen another colour, the plugin takes that instead (`drawing/screen_colours.cpp`) |
| 24,576 | `f32` x 3 x 2048 | **alert colours**, the same for the red picture of a fight. Only in `FACE0002` and `MARILYN2`; for the other kinds the plugin has them (`drawing/face_colours.cpp`) |
| 2,097,152 | `u16` x 1024 x 1024 | the **wall**: the brightness (times 256) of what is behind everything that moves. Victor's includes his neck |
| 2,097,152 | `i16` x 1024 x 1024 | the **grain** of the paper. A point with the brightness b becomes `b + grain * min(b, 90) / 65536`. Dark tones have less of it, black has none |

Then come the parts of the face, in an order that depends on the kind.

Three groups are in every kind, always in this order:

- **32 mouths**: 16 with a smile, then the same 16 without. The order is `closed teeth ee ch n small half wide`,
  `big oh ooh w r fv l th`. Where a face has a jaw that moves, it is part of the mouth.
- **20 pairs of eyes**: `open half shut left right up down wide happy stern sad lazy "lazy left" wink`,
  `"half left" "half right" "far left" "far right" "narrow left" "narrow right"`.
- **Brows**, for the five turns -2 (sorrow) to 2 (anger): the left brow five times and then the right one five times;
  for the two robots with a hat five times both at once. They are drawn at their usual height; the plugin moves them up
  and down (-16 to 20 points).

## `VICTOR03`

His head leans around (470, 610), the lips hold the cigarette at (604, 514.5) when the mouth is shut, and its glowing
end is then at (703, 519). These three are constants of the plugin, not in the file.

| what | how many |
|---|---|
| neckerchief | 1 sprite |
| head, without eyes, brows and cigarette, with a shut mouth's jaw but no mouth | 1 sprite |
| mouths | 32 times: the mouth with its part of the head (it replaces the head there), and the upper lip that lies in front of the cigarette (may be empty) |
| eyes | 20 sprites |
| brows | 10 sprites |
| cigarette | 90 sprites: for each of the three ways that lips hold it (shut around it; open, with its end behind the lip; open, with all of its end seen) the angles -5 to 24 degrees |
| rests | 32 times, for each mouth: `i32` x 2 how far the cigarette goes to the right and down, `i32` which of the three ways, `f32` how many degrees it hangs when nothing moves |

From the back: wall, head with mouth, eyes, brows, cigarette, upper lip, neckerchief, and in front of that once more
what of the head is above his neck; smoke.

## `JANE0002`

| what | how many |
|---|---|
| the point that her head leans around | 1 point |
| hair behind her face | 1 sprite |
| earrings, left and right | 2 times: the point it hangs from, and a sprite that hangs straight down |
| face, without eyes, brows and mouth | 1 sprite |
| hair in front of her face, with the line of her jaw | 1 sprite |
| flower | 1 sprite |
| mouths | 32 sprites |
| eyes | 20 sprites |
| brows | 10 sprites |

From the back: hair, earrings, face, mouth, eyes, brows, front hair, flower.

## `MARILYN2`

| what | how many |
|---|---|
| the point that her head leans around | 1 point |
| the ends of her hair, left and right | 2 times: the point it turns around, and a sprite of it at rest |
| earrings, left and right | 2 times: the point it hangs from, and a sprite that hangs straight down |
| the big curl | the point it turns around, and a sprite of it at rest |
| hair behind her face, without its ends | 1 sprite |
| face, without eyes, brows and mouth | 1 sprite |
| what lies over it: its outline, and the edge of her hair | 1 sprite |
| mouths | 32 sprites |
| eyes | 20 sprites |
| brows | 10 sprites |

From the back: ends of her hair, hair, face, mouth, eyes, brows, outline, earrings, curl.

## `POLICE02`

| what | how many |
|---|---|
| the point that his head leans around | 1 point |
| head, without the jaw | 1 sprite |
| nose, with the folds beside it | 1 sprite |
| jaw with the mouth | 32 sprites |
| eyes | 20 sprites |
| both brows | 5 sprites |
| hat | 5 sprites, turned by -5, -2.5, 0, 2.5 and 5 degrees |

From the back: head, jaw, nose, eyes, brows, hat. In the steps of his lines the numbers of the left brow are those of
his hat, and the numbers of the right one are for both brows. The same is true of the soldier.

## `ARMY0002`

| what | how many |
|---|---|
| the point that his head leans around | 1 point |
| head, without the jaw | 1 sprite |
| nose | 1 sprite |
| chin straps, left and right | 2 times: 5 points, where its hook is for each turn of the helmet; the hook in the sprite, 1 point; a sprite that hangs straight down |
| where his lips hold the cigar | 1 point |
| the end of the cigar, where its smoke comes from | 1 point |
| jaw with the mouth | 32 sprites |
| eyes | 20 sprites |
| both brows | 5 sprites |
| wrinkles on his forehead, seen while his brows are up by more than 8 points | 1 sprite |
| helmet | 5 sprites, turned by -5, -2.5, 0, 2.5 and 5 degrees |
| inside of the helmet | 5 sprites, turned in the same way |
| cigar | 30 sprites, for the angles -5 to 24 degrees |
| rests | 32 times, as Victor's; how far to the right and the way of holding it are always 0 |

From the back: inside of the helmet, left strap, head, jaw, nose, eyes, brows, wrinkles, cigar, right strap, helmet;
smoke.

## `FACE0002`

The common kind. A new face should be one of these: the plugin needs no changes for it as long as its file has all that
is special about it.

| type | what |
|---|---|
| point | what the head leans around |
| point | where steam rises; without steam it means nothing |
| `u32` | how it waits while nobody talks: 0 friendly, 1 Yes Man, 2 on edge (Muggy), 3 broken: the picture slips and flickers |
| `u32` | what else it has: 1 steam, 2 the large screen; 3 both |
| sprite | what is at the back (may be empty) |
| sprite | what is in front of the mouth (may be empty) |
| 32 sprites | mouths (may be empty) |
| 20 sprites | eyes (may be empty) |
| 10 sprites | brows (may be empty) |

From the back: back, mouth, front, eyes, brows; steam. At least one of the parts has to be there.

If the flag for the large screen is set, this follows:

| type | what |
|---|---|
| `i32` x 2 | width and height of its picture, multiples of 8 and at most 4096 |
| point | where the middle of the face is on it |
| `f32` | how large the face is on it; 1 is its size on the robot |
| `f32` | the brightness of the drawing that is as light as the screen itself. Darker tones shade the screen, lighter ones brighten it |
| point | the middle of the face in its own drawing |
| `u8` x 3 x width x height | the screen without the face: blue, green, red |

## The end: the lines

All kinds end with what the face does in every line of dialogue it can say:

| type | what |
|---|---|
| `u32` | how many lines follow |

and for each line

| bytes | type | what |
|---|---|---|
| 80 | text | the name of the voice file in lower case, without folder and extension, filled up with zeros (at least one) |
| 4 | `f32` | how long the recording is, in seconds |
| 4 | `u32` | how many steps follow, at least 1 |
| 20 each | steps | one for every 0.08 seconds from the beginning on, and for a little while after the recording |

A step:

| byte | type | what |
|---|---|---|
| 0 | `u8` | the mouth: its place among the 32 |
| 1 | `u8` | the eyes: their place among the 20 |
| 2 | `i8` | left brow: how far up, -16 to 20 points |
| 3 | `i8` | left brow: its turn, -2 to 2 |
| 4 | `i8` | right brow: how far up |
| 5 | `i8` | right brow: its turn |
| 6 | `u8` | 1 while the voice isn't there yet: the face goes on with what it did before |
| 7 | `u8` | not used, 0 |
| 8 | `f32` | how far the head leans, in degrees |
| 12 | `f32` | how far the head is moved to the right, in points |
| 16 | `f32` | how far it is moved down |

A file for a face without recordings has the number 0 here and ends.

## When you change something

- The plugin checks every number that could make it read or draw outside of something, and shows the game's own picture
  if the file fails. A face that stays still in the game may be a file that it refused; `ScreenPresence.log` says so.
- A new part, or another order, needs a new kind: count its last digits up on both sides, so that a plugin never reads a
  file that was made for another one.
- New mouths and eyes go to the end of their lists, on both sides.
- `python tools/sp.py preview <face>` shows the drawings without the game.
