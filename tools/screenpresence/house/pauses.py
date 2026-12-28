# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""_pause.txt: at which moment of a clip he may rest before the next sentence of the same speech.

In the videos he pauses for a quarter of a second between two sentences, in the game for about a whole one. The plugin
fills that time by playing the end of the clip slower: he slows down until this moment, and then speeds up again, to be
at the end of the clip when the next voice starts. So it has to be a moment when he hardly moves and his eyes are open,
and it only works if the next clip goes on where this one ends. A clip for which that isn't so isn't in the list.
"""
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import NamedTuple

import numpy as np

from .clip_names import IDLE, ORDER_FILE, PAUSE_FILE
from .eyes import IDLE_PICTURES, openness, read_pictures, usual_face
from .screens import EyePlaces
from .video import Span, probe, read_grey

BEFORE_VOICE_ENDS_S = 0.3       # so much of the end of the voice is looked at as well
NEXT_PICTURES = 5               # and so many of the next clip
EARLIEST_S = -0.02              # he may rest so long after his last word, at the earliest,
LATEST_S = 0.10                 # and so long before the end of the clip, at the latest
EYES_CLOSER = 0.05              # his eyes are as open as they get around it, but for so much
LARGEST_STEP = 4.0              # from one clip to the next, compared with the steps from picture to picture around it
SMALLEST_CHANGE = 0.3           # of the grey values, on average: less is only the noise of the video
JOBS = 6


class Line(NamedTuple):
    """A line that is followed by another one of the same speech."""

    name: str
    voice_s: float
    next_name: str


def read_lines(clips: Path) -> list[Line]:
    """All of them in a folder of clips, as far as both clips are there."""
    lines = []
    for row in (clips / ORDER_FILE).read_text(encoding="utf-8").splitlines():
        speech = [word.rsplit(":", 1) for word in row.split()]
        for (name, voice_s), (next_name, _) in zip(speech, speech[1:]):
            if (clips / f"{name}.mp4").exists() and (clips / f"{next_name}.mp4").exists():
                lines.append(Line(name, float(voice_s), next_name))
    return lines


def quiet_moment(
    changes: np.ndarray, open_eyes: np.ndarray, first_of_next: int, seconds: np.ndarray, line: Line
) -> float | None:
    """When he may rest, in seconds of the clip.

    changes: how much changes from each picture to the next; the pictures of both clips one after the other, the next
    clip from first_of_next on. seconds: when each picture of the first clip is shown.
    """
    around = np.r_[changes[max(0, first_of_next - 5):first_of_next - 1], changes[first_of_next:first_of_next + 3]]
    if changes[first_of_next - 1] > LARGEST_STEP * max(float(np.median(around)), SMALLEST_CHANGE):
        return None
    length = seconds[-1] + (seconds[1] - seconds[0])
    allowed = (seconds >= line.voice_s + EARLIEST_S) & (seconds <= length - LATEST_S)
    allowed &= open_eyes[:first_of_next] >= open_eyes.max() - EYES_CLOSER
    if not allowed.any():
        return None
    # A picture is quiet if neither it nor the next one brings much that is new.
    before = np.r_[changes[0], changes[:first_of_next - 1]]
    movement = before + changes[:first_of_next]
    return float(seconds[np.where(allowed, movement, np.inf).argmin()])


def find_moment(clips: Path, line: Line, usual: np.ndarray, eyes: EyePlaces) -> float | None:
    """The same for a line of a folder."""
    clip = clips / f"{line.name}.mp4"
    info = probe(clip)
    end = read_grey(clip, eyes.width, eyes.height, span=Span(max(0.0, line.voice_s - BEFORE_VOICE_ENDS_S)))
    following = read_grey(clips / f"{line.next_name}.mp4", eyes.width, eyes.height, count=NEXT_PICTURES)
    pictures = np.concatenate([end, following]).astype(np.float32)
    changes = np.abs(np.diff(pictures, axis=0)).mean((1, 2))
    open_eyes = np.array([openness(picture, usual, eyes) for picture in pictures])
    count = round(info.seconds * info.fps)
    return quiet_moment(changes, open_eyes, len(end), np.arange(count - len(end), count) / info.fps, line)


def run(clips: Path, eyes: EyePlaces) -> None:
    """The step "pauses": writes _pause.txt into a folder of clips."""
    usual = usual_face(read_pictures(clips / IDLE, IDLE_PICTURES, eyes))
    lines = read_lines(clips)
    with ThreadPoolExecutor(JOBS) as pool:
        moments = list(pool.map(lambda line: find_moment(clips, line, usual, eyes), lines))
    found = sorted((line.name, moment) for line, moment in zip(lines, moments) if moment is not None)
    with open(clips / PAUSE_FILE, "w", encoding="utf-8", newline="\n") as file:
        file.writelines(f"{name} {moment * 1000:.0f}\n" for name, moment in found)
    print(f"{PAUSE_FILE}: he may rest after {len(found)} of {len(lines)} lines that are followed by another one")
