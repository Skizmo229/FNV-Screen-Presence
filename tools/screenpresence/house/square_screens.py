# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""His clips for the square screens at Hoover Dam: his robot, and the panels and walls of the power plant.

They are cut like those of the big screen first (cutting.py), wide and green. Here he gets the size and the place that
he has on the game's own square picture, and its colours. The glass of the robot shows only the middle of that picture:
at full size the top of his head would be cut off.
"""
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

from ..ffmpeg import run_ffmpeg
from . import folders
from .eyes import write_late
from .portrait import DAM_ROBOT, DAM_TINT, brightness, read_picture
from .screens import SQUARE_HOUSE_EYES
from .video import TO_YUV, tint_filter, x264

WIDTH, HEIGHT = 1728, 1080          # of the big screen's clips
SIDE = 1024                         # of the square ones
HIS_HEAD = (480, 60, 1180, 1000)    # left, top, right and bottom of his head and collar in a clip

BASE_SIDE = 768                     # a place is measured in a square picture of this size ...
SEARCH_SIDE = 384                   # ... on a copy of this size, which is enough to find it
SCALES = np.arange(0.40, 0.75, 0.0025)
GOOD_LIKENESS = 0.5
FADE = 14                           # lines of BASE_SIDE over which the upper and lower edge of a clip fade out

VIDEO = x264("medium", 16)
JOBS = 3
THREADS = "3"                       # for each of them


@dataclass(frozen=True)
class Place:
    """Where a clip goes on the square picture: how much smaller, and its left and top edge."""

    scale: float
    left: float
    top: float

    def on(self, side: int) -> Place:
        """The same on a square picture of this size."""
        factor = side / BASE_SIDE
        return Place(self.scale * factor, self.left * factor, self.top * factor)


def _grey(picture: Image.Image) -> Image.Image:
    """The picture's brightness."""
    levels = brightness(np.asarray(picture, float) / 255) * 255
    return Image.fromarray(levels.clip(0, 255).astype(np.uint8))


def _edges(picture: Image.Image) -> np.ndarray:
    """How strong the edges are in a picture, around their mean: they are alike whatever the light."""
    slope_y, slope_x = np.gradient(np.asarray(picture.filter(ImageFilter.GaussianBlur(1.5)), float))
    strength = np.hypot(slope_x, slope_y)
    return strength - strength.mean()


def find_place(clip: Image.Image, square: Image.Image) -> Place:
    """The size and the place at which a picture of a clip is most like the game's square one; both grey.

    For every size, all places are compared at once with a Fourier transform.
    """
    wanted = _edges(square.resize((SEARCH_SIDE, SEARCH_SIDE), Image.BICUBIC))
    wanted_spectrum = np.fft.rfft2(wanted)
    head = clip.crop(HIS_HEAD)
    shrink = SEARCH_SIDE / BASE_SIDE
    best_likeness, best = -1.0, Place(0, 0, 0)
    for scale in SCALES:
        width, height = round(head.width * scale * shrink), round(head.height * scale * shrink)
        if max(width, height) >= SEARCH_SIDE:
            break
        edges = _edges(head.resize((width, height), Image.BOX))
        canvas = np.zeros_like(wanted)
        canvas[:height, :width] = edges
        matches = np.fft.irfft2(wanted_spectrum * np.conj(np.fft.rfft2(canvas)), wanted.shape)
        matches = matches[:SEARCH_SIDE - height, :SEARCH_SIDE - width]
        matches = matches / np.sqrt((edges ** 2).sum() * (wanted ** 2).sum())
        top, left = np.unravel_index(matches.argmax(), matches.shape)
        if matches[top, left] > best_likeness:
            best_likeness = matches[top, left]
            best = Place(scale, left / shrink - HIS_HEAD[0] * scale, top / shrink - HIS_HEAD[1] * scale)
    print(f"alike {best_likeness:.2f}, scale {best.scale:.4f} at {best.left:.1f}, {best.top:.1f} of {BASE_SIDE}")
    if best_likeness <= GOOD_LIKENESS:
        raise SystemExit("his face was not found on the game's square picture")
    return best


def his_place() -> Place:
    """Where he belongs on the square screens, from the idle of the big screen and the game's picture."""
    raw = run_ffmpeg(["-i", folders.idle(), "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"])
    first = Image.fromarray(np.frombuffer(raw, np.uint8).reshape(HEIGHT, WIDTH, 3))
    return find_place(_grey(first), _grey(read_picture(DAM_ROBOT)))


def square_filters(place: Place, side: int) -> str:
    """The filters that put a clip of the big screen on a square picture of this size, at this place on it."""
    width, height = round(WIDTH * place.scale / 2) * 2, round(HEIGHT * place.scale / 2) * 2
    left, top = round(place.left), round(place.top)
    # What would be outside the square picture is cut off
    seen_width, seen_height = min(width, side - left) + min(left, 0), min(height, side - top) + min(top, 0)
    crop = f"crop={seen_width}:{seen_height}:{max(0, -left)}:{max(0, -top)}"
    pad = f"pad={side}:{side}:{max(0, left)}:{max(0, top)}:black"
    first_line, end_line = max(0, top), min(side, top + height)
    fade = f"clip(min(Y-{first_line},{end_line}-1-Y)/{round(FADE * side / BASE_SIDE)},0,1)"
    faded = ":".join(f"{colour}='{colour}(X,Y)*{fade}'" for colour in "rgb")
    luma = ".2126:.7152:.0722:0"
    steps = [
        "scale=in_color_matrix=bt709:in_range=tv",
        "format=gbrp",
        f"colorchannelmixer={luma}:{luma}:{luma}",      # grey again
        f"scale={width}:{height}:flags=area",
        crop,
        pad,
        f"geq={faded}",
        tint_filter(folders.inputs() / DAM_TINT),
        TO_YUV,
    ]
    return ",".join(steps)


def run(source: Path, target: Path, side: int = SIDE) -> None:
    """The step "square": makes the square clips from all clips in a folder, and _late.txt for them."""
    target.mkdir(parents=True, exist_ok=True)
    filters = square_filters(his_place().on(side), side)
    clips = sorted(source.glob("*.mp4"))

    def convert(clip: Path) -> None:
        """Makes one of them square."""
        run_ffmpeg(["-i", clip, "-vf", filters, "-an", *VIDEO, "-threads", THREADS, target / clip.name])

    with ThreadPoolExecutor(JOBS) as pool:
        list(pool.map(convert, clips))
    print(f"{len(clips)} clips in {target}")
    write_late(target, SQUARE_HOUSE_EYES)
