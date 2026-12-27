# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Shows a drawn face as PNG pictures, to judge a drawing without the game: build/preview/<face>_<sheet>.png

    python tools/sp.py preview <face|all> [<sheet> ...]

The sheets; without any, all of them are made:

    original    the game's own picture, and ours with the same look beside it
    mouths      every mouth with a smile and without
    eyes        every pair of eyes, and the brows in every turn
    moods       every mood

Everything is as bright as on the robot's screen. The smoke of cigarette and cigar is only on the first sheet. To see a
face move, run the plugin's test program or the game.
"""
from __future__ import annotations

import argparse
from collections.abc import Sequence
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import NamedTuple

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from .. import config
from .acting.character import Character
from .acting.vocabulary import BROW_TURNS, MOUTHS, Brow, Mood
from .characters import CHARACTERS
from .drawing.all_faces import FACE_CLASSES
from .drawing.common_face import CommonFace
from .drawing.drawn_face import DrawnFace, Look
from .drawing.game_picture import SCREEN_GAIN
from .drawing.layer import PICTURE_SIZE, reduced

FOLDER = config.BUILD / "preview"
THREADS = 4
BACKGROUND = (24, 24, 28)
GAP = 8                         # between the pictures of a sheet
TITLE_HEIGHT, TITLE_SIZE = 40, 24
SHEET_WIDTH = 2400
CHANGED = 8                     # brightness by which a point has to differ between the pictures to count as changed
MARGIN = 30                     # what is shown around the points that change

SOUNDS = {                      # what each mouth is for
    "closed": "M B P, silence", "teeth": "S T D Z", "ee": "EE", "ch": "CH J SH", "n": "N", "small": "short I, K G",
    "half": "E", "wide": "A", "big": "loud A", "oh": "O", "ooh": "OO", "w": "W", "r": "R", "fv": "F V",
    "l": "L, long N", "th": "TH",
}
LOW_BROWS = -12                 # so far down, the brows of the police robot come out from behind his visor
MOUTHS_OF_LOUD_MOODS = ((1.3, "big"), (1.2, "wide"), (1.05, "half"))    # from which mouth_opening on


class Cell(NamedTuple):
    """One picture of a sheet."""

    title: str
    look: Look


# ---------------------------------------------------------------- what is on the sheets

def mouth_cells(_character: Character) -> list[Cell]:
    """Every mouth, first smiling and then not."""
    return [
        Cell(SOUNDS[name] + ("" if smile else ", no smile"), Look(name, smile))
        for smile in (True, False) for name in MOUTHS
    ]


def eye_cells(character: Character) -> list[Cell]:
    """Every way to use the eyes, and every turn of the brows."""
    eyes = [Cell(name, Look(eyes=pose)) for name, pose in character.eyes.items()]
    brows = []
    for turn in BROW_TURNS:
        if FACE_CLASSES[character.name].wears_hat:
            look = Look(smile=False, right_brow=Brow(LOW_BROWS, turn))
        else:
            look = Look(left_brow=Brow(0, turn), right_brow=Brow(0, turn))
        brows.append(Cell(f"brows {turn}", look))
    return eyes + brows


def mood_cells(character: Character) -> list[Cell]:
    """Every mood, with a mouth that is open in the loud ones."""
    cells = []
    for name, mood in character.moods.items():
        eyes = character.eyes[mood.eyes]
        look = Look(_mouth_of(mood), mood.smile, eyes, mood.left_brow, mood.right_brow, mood.head)
        cells.append(Cell(name, look))
    return cells


def _mouth_of(mood: Mood) -> str:
    """The mouth that a mood is shown with."""
    for opening, mouth in MOUTHS_OF_LOUD_MOODS:
        if mood.mouth_opening >= opening:
            return mouth
    return "closed"


ORIGINAL = "original"
SHEETS = {"mouths": (mouth_cells, 8), "eyes": (eye_cells, 5), "moods": (mood_cells, 5)}     # and how many in a row


# ---------------------------------------------------------------- drawing them

def as_image(picture: np.ndarray) -> Image.Image:
    """An image of red, green and blue from 0 to 255."""
    return Image.fromarray(picture.round().astype(np.uint8))


def laid_out(images: Sequence[Image.Image], titles: Sequence[str], columns: int) -> Image.Image:
    """The images in rows, each with its title above it. All have the same size."""
    width, height = images[0].width + GAP, images[0].height + TITLE_HEIGHT + GAP
    rows = -(-len(images) // columns)
    sheet = Image.new("RGB", (columns * width, rows * height), BACKGROUND)
    draw = ImageDraw.Draw(sheet)
    font = ImageFont.load_default(TITLE_SIZE)
    for i, (image, title) in enumerate(zip(images, titles)):
        x, y = i % columns * width + GAP // 2, i // columns * height
        draw.text((x + GAP, y + GAP), title, fill="white", font=font)
        sheet.paste(image, (x, y + TITLE_HEIGHT))
    return sheet


def changing_part(pictures: np.ndarray) -> tuple[int, int, int, int]:
    """The box around everything that isn't the same in all pictures: left, top, right, bottom."""
    is_changed = (pictures.max(0) - pictures.min(0) > CHANGED).any(-1)
    if not is_changed.any():
        return 0, 0, PICTURE_SIZE, PICTURE_SIZE
    rows, columns = np.nonzero(is_changed)
    left, top = max(columns.min() - MARGIN, 0), max(rows.min() - MARGIN, 0)
    right, bottom = min(columns.max() + MARGIN, PICTURE_SIZE), min(rows.max() + MARGIN, PICTURE_SIZE)
    return int(left), int(top), int(right), int(bottom)


def draw_sheet(face: DrawnFace, cells: Sequence[Cell], columns: int) -> Image.Image:
    """A sheet with these looks, cut to the part of the face in which they differ."""
    with ThreadPoolExecutor(THREADS) as pool:
        pictures = np.stack(list(pool.map(lambda cell: face.picture(cell.look, with_smoke=False), cells)))
    box = changing_part(pictures)
    width = SHEET_WIDTH // columns - GAP
    size = width, round(width * (box[3] - box[1]) / (box[2] - box[0]))
    images = [as_image(picture).crop(box).resize(size, Image.LANCZOS) for picture in pictures]
    return laid_out(images, [cell.title for cell in cells], columns)


def draw_comparison(face: DrawnFace) -> Image.Image:
    """The game's own picture as the robot's screen shows it, and ours with the same look, in the same place."""
    original = as_image((face.game_picture() * SCREEN_GAIN).clip(0, 255))
    original = original.resize((PICTURE_SIZE, PICTURE_SIZE), Image.BILINEAR)
    ours = as_image(face.picture(face.original_look, shift=(0, 0)))
    return laid_out([original, ours], ["the game's own picture", "drawn"], columns=2)


def draw_big_screen(face: CommonFace) -> Image.Image:
    """The face on the large screen in the penthouse."""
    screen = face.big_screen
    figure = face.figure(face.original_look)
    height, width = screen.light.shape[:2]
    scale = 1 / screen.face_size
    left, top = (own - middle * scale for own, middle in zip(screen.own_middle, screen.face_middle))

    def on_screen(values: np.ndarray) -> np.ndarray:
        """An array of a layer's size, where it is on the screen."""
        image = Image.fromarray(reduced(values))
        placed = image.transform((width, height), Image.AFFINE, (scale, 0, left, 0, scale, top), Image.BILINEAR)
        return np.asarray(placed)

    light = 1 - on_screen(figure.cover) + on_screen(figure.tone) / screen.tone_like_light
    return as_image((screen.light * light[..., None]).clip(0, 255))


# ---------------------------------------------------------------- the program

def save(image: Image.Image, path: Path) -> None:
    """Writes a PNG and says where it is."""
    path.parent.mkdir(parents=True, exist_ok=True)
    image.save(path)
    print(path)


def preview(who: str, sheets: Sequence[str]) -> None:
    """Makes the sheets of a face. One that would be empty is left out."""
    face, character = FACE_CLASSES[who](), CHARACTERS[who]
    if ORIGINAL in sheets:
        save(draw_comparison(face), FOLDER / f"{who}_{ORIGINAL}.png")
        if isinstance(face, CommonFace) and face.big_screen:
            save(draw_big_screen(face), FOLDER / f"{who}_big_screen.png")
    for name, (cells_of, columns) in SHEETS.items():
        cells = cells_of(character)
        if name in sheets and cells and who != "no_signal":     # that picture has no parts
            save(draw_sheet(face, cells, columns), FOLDER / f"{who}_{name}.png")


def main(arguments: Sequence[str] | None = None) -> None:
    """Makes the sheets that the command line asks for."""
    parser = argparse.ArgumentParser(
        prog="python tools/sp.py preview", description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument("face", choices=["all", *CHARACTERS])
    parser.add_argument("sheets", nargs="*", default=[], metavar="sheet", help=", ".join([ORIGINAL, *SHEETS]))
    options = parser.parse_args(arguments)
    unknown = set(options.sheets) - {ORIGINAL, *SHEETS}
    if unknown:
        parser.error(f"there is no sheet {', '.join(sorted(unknown))}")
    for who in CHARACTERS if options.face == "all" else [options.face]:
        preview(who, options.sheets or [ORIGINAL, *SHEETS])
