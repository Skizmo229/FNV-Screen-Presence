# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Finds hands in a generated video, so that they can be hidden, or the video made again.

In a good video only his head and neck move; his body is a still picture. So whatever changes outside the zone of his
head is a hand, or something else that doesn't belong there:

    HIDDEN    it stays clear of the zone: his still body is put over everything outside it, and the hand is gone
    REFUSED   it reaches his head or neck, where it can't be hidden: the piece has to be generated again

A hand can't get to his face without crossing the outside, so nothing slips through. A deep nod or a tilt of his head
can look like a hand, so look at a video that is refused.
"""
from __future__ import annotations

from collections.abc import Sequence
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import NamedTuple

import numpy as np
from PIL import Image
from scipy import ndimage

from . import folders
from .screens import Portrait
from .stretches import StillBody
from .video import read_grey

CLEAN, HIDDEN, REFUSED = "clean", "hidden", "refused"

WIDTH, HEIGHT = 480, 270    # hands are looked for at this size
COLLAR_SHIFT = 7            # his collar may move this many pixels of that size ...
LEVEL_CHANGE = 18           # ... and the brightness change by this much, of 255
MIN_PIXELS = 8              # good videos have 2 at most, those with hands hundreds to thousands
IN_ZONE = 20                # brightness in the picture of the zone from which on a pixel belongs to it
NEAR_ZONE = 3               # pixels: what is so close to the zone touches his head or neck
MARGIN_S = 0.4              # a line is refused also for a hand that is there so shortly before or after it
JOBS = 2

FULL_WIDTH, FULL_HEIGHT = 1920, 1080


class Found(NamedTuple):
    """For each picture of a video: whether there is a hand, and whether it reaches his head or neck."""

    seen: np.ndarray
    reaches: np.ndarray


def still_body(portrait: Portrait) -> StillBody:
    """The two pictures that belong to a portrait."""
    folder = folders.inputs() / portrait.body
    return StillBody(folder / "body_still.png", folder / "head_zone.png")


def _read_small(path: Path) -> np.ndarray:
    """A picture in grey, at the size at which hands are looked for."""
    return np.asarray(Image.open(path).convert("L").resize((WIDTH, HEIGHT), Image.BOX))


def find(video: Path, still: StillBody) -> Found:
    """Looks for hands in every picture of a video."""
    body = _read_small(still.body)
    zone = _read_small(still.head_zone) > IN_ZONE
    outside = ~zone
    edge = ndimage.binary_dilation(zone, iterations=NEAR_ZONE) & outside
    brightest = ndimage.maximum_filter(body, COLLAR_SHIFT).astype(int) + LEVEL_CHANGE
    darkest = ndimage.minimum_filter(body, COLLAR_SHIFT).astype(int) - LEVEL_CHANGE
    brightest = np.clip(brightest, 0, 255).astype(np.uint8)
    darkest = np.clip(darkest, 0, 255).astype(np.uint8)
    pictures = read_grey(video, WIDTH, HEIGHT)
    odd = ((pictures > brightest) | (pictures < darkest)) & outside
    return Found(odd.sum((1, 2)) > MIN_PIXELS, (odd & edge).sum((1, 2)) > MIN_PIXELS // 2)


def judge(found: Found, first: int, end: int, fps: float) -> str:
    """CLEAN, HIDDEN or REFUSED for the pictures first .. end-1."""
    margin = round(MARGIN_S * fps)
    part = slice(max(0, first - margin), end + margin)
    if found.reaches[part].any():
        return REFUSED
    return HIDDEN if found.seen[part].any() else CLEAN


# ---- making the two pictures ----

MOVES = 30                  # a brightness change from which on something moves, for good
HEAD_ROWS = 180             # rows above his shoulders: here he may lean as far to the other side as he did to one
LIT = 30                    # brightness of the portrait against the black at its sides
FACE_ROWS = slice(60, 150)


def _head_zone(videos: Sequence[np.ndarray]) -> np.ndarray:
    """Where his head and neck move in good videos (pictures x height x width), and a little more."""
    body = np.median([np.median(video[::25], 0) for video in videos], 0)
    changes = [np.maximum(video.max(0) - body, body - video.min(0)) for video in videos]
    moved = np.max(changes, 0) > MOVES
    moved = ndimage.binary_opening(moved, iterations=3)         # drops the thin lines where the collar shifts
    parts, count = ndimage.label(moved)
    largest = 1 + np.argmax(ndimage.sum(moved, parts, range(1, count + 1)))
    zone = ndimage.binary_fill_holes(parts == largest)
    zone = ndimage.binary_opening(zone, structure=np.ones((3, 3)), iterations=5)
    lit = np.where(body[FACE_ROWS].mean(0) > LIT)[0]
    mirrored = np.clip(lit[0] + lit[-1] - np.arange(WIDTH), 0, WIDTH - 1)
    zone[:HEAD_ROWS] |= zone[:, mirrored][:HEAD_ROWS]
    zone[:HEAD_ROWS - 5] = ndimage.binary_dilation(zone, iterations=5)[:HEAD_ROWS - 5]
    return ndimage.binary_dilation(zone, iterations=2)


def learn(videos: Sequence[Path], still: StillBody) -> None:
    """Makes the two pictures from good videos, in which his hands never show."""
    with ThreadPoolExecutor(JOBS) as pool:
        small = list(pool.map(lambda video: read_grey(video, WIDTH, HEIGHT), videos))
    zone = _head_zone(small).astype(np.float32)
    soft = ndimage.gaussian_filter(ndimage.zoom(zone, FULL_WIDTH // WIDTH, order=1), 6)
    still.head_zone.parent.mkdir(parents=True, exist_ok=True)
    Image.fromarray((np.clip(soft, 0, 1) * 255).astype(np.uint8)).save(still.head_zone)
    once_a_second = read_grey(videos[0], FULL_WIDTH, FULL_HEIGHT, before="fps=1,")
    Image.fromarray(np.median(once_a_second, 0).astype(np.uint8)).save(still.body)
    print(f"wrote {still.head_zone} and {still.body}")


# ---- the report ----

FPS = 25.0                  # of the generator's videos


def _passages(flags: np.ndarray) -> str:
    """The stretches in which this is true, in seconds."""
    changes = np.diff(np.concatenate([[0], flags.astype(int), [0]]))
    starts, ends = np.where(changes == 1)[0], np.where(changes == -1)[0]
    return ", ".join(f"{start / FPS:.1f}-{end / FPS:.1f}" for start, end in zip(starts, ends))


def run(videos: Sequence[Path], portrait: Portrait, make_pictures: bool) -> None:
    """The step "hands": says when hands are in these videos, or makes the two pictures from them."""
    still = still_body(portrait)
    if make_pictures:
        learn(videos, still)
        return
    for video in videos:
        found = find(video, still)
        if not found.seen.any():
            print(f"{video.name}: no hands")
        else:
            reaches = _passages(found.reaches) or "-"
            print(f"{video.name}: hands at {_passages(found.seen)} s; they reach his head or neck at {reaches} s")
