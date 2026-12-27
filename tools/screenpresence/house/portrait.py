# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What the generator gets to look at, a grey portrait of 16:9; and the table that gives its videos their colour back.

Both are made from the game's own picture of a face. The game stores Mr. House's face squeezed into a square, and his
screen stretches it to about 16:10. Here that is undone, black is put at the sides, and the colour is taken out. In the
finished videos the table gives each grey the average colour which the original has at that brightness.

The portraits are pictures of the game, so they stay in the workspace.
"""
from __future__ import annotations

import io
import tempfile
from pathlib import Path
from typing import NamedTuple

import numpy as np
from PIL import Image, ImageFilter

from .. import config
from ..ffmpeg import run_ffmpeg
from ..fnv import bsa
from . import folders
from .screens import ELIJAH, HOUSE, SCREEN_ASPECT, SCREENS
from .video import tint_filter

HEIGHT, FRAME_WIDTH = 1080, 1920
FACE_WIDTH = round(HEIGHT * SCREEN_ASPECT / 2) * 2
LUMA = np.array([0.2126, 0.7152, 0.0722])       # how bright red, green and blue look (BT.709)

TABLE_SIZE = 33             # steps of each colour in a tint table
BRIGHTNESS_STEPS = 256
FEWEST_PIXELS = 20          # a brightness that fewer pixels have says nothing about the colour

DEAD_MONEY = "DeadMoney - Main.bsa"
DAM_TINT = "dam/house_dam_tint.cube"            # for the square screens at Hoover Dam (square_screens.py)


class GamePicture(NamedTuple):
    """A texture of the game."""

    archive: str
    path: str


PENTHOUSE_SCREEN = GamePicture(
    "Fallout - Textures2.bsa", "textures\\dungeons\\nvlucky38\\nvpenthousemetalconsolescreenhouse.dds"
)
DAM_ROBOT = GamePicture("Fallout - Textures.bsa", "textures\\creatures\\securitron\\mrhouse_neutral.dds")
HOLOGRAM = GamePicture(
    DEAD_MONEY, "textures\\nvdlc01\\clutter\\nvdlc01_elijah-projector\\nvdlc01_elijah-projector.dds"
)
VAULT_SEAL = GamePicture(DEAD_MONEY, "textures\\nvdlc01\\dungeons\\casino\\vault\\nvdlc01_vault-seal.dds")


def _png_of(file: Path) -> bytes:
    """A picture file, also a .dds one, as a PNG file."""
    return run_ffmpeg(["-i", file, "-frames:v", "1", "-f", "image2pipe", "-c:v", "png", "-"])


def read_texture(texture: GamePicture) -> bytes:
    """The texture as a PNG file."""
    with bsa.Archive(config.game_data() / texture.archive) as archive:
        entry = next(entry for entry in archive.entries if entry.path.lower() == texture.path)
        dds = archive.read(entry)
    with tempfile.TemporaryDirectory() as folder:       # ffmpeg can't read such a file from a pipe
        file = Path(folder) / "texture.dds"
        file.write_bytes(dds)
        return _png_of(file)


def read_picture(texture: GamePicture) -> Image.Image:
    """The texture as a picture."""
    return Image.open(io.BytesIO(read_texture(texture))).convert("RGB")


def _as_png(picture: Image.Image) -> bytes:
    """The picture as a file."""
    file = io.BytesIO()
    picture.save(file, "png")
    return file.getvalue()


def _read_colours(image: bytes, filters: str = "null") -> np.ndarray:
    """The colours of an image file at a size of 1024 x 1024: pixels x (red, green, blue), 0 to 1."""
    arguments = ["-i", "pipe:0", "-vf", f"{filters},scale=1024:1024", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"]
    return np.frombuffer(run_ffmpeg(arguments, image), np.uint8).reshape(-1, 3).astype(np.float64) / 255.0


def brightness(colours: np.ndarray) -> np.ndarray:
    """How bright colours look; the last axis is red, green, blue."""
    return colours @ LUMA


# ---- the tint table ----


def _average_colours(colours: np.ndarray) -> np.ndarray:
    """The average colour at each of BRIGHTNESS_STEPS degrees of brightness; gaps are filled from their neighbours."""
    steps = np.minimum((brightness(colours) * BRIGHTNESS_STEPS).astype(int), BRIGHTNESS_STEPS - 1)
    counts = np.bincount(steps, minlength=BRIGHTNESS_STEPS)
    known = counts > FEWEST_PIXELS
    middles = (np.arange(BRIGHTNESS_STEPS) + 0.5) / BRIGHTNESS_STEPS
    averages = np.zeros((BRIGHTNESS_STEPS, 3))
    for colour in range(3):
        sums = np.bincount(steps, colours[:, colour], minlength=BRIGHTNESS_STEPS)
        averages[:, colour] = np.interp(middles, middles[known], sums[known] / counts[known])
    return averages


def write_tint_table(image: bytes, path: Path) -> None:
    """Writes the table, a .cube file, that gives a grey copy of this image file its colours back."""
    averages = _average_colours(_read_colours(image))
    # A grey pixel is as bright as its value says, so the colours are looked up by their own brightness.
    levels = np.maximum.accumulate(brightness(averages))
    steps = np.linspace(0, 1, TABLE_SIZE)
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="ascii") as file:
        file.write(f'TITLE "House green tint"\nLUT_3D_SIZE {TABLE_SIZE}\n')
        for blue in steps:                      # the format wants red to change fastest
            for green in steps:
                for red in steps:
                    level = LUMA[0] * red + LUMA[1] * green + LUMA[2] * blue
                    colour = tuple(np.interp(level, levels, averages[:, channel]) for channel in range(3))
                    file.write("%.6f %.6f %.6f\n" % colour)
    print(f"wrote {path}")


# ---- the portraits ----


def write_wide_portrait(image: bytes, path: Path) -> None:
    """The portrait of a face that the game stretches: Mr. House on his big screen."""
    filters = f"scale={FACE_WIDTH}:{HEIGHT}:flags=lanczos,hue=s=0,pad={FRAME_WIDTH}:{HEIGHT}:(ow-iw)/2:0:black"
    path.parent.mkdir(parents=True, exist_ok=True)
    run_ffmpeg(["-i", "pipe:0", "-vf", filters, "-frames:v", "1", path], image)
    print(f"wrote {path}")


def write_square_portrait(picture: Image.Image, path: Path) -> None:
    """The portrait of a face that is square in the game too. It is small there, so its blocks are smoothed away."""
    levels = brightness(np.asarray(picture, float) / 255) * 255
    face = Image.fromarray(levels.round().astype(np.uint8))
    while face.width < HEIGHT:                  # in steps, evened out between them: smoother than all at once
        side = min(HEIGHT, face.width * 3 // 2)
        face = face.resize((side, side), Image.LANCZOS).filter(ImageFilter.GaussianBlur(0.55))
    face = face.filter(ImageFilter.UnsharpMask(2.2, 70, 2))
    frame = Image.new("L", (FRAME_WIDTH, HEIGHT), 0)
    frame.paste(face, ((FRAME_WIDTH - HEIGHT) // 2, 0))
    path.parent.mkdir(parents=True, exist_ok=True)
    frame.convert("RGB").save(path)
    print(f"wrote {path}")


def _print_error(original: bytes, portrait: Path, table: Path) -> None:
    """Colours the portrait again and says how far it is from the original: about 2 for the big screen."""
    back = f"{tint_filter(table)},crop={FACE_WIDTH}:{HEIGHT}"
    error = np.abs(_read_colours(original) - _read_colours(portrait.read_bytes(), back)).mean() * 255
    print(f"coloured again, it is {error:.1f} of 255 steps from the original")


def make_for_house(folder: Path, picture: Path | None = None) -> None:
    """The portrait and the table for the big screen, and the table for the square screens at Hoover Dam.

    picture: a sharper version of the game's texture, square like it; the videos become as sharp as their portrait. The
    square screens get the big screen's portrait too, as the game's square picture of him is too small for a good one.
    """
    texture = _png_of(picture) if picture else read_texture(PENTHOUSE_SCREEN)
    portrait, table = folder / HOUSE.picture, folder / SCREENS["lucky38"].tint
    write_wide_portrait(texture, portrait)
    write_tint_table(texture, table)
    _print_error(texture, portrait, table)
    write_tint_table(read_texture(DAM_ROBOT), folder / DAM_TINT)


def make_for_elijah(folder: Path) -> None:
    """One portrait for both of his screens, and a table for each: the blue hologram, and the vault's green screen."""
    seal = read_picture(VAULT_SEAL)
    vault_screen = seal.crop((seal.width // 2, 0, seal.width, seal.height))     # the other half is the vault's door
    write_square_portrait(read_picture(HOLOGRAM), folder / ELIJAH.picture)
    write_tint_table(read_texture(HOLOGRAM), folder / SCREENS["elijah_fountain"].tint)
    write_tint_table(_as_png(vault_screen), folder / SCREENS["elijah_vault"].tint)


def run(who: str, picture: Path | None = None, folder: Path | None = None) -> None:
    """The step "portrait": for "house", from this picture if there is one, or for "elijah"."""
    folder = folder or folders.inputs()
    if who == "elijah":
        make_for_elijah(folder)
    else:
        make_for_house(folder, picture)
