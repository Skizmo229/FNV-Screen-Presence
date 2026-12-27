# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Reads the game's own picture of a face, and what the drawings take over from it: its colour and its tones.

The pictures are the .dds files in the workspace (docs/WORKSPACE.md): faces/<who>/neutral.dds is the face as it usually
looks, alert.dds the red one of a fight. ffmpeg reads them.
"""
from __future__ import annotations

import math

import numpy as np
from PIL import Image

from ... import config
from ...ffmpeg import run_ffmpeg
from .layer import PICTURE_SIZE

SCREEN_GAIN = 2.1
"""How much brighter a robot's screen shows a picture than it is in the file (chosen: it is 1.5 to 2.9 times, depending
on the place on the screen). The tones of all drawings but Victor's are what is seen on the screen; they are divided by
this for the file."""

LUMINANCE = np.array([0.2126, 0.7152, 0.0722], np.float32)     # of red, green and blue (Rec. 709)


def read_picture(who: str, name: str = "neutral") -> np.ndarray:
    """A picture of the game, as an array of rows, columns and red, green, blue (0 to 255)."""
    path = config.workspace() / "faces" / who / f"{name}.dds"
    if not path.is_file():
        raise config.NotConfigured(f"{path} is missing: docs/WORKSPACE.md says which file of the game it is")
    data = run_ffmpeg(["-i", path, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"])
    size = math.isqrt(len(data) // 3)       # they are all square
    return np.frombuffer(data, np.uint8).reshape(size, size, 3).astype(np.float32)


def brightness_of(picture: np.ndarray) -> np.ndarray:
    """How bright every point of a coloured picture is."""
    return picture @ LUMINANCE


def tint_of(picture: np.ndarray, brightness: np.ndarray, where: np.ndarray) -> np.ndarray:
    """The colour of the picture's grey, from its points `where`: red, green and blue for a brightness of 1."""
    return (picture[where].mean(0) / brightness[where].mean()).astype(np.float32)


def enlarged(values: np.ndarray) -> np.ndarray:
    """Smoothly made as large as our pictures: most of the game's are only 256x256."""
    return np.asarray(Image.fromarray(values).resize((PICTURE_SIZE, PICTURE_SIZE), Image.BICUBIC), np.float32)
