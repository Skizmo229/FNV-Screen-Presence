# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""How open his eyes are in a picture, and _late.txt: the clips that begin with his eyes shut or half shut.

The generator often lets him blink just as he starts to talk. The plugin normally takes a line's first pose before its
voice starts and holds it, up to a second, which would keep his eyes shut for that long. The clips in _late.txt it takes
only when the voice starts, so that it is just a blink.

His eyes are compared with his open eyes in the idle, wherever his head is.
"""
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

from . import folders
from .clip_names import IDLE, is_line_clip
from .screens import HOUSE, EyePlaces
from .video import read_grey

LATE_FILE = "_late.txt"
OPEN = 0.82                 # likeness to open eyes: shut 0.55 to 0.7, half shut 0.75 to 0.8, open from 0.86 on
REACH_Y, REACH_X = 22, 26   # so far from their usual place his eyes are looked for, in pixels of the small copy
IDLE_PICTURES = 1000        # so much of the idle is read to see his open eyes
JOBS = 4


def read_pictures(video: Path, count: int, eyes: EyePlaces) -> np.ndarray:
    """The first pictures of a video at the size in which the places of the eyes are given."""
    return read_grey(video, eyes.width, eyes.height, count=count).astype(np.float32)


def usual_face(idle_pictures: np.ndarray) -> np.ndarray:
    """His face with open eyes: he blinks for so short a time that the median of a film doesn't show it."""
    return np.median(idle_pictures[::5], axis=0)


def openness(picture: np.ndarray, usual: np.ndarray, eyes: EyePlaces) -> float:
    """How much his eyes look like his usual, open ones: 1 = the same. The mean of the best match of each eye."""
    total = 0
    for top, left in eyes.corners:
        eye = usual[top:top + eyes.eye_height, left:left + eyes.eye_width]
        eye = eye - eye.mean()
        area = picture[
            top - REACH_Y:top + REACH_Y + eyes.eye_height,
            left - REACH_X:left + REACH_X + eyes.eye_width,
        ]
        spots = np.lib.stride_tricks.sliding_window_view(area, (eyes.eye_height, eyes.eye_width))
        spots = spots - spots.mean((2, 3), keepdims=True)
        strength = np.sqrt((spots ** 2).sum((2, 3)) * (eye ** 2).sum() + 1e-6)
        total += ((spots * eye).sum((2, 3)) / strength).max()
    return total / len(eyes.corners)


def _find_idle(clips: Path, eyes: EyePlaces) -> Path | None:
    """The idle to compare with: the folder's own, or for the big screen's picture the one in the workspace."""
    if (clips / IDLE).exists():
        return clips / IDLE
    if eyes is HOUSE.eyes and folders.idle().exists():
        return folders.idle()
    return None


def find_late(clips: Path, idle: Path, eyes: EyePlaces) -> list[str]:
    """The lines in a folder of clips that begin with his eyes shut."""
    usual = usual_face(read_pictures(idle, IDLE_PICTURES, eyes))
    lines = [path for path in sorted(clips.glob("*.mp4")) if is_line_clip(path)]

    def begins_shut(path: Path) -> bool:
        """Whether its first picture shows shut eyes."""
        return openness(read_pictures(path, 1, eyes)[0], usual, eyes) < OPEN

    with ThreadPoolExecutor(JOBS) as pool:
        return [path.stem for path, is_late in zip(lines, pool.map(begins_shut, lines)) if is_late]


def write_late(clips: Path, eyes: EyePlaces) -> None:
    """The step "late": writes _late.txt into a folder of clips."""
    idle = _find_idle(clips, eyes)
    if idle is None:
        print(f"there is no {IDLE} yet, so {LATE_FILE} is not written")
        return
    late = find_late(clips, idle, eyes)
    with open(clips / LATE_FILE, "w", encoding="utf-8", newline="\n") as file:
        file.writelines(line + "\n" for line in late)
    print(f"{LATE_FILE}: {len(late)} lines start with his eyes shut")
