# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The takes of Mr. House's lines. A take is the generated video that a line was cut from.

A line can be in several videos; the newest counts, as when they are cut (house/cutting.py). A wait can be made again
from the same video, after a note on it. Then the line's number in waits.json is raised by hand, and with it the take
gets another name, so that the page asks for a new verdict.
"""
from __future__ import annotations

import hashlib
from pathlib import Path
from typing import NamedTuple

from ..house import folders
from ..house.screens import Screen
from ..house.tables import read_cut_list
from ..house.video import VIDEO_SUFFIXES

READ_BYTES = 1 << 20        # the beginning of a video and its size are enough to know it again
MARK_LENGTH = 8


class SourceVideo(NamedTuple):
    """The video that a line was cut from."""

    piece: str              # the whole name of the piece, as in "h01_096-117"
    mark: str               # a name for this very video

    @property
    def short_piece(self) -> str:
        """The first part of the piece's name, as the tables in data/house have it."""
        return self.piece.split("_")[0]


def _mark(video: Path) -> str:
    """A name for the content of a video."""
    with open(video, "rb") as file:
        beginning = file.read(READ_BYTES)
    return hashlib.md5(beginning + str(video.stat().st_size).encode()).hexdigest()[:MARK_LENGTH]


def source_videos(screen: Screen) -> dict[str, SourceVideo]:
    """{name of a line's clip: the video it comes from} for all screens that have their videos in the same folder."""
    lines_of_piece: dict[str, list[str]] = {}
    for path in screen.cut_lists():
        for line in read_cut_list(path):
            lines_of_piece.setdefault(line.piece, []).append(line.clip_name)
    videos = [path for path in (folders.videos() / screen.generated).iterdir() if path.suffix in VIDEO_SUFFIXES]
    sources = {}
    for video in sorted(videos, key=lambda path: path.stat().st_mtime):
        piece = next((piece for piece in lines_of_piece if video.name.startswith(piece)), None)
        if piece:
            sources.update(dict.fromkeys(lines_of_piece[piece], SourceVideo(piece, _mark(video))))
    return sources


def take_name(mark: str, wait_number: int | None) -> str:
    """The name of a take. wait_number: the line's number in waits.json, if it has one."""
    return mark if wait_number is None else f"{mark}-wait{wait_number}"
