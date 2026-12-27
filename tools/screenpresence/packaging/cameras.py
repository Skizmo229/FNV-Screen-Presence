# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Writes ScreenPresence_Cameras.dat: the pictures of the security cameras beside Mr. House in the penthouse.

The game has one still picture for all the small screens. This takes the six views in it apart, for the plugin, which
lets them pan, flicker and change places. The game's archives are only read.

The file: "CAMERAS1", the number of views, for each view its size and its pixels, then the glass of a screen that is
off, from the picture and from its glowing copy, and last how light the glowing copy is for each tone of the picture.
Pixels and tones are blue, green, red.

python tools/sp.py cameras
"""
from __future__ import annotations

import argparse
import io
import struct
from collections.abc import Sequence
from pathlib import Path
from typing import NamedTuple

import numpy as np
from PIL import Image, ImageFilter

from .. import config
from ..fnv import bsa

NAME = "ScreenPresence_Cameras.dat"
MAGIC = b"CAMERAS1"
ARCHIVE = "Fallout - Textures2.bsa"
PICTURE = "textures\\dungeons\\nvlucky38\\nvpenthousemetalconsolescreen01.dds"
GLOW = "textures\\dungeons\\nvlucky38\\nvpenthousemetalconsolescreen01_g.dds"
SCALE = 2                       # the views are written so many times larger than they are in the picture

SOFTEN = ImageFilter.GaussianBlur(0.8)          # takes the blocks of the compression out of an enlarged view ...
SHARPEN = ImageFilter.UnsharpMask(2.4, 60, 2)   # ... and gives it its edges back

# The views get dark towards their edges: how light they are at these distances from an edge, both as a share.
EDGE_DISTANCES = (0, 0.03, 0.09, 0.2)
EDGE_LIGHT = (0.35, 0.55, 0.85, 1)
DARKEST_EDGE = 0.5              # a corner that is darker than this is only lightened as if it were this light

GLOW_SAMPLES = 40               # so many tones are measured, the ones between them are interpolated
GLOW_REACH = 3                  # a measured tone includes the ones so far from it


class Square(NamedTuple):
    """A square part of the game's picture, which is 512x512."""

    x: int
    y: int
    size: int

    def of(self, picture: Image.Image) -> Image.Image:
        """That part of a picture."""
        return picture.crop((self.x, self.y, self.x + self.size, self.y + self.size))


VIEWS = (                       # three large ones and three small ones
    Square(0, 0, 256), Square(256, 0, 256), Square(256, 256, 256),
    Square(128, 256, 128), Square(0, 384, 128), Square(128, 384, 128),
)
SCREEN_OFF = Square(0, 256, 128)


def _read_picture(archive: bsa.Archive, path: str) -> Image.Image:
    """A texture of the game."""
    entry = next(entry for entry in archive.entries if entry.path.lower() == path)
    return Image.open(io.BytesIO(archive.read(entry))).convert("RGB")


def _blue_first(pixels: np.ndarray) -> bytes:
    """Pixels in the order of Direct3D."""
    return pixels[..., ::-1].tobytes()


def _view(picture: Image.Image, square: Square) -> bytes:
    """One view, enlarged and equally light all over: the plugin darkens it again where the screen's edge is."""
    size = SCALE * square.size
    enlarged = square.of(picture).resize((size, size), Image.LANCZOS).filter(SOFTEN).filter(SHARPEN)
    pixels = np.asarray(enlarged, np.float32)
    places = (np.arange(size) + 0.5) / size
    light = np.interp(np.minimum(places, 1 - places), EDGE_DISTANCES, EDGE_LIGHT)
    pixels = np.clip(pixels / np.maximum(light[:, None, None] * light[None, :, None], DARKEST_EDGE), 0, 255)
    return struct.pack("<I", size) + _blue_first(pixels.round().astype(np.uint8))


def _glass(picture: Image.Image) -> bytes:
    """The screen that is off, enlarged."""
    size = SCALE * SCREEN_OFF.size
    return _blue_first(np.asarray(SCREEN_OFF.of(picture).resize((size, size), Image.BICUBIC)))


def _glow_table(picture: Image.Image, glow: Image.Image) -> np.ndarray:
    """How light the glowing copy is for each of the 256 tones of the picture: red, green, blue."""
    tones_of_picture = np.asarray(picture).reshape(-1, 3)
    tones_of_glow = np.asarray(glow).reshape(-1, 3)
    table = np.empty((256, 3), np.uint8)
    for channel in range(3):
        here = tones_of_picture[:, channel]
        there = tones_of_glow[:, channel]
        tones = np.unique(np.quantile(here, np.linspace(0, 1, GLOW_SAMPLES)).round())
        means = [there[np.abs(here.astype(int) - tone) <= GLOW_REACH].mean() for tone in tones]
        table[:, channel] = np.interp(np.arange(256), tones, np.maximum.accumulate(means)).round()
    return table


def cameras(data_folder: Path) -> bytes:
    """The contents of the file, made from the archives in the game's Data folder."""
    with bsa.Archive(data_folder / ARCHIVE) as archive:
        picture = _read_picture(archive, PICTURE)
        glow = _read_picture(archive, GLOW)
    parts = [MAGIC, struct.pack("<I", len(VIEWS))]
    parts += [_view(picture, square) for square in VIEWS]
    parts += [_glass(picture), _glass(glow)]
    parts.append(_blue_first(_glow_table(picture, glow)))
    return b"".join(parts)


def main(arguments: Sequence[str] | None = None) -> None:
    """Writes the file beside the faces."""
    parser = argparse.ArgumentParser(
        prog="python tools/sp.py cameras", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.parse_args(arguments)
    contents = cameras(config.game_data())
    config.FACE_FILES.mkdir(parents=True, exist_ok=True)
    path = config.FACE_FILES / NAME
    path.write_bytes(contents)
    print(f"{path}: {len(VIEWS)} views, {len(contents) / 1e6:.1f} MB")
