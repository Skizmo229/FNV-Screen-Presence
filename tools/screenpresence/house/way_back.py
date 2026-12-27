# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""How far Mr. House has to move back into the idle after each speech: finds the clips whose end needs a look.

After a speech there is either the clip's own rest, which gives way to the idle after 6 seconds, or the idle at once.
Both ways the plugin moves him there, and the further he has to go, the more it shows. How far that is, the small
program tools/face_distance says, which uses the plugin's own code. The table has these columns:

    most    the furthest that anything moves, in pixels
    mean    how far the tenth of the picture goes that moves most
    other   how different his face is in the two pictures (0 to 255)
"""
from __future__ import annotations

import csv
import subprocess
from collections.abc import Sequence
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import NamedTuple

import numpy as np

from ..ffmpeg import run_ffmpeg
from . import folders
from .clip_names import IDLE, ORDER_FILE, rest_clip
from .video import BYTES_PER_PIXEL, probe

WIDTH, HEIGHT = 1728, 1080
REST_S = 6.0                                # how long the plugin plays a rest before the idle
FACE = (slice(150, 900, 3), slice(560, 1170, 3), 1)     # every third pixel of his face, in green
JOBS = 4
SHOWN = 16


class Ending(NamedTuple):
    """How a speech ends."""

    clip: str
    has_rest: bool


class Distance(NamedTuple):
    """How far he has to go back after it. The names are the columns of the table."""

    clip: str
    rest: int
    most: float
    mean: float
    other: float


def _read_frames(before: Sequence[str], clip: Path, after: Sequence[str]) -> np.ndarray:
    """Some pictures of a clip, with ffmpeg's options before and after its name."""
    output = ["-f", "rawvideo", "-pix_fmt", "bgra", "-s", f"{WIDTH}x{HEIGHT}", "-"]
    raw = run_ffmpeg([*before, "-i", clip, *after, *output])
    return np.frombuffer(raw, np.uint8).reshape(-1, HEIGHT, WIDTH, BYTES_PER_PIXEL)


def read_endings(clips: Path) -> list[Ending]:
    """The last clip of every speech in a folder, from _order.txt."""
    endings = []
    for line in (clips / ORDER_FILE).read_text(encoding="utf-8").splitlines():
        if line.split():
            last = line.split()[-1].split(":")[0]
            if (clips / f"{last}.mp4").exists():
                endings.append(Ending(last, rest_clip(clips, last).exists()))
    return endings


def _last_picture(clips: Path, ending: Ending) -> np.ndarray:
    """The picture from which he goes back to the idle."""
    if ending.has_rest:
        rest = rest_clip(clips, ending.clip)
        start_s = REST_S % probe(rest).seconds
        return _read_frames(["-ss", f"{start_s:.3f}"], rest, ["-frames:v", "1"])[-1]
    return _read_frames(["-sseof", "-0.25"], clips / f"{ending.clip}.mp4", [])[-1]


def _measure(clips: Path, idle: np.ndarray, endings: Sequence[Ending]) -> list[Distance]:
    """Asks face_distance.exe about some endings: it gets the idle's picture, then theirs, and answers one by one."""
    command = [str(folders.DISTANCE_PROGRAM), str(WIDTH), str(HEIGHT)]
    with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as program:
        program.stdin.write(idle.tobytes())
        distances = []
        for ending in endings:
            picture = _last_picture(clips, ending)
            program.stdin.write(picture.tobytes())
            program.stdin.flush()
            most, mean = program.stdout.readline().split()
            other = np.abs(picture[FACE].astype(int) - idle[FACE]).mean()
            distance = Distance(ending.clip, int(ending.has_rest), float(most), float(mean), round(float(other), 2))
            distances.append(distance)
        program.stdin.close()
    return distances


def _print_summary(distances: Sequence[Distance]) -> None:
    """For both kinds of endings: half of them, nine in ten, and the worst."""
    for title, rest in (("straight into the idle", 0), ("after his own rest", 1)):
        these = [distance for distance in distances if distance.rest == rest]
        if not these:
            continue
        columns = []
        for name in ("most", "mean", "other"):
            half, most, worst = np.percentile([getattr(distance, name) for distance in these], (50, 90, 100))
            columns.append(f"{name} {half:.1f} / {most:.1f} / {worst:.1f}")
        print(f"{title}: {len(these)} speeches; {', '.join(columns)} (half of them / 9 in 10 / the worst)")


def run(table: Path, clips: Path | None = None) -> None:
    """The step "way-back": writes the table, the worst first."""
    clips = clips or folders.clips()
    if not folders.DISTANCE_PROGRAM.exists():
        raise SystemExit(f"{folders.DISTANCE_PROGRAM} is missing: python tools/sp.py build")
    idle = _read_frames([], clips / IDLE, ["-frames:v", "1"])[0]
    endings = read_endings(clips)
    with ThreadPoolExecutor(JOBS) as pool:
        parts = pool.map(lambda part: _measure(clips, idle, part), [endings[first::JOBS] for first in range(JOBS)])
        distances = [distance for part in parts for distance in part]
    distances.sort(key=lambda distance: -distance.mean)
    with open(table, "w", encoding="utf-8", newline="") as file:
        writer = csv.writer(file)
        writer.writerow(Distance._fields)
        writer.writerows(distances)
    _print_summary(distances)
    for distance in distances[:SHOWN]:
        kind = "rest" if distance.rest else ""
        print(
            f"  {distance.clip:52} {kind:4} most {distance.most:5.0f}  "
            f"mean {distance.mean:5.1f}  other {distance.other:5.1f}"
        )
