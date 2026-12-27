# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""His own blinks, taken from the generated videos and kept for use in other places.

For each blink the library (blinks.npz among the inputs) holds grey pictures of the part around his eyes, from just
before the blink to just after it, and how each of them has to be bent so that the face around his eyes stands where it
stood before the blink: in a real blink his whole head nods along, and that nod must not come with it.

Which blinks these are is written in data/house/blinks.json, the best ones first. The file is made from the videos with
the step "learn-blinks".
"""
from __future__ import annotations

import json
from pathlib import Path
from typing import NamedTuple

import numpy as np
import torch
import torch.nn.functional as functional

from ..ffmpeg import run_ffmpeg
from . import folders
from .bending import DEVICE, EYE_PART, STRAIGHT_TERMS, align, align_numbers, bends_from_numbers, bent, blur, difference
from .eye_masks import masks
from .screens import SCREEN_ASPECT
from .video import tint_filter

LIST = folders.TABLES / "blinks.json"
AROUND = 3                  # pictures kept before and after a blink
SHUT_PICTURES = 6           # his eyes are more than half shut for at least so many pictures; in slow blinks for 6 or 7
FPS = 25                    # of the generator's videos
GRAIN = 7                   # smaller changes of brightness are only the grain of the picture
FACE, BACK = "face", "back"     # names in the library: the idle's face, and the numbers of the bends
GREEN = slice(1, 2)         # of blue, green and red: the colour that stands for all when pictures are compared


class BlinkPlace(NamedTuple):
    """Where a blink is: the video's file name, and the pictures in which his eyes begin and end to be shut."""

    video: str
    first: int
    last: int


def changes(still: torch.Tensor) -> torch.Tensor:
    """Where pictures that lie on each other differ from the first one: 0 to 1, softly."""
    pictures = blur(still, 1.5)
    amount = ((pictures - pictures[:1]).abs().amax(0, keepdim=True) - GRAIN).clamp_min(0) / 5
    return blur(functional.max_pool2d(amount.clamp(0, 1), 9, 1, 4), 3).clamp(0, 1)


class Blink:
    """One blink: its pictures (pictures x blue, green, red), how each is bent back on the first, and what it changes.

    A quick blink is over in a moment, with his eyes shut for only 3 pictures; it looks like a flicker. Such a one keeps
    them shut a little longer, by showing the picture with the most shut eyes more than once.
    """

    def __init__(self, name: str, pictures: torch.Tensor, back: torch.Tensor) -> None:
        still = bent(pictures[:, GREEN], back, "bicubic")
        closed = ((blur(still, 1.5) - blur(still[:1], 1.5)).abs() * masks().eyes).sum((1, 2, 3))
        shut_for = int((closed > closed.max() / 2).sum())
        more = max(0, SHUT_PICTURES - shut_for)
        order = sorted([*range(len(pictures)), *[int(closed.argmax())] * more])
        self.name = name + (f" +{more}" if more else "")
        self.is_slow = more < 2
        self.pictures = pictures[order]
        self.back = back[order]
        self.still = still[order]
        self.where = changes(self.still)

    def __len__(self) -> int:
        return len(self.pictures)


def tint_table(table: Path) -> torch.Tensor:
    """What a tint table makes of every grey: 256 x (blue, green, red)."""
    ramp = np.repeat(np.arange(256, dtype=np.uint8), 3).tobytes()
    arguments = ["-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "256x1", "-i", "-"]
    arguments += ["-vf", f"format=gbrp,{tint_filter(table)}", "-f", "rawvideo", "-pix_fmt", "bgr24", "-"]
    colours = np.frombuffer(run_ffmpeg(arguments, ramp), np.uint8).reshape(256, 3)
    return torch.tensor(colours.copy(), device=DEVICE).float()


class Library(NamedTuple):
    """What learn() keeps."""

    idle_face: torch.Tensor     # the first picture of the idle, for which eye_masks.py was drawn; 1 x 1 x high x wide
    blinks: list[Blink]


def read_library(table: Path) -> Library:
    """The library, with his blinks in the colours of this tint table."""
    colours = tint_table(table)
    blinks = []
    with np.load(folders.blink_library()) as file:
        face = torch.tensor(file[FACE], device=DEVICE).float()[None, None]
        for name in file.files:
            if name == FACE or name.endswith(BACK):
                continue
            pictures = colours[torch.tensor(file[name], device=DEVICE).long()].permute(0, 3, 1, 2)
            numbers = torch.tensor(file[f"{name[:2]} {BACK}"], device=DEVICE)
            blinks.append(Blink(name, pictures, bends_from_numbers(numbers)))
    return Library(face, blinks)


def _read_part(video: Path, first: int, count: int, colours: str, crop: str = "") -> np.ndarray:
    """The green of the part around his eyes in these pictures of a video."""
    part = f"crop={EYE_PART.width}:{EYE_PART.height}:{EYE_PART.left}:{EYE_PART.top}"
    seek = ["-ss", f"{(first - 0.5) / FPS:.3f}"] if first else []
    arguments = [*seek, "-i", video, "-vf", crop + part, "-frames:v", str(count)]
    raw = run_ffmpeg([*arguments, "-f", "rawvideo", "-pix_fmt", colours, "-"])
    return np.frombuffer(raw, np.uint8).reshape(count, EYE_PART.height, EYE_PART.width, 3)[..., 1]


def read_places() -> list[BlinkPlace]:
    """The blinks that data/house/blinks.json names."""
    with open(LIST, encoding="utf-8") as file:
        return [BlinkPlace(**place) for place in json.load(file)]


def learn() -> None:
    """The step "learn-blinks": makes the library from the generated videos and the idle."""
    places = read_places()
    kept = {FACE: _read_part(folders.idle(), 0, 1, "bgr24")[0]}
    face = torch.tensor(kept[FACE].copy(), device=DEVICE).float()[None, None]
    whole_screen = f"crop={round(1080 * SCREEN_ASPECT)}:1080,"
    for number, (video, first, last) in enumerate(places):
        count = last - first + 1 + 2 * AROUND
        path = folders.videos() / "generated" / video
        pictures = _read_part(path, first - AROUND, count, "rgb24", whole_screen)
        grey = torch.tensor(pictures.copy(), device=DEVICE).float()[:, None]
        around = masks().moved(align(face, grey[:1], masks().face, terms=STRAIGHT_TERMS)).around
        numbers = align_numbers(grey, grey[:1], around)
        kept[f"{number:02d} {video} {first}"] = pictures
        kept[f"{number:02d} {BACK}"] = numbers.cpu().numpy()
        before = max(difference(grey, grey[:1], around))
        after = max(difference(bent(grey, bends_from_numbers(numbers)), grey[:1], around))
        print(f"{video} {first}: around his eyes {after:.1f} differs, before {before:.1f}")
    np.savez_compressed(folders.blink_library(), **kept)
    print(f"{len(places)} blinks in {folders.blink_library()}")
