# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""How much his head moves while he waits: finds the waits in which he looks frozen.

It follows his head from picture to picture: shift, turn and size of everything between his collar and his hair. For
each clip it says how far the top of his head and his face travel, how fast, and how long the longest stretch is in
which hardly anything moves. Blinks don't count. A wait is fine from about 5 pixels a second on, and with no still
stretch of more than 2 seconds.
"""
from __future__ import annotations

from collections.abc import Sequence
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import NamedTuple

import numpy as np
import torch
import torch.nn.functional as functional

from .sway import longest_still
from .video import read_grey

SCALE = 4                               # the pictures are looked at in a quarter of their size
WIDTH, HEIGHT = 1728 // SCALE, 1080 // SCALE
FPS = 25
HEAD = (slice(12, 210), slice(110, 320))    # rows and columns between his collar and his hair
EYES = (slice(104, 146), slice(150, 272))   # left out, because of the blinks
CROWN = (211, 20)                       # (x, y) of the top of his head
FACE = (210, 140)                       # (x, y) of the middle of his face
STEPS = 70
FASTEST_STEP = 0.25
SMOOTHNESS = 0.02                       # how much it costs to be somewhere else than in the picture before
SMOOTHING = 5                           # pictures over which the path is averaged
SHOWN_LETTERS = 22                      # of a clip's name
JOBS = 4


class Movement(NamedTuple):
    """How his head moves, in pixels of a picture of 1728 x 1080."""

    crown_reach: float
    face_reach: float
    speed: float                        # of the faster of the two, in a second
    still_s: float


def _blurred(pictures: np.ndarray, device: str) -> torch.Tensor:
    """The pictures on the device, a little blurred."""
    batch = torch.tensor(pictures[:, None].copy(), device=device).float()
    weights = torch.tensor([1.0, 4.0, 6.0, 4.0, 1.0], device=device) / 16
    padded = functional.pad(batch, (2, 2, 2, 2), mode="replicate")
    return functional.conv2d(functional.conv2d(padded, weights[None, None, None]), weights[None, None, :, None])


def follow(pictures: np.ndarray) -> np.ndarray:
    """Where the top of his head and his face are in every picture, compared with the first: pictures x 2 x (x, y).

    A shift, a turn and a size are worked out for each picture, so that it lies on the first one.
    """
    device = "cuda" if torch.cuda.is_available() else "cpu"
    blurred = _blurred(pictures, device)
    rows, columns = HEAD
    y, x = torch.meshgrid(
        torch.arange(rows.start, rows.stop, device=device).float(),
        torch.arange(columns.start, columns.stop, device=device).float(),
        indexing="ij",
    )
    middle_y, middle_x = (rows.start + rows.stop) / 2, (columns.start + columns.stop) / 2
    weights = torch.ones_like(x)
    eye_rows, eye_columns = EYES
    weights[
        eye_rows.start - rows.start:eye_rows.stop - rows.start,
        eye_columns.start - columns.start:eye_columns.stop - columns.start,
    ] = 0.0
    first = blurred[:1, :, rows, columns]
    # for each picture: shift across and down, turn, size
    place = torch.zeros(len(pictures), 4, device=device, requires_grad=True)
    optimizer = torch.optim.Adam([place], lr=FASTEST_STEP)
    for step in range(STEPS):
        optimizer.param_groups[0]["lr"] = FASTEST_STEP * (1 - step / STEPS) + 0.01
        turn, size = place[:, 2] / 100, 1 + place[:, 3] / 100
        cosine, sine = torch.cos(turn) * size, torch.sin(turn) * size
        across, down = (x - middle_x)[None], (y - middle_y)[None]
        seen_x = cosine[:, None, None] * across - sine[:, None, None] * down + middle_x + place[:, 0, None, None]
        seen_y = sine[:, None, None] * across + cosine[:, None, None] * down + middle_y + place[:, 1, None, None]
        grid = torch.stack([(seen_x + 0.5) * 2 / WIDTH - 1, (seen_y + 0.5) * 2 / HEIGHT - 1], -1)
        seen = functional.grid_sample(blurred, grid, align_corners=False, padding_mode="border")
        error = (seen - first).abs()[:, 0] * weights
        loss = error.mean((1, 2)).sum() + SMOOTHNESS * (place[1:] - place[:-1]).pow(2).sum()
        optimizer.zero_grad()
        loss.backward()
        optimizer.step()
    place = place.detach()
    turn, size = place[:, 2] / 100, 1 + place[:, 3] / 100
    points = []
    for point_x, point_y in (CROWN, FACE):
        across, down = point_x - middle_x, point_y - middle_y
        moved_x = size * (torch.cos(turn) * across - torch.sin(turn) * down) - across + place[:, 0]
        moved_y = size * (torch.sin(turn) * across + torch.cos(turn) * down) - down + place[:, 1]
        points.append(torch.stack([moved_x, moved_y], -1))
    return (torch.stack(points, 1) * SCALE).cpu().numpy()


def measure(pictures: np.ndarray) -> Movement:
    """How his head moves in these small grey pictures (WIDTH x HEIGHT, FPS a second)."""
    path = follow(pictures)
    average = np.ones(SMOOTHING) / SMOOTHING
    smooth = [
        np.convolve(np.pad(path[:, point, axis], SMOOTHING // 2, mode="edge"), average, "valid")
        for point in (0, 1)
        for axis in (0, 1)
    ]
    path = np.stack(smooth, -1).reshape(-1, 2, 2)
    crown, face = (float(np.linalg.norm(path[:, point].max(0) - path[:, point].min(0))) for point in (0, 1))
    speed = np.linalg.norm(np.diff(path, axis=0), axis=2).max(1) * FPS
    return Movement(crown, face, float(speed.mean()), longest_still(path) / FPS)


def run(clips: Sequence[Path]) -> None:
    """The step "stillness": measures these clips."""

    def read(clip: Path) -> np.ndarray:
        """Its pictures, small and grey."""
        return read_grey(clip, WIDTH, HEIGHT, before=f"fps={FPS},")

    with ThreadPoolExecutor(JOBS) as pool:
        for clip, pictures in zip(clips, pool.map(read, clips)):
            found = measure(pictures)
            print(
                f"{clip.stem[-SHOWN_LETTERS:]:24s} {len(pictures) / FPS:5.1f} s   "
                f"head {found.crown_reach:5.1f}  face {found.face_reach:5.1f} px   "
                f"{found.speed:5.1f} px/s   still for {found.still_s:.1f} s"
            )
