# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""A stretch of a video, counted in pictures: what a clip, a rest or the idle is made of.

If his hands are in it, his still body can be put over everything but his head and neck (hands.py finds them).
"""
from __future__ import annotations

from dataclasses import dataclass, replace
from pathlib import Path
from typing import NamedTuple

import numpy as np

from ..ffmpeg import run_ffmpeg
from .video import CLIP_VIDEO, TO_YUV, check_length


@dataclass(frozen=True)
class StillBody:
    """Two pictures of 1920 x 1080: his body when it is still, and white where his head and neck may move."""

    body: Path
    head_zone: Path

    def exists(self) -> bool:
        """Whether both have been made (hands.py makes them from good videos)."""
        return self.body.exists() and self.head_zone.exists()


class _Input(NamedTuple):
    """ffmpeg's options for the inputs, and the graph of filters whose output is called [v]."""

    options: list[str | Path]
    graph: str


@dataclass(frozen=True)
class Stretch:
    """`count` pictures of a video from number `first` on; with `cover`, that body hides his hands."""

    video: Path
    first: int
    count: int
    fps: float
    cover: StillBody | None = None

    def part(self, first: int, count: int) -> Stretch:
        """A part of it, counted from its own start."""
        return replace(self, first=self.first + first, count=count)

    def _input(self, filters: str) -> _Input:
        """How ffmpeg reads these pictures and puts them through the filters.

        Seeking before the input is fast, and still exact when the video is encoded again; half a picture early, so
        that rounding can't skip the first one. The last filter gives every picture a duration: without one, the last
        picture is marked "discard" and never shown.
        """
        start_s = max(0.0, (self.first - 0.5) / self.fps)
        options = ["-ss", f"{start_s:.5f}", "-t", f"{(self.count + 2) / self.fps:.5f}", "-i", self.video]
        graph = f"[0:v]setpts=PTS-STARTPTS,trim=end_frame={self.count}"
        if self.cover:
            options += ["-i", self.cover.body, "-i", self.cover.head_zone]
            graph += (
                ",format=gbrp[video];[1:v]format=gbrp[body];[2:v]format=gbrp[zone];[body][video][zone]maskedmerge"
            )
        return _Input(options, f"{graph},{filters},setpts=N/({self.fps}*TB),fps={self.fps}[v]")

    def raw_command(self, filters: str, pixel_format: str) -> list[str | Path]:
        """ffmpeg's arguments to write its pictures to the output, without a header."""
        options, graph = self._input(filters)
        output = ["-map", "[v]", "-frames:v", str(self.count), "-f", "rawvideo", "-pix_fmt", pixel_format, "-"]
        return [*options, "-filter_complex", graph, *output]

    def read(self, filters: str) -> bytes:
        """Its pictures after the filters, as raw BGRX."""
        return run_ffmpeg(self.raw_command(filters, "bgr0"))

    def read_grey(self, filters: str, width: int, height: int) -> np.ndarray:
        """Its pictures after the filters, small and grey, to compare poses: pictures x height x width."""
        raw = run_ffmpeg(self.raw_command(f"{filters},scale={width}:{height}:flags=area", "gray"))
        return np.frombuffer(raw, np.uint8).reshape(self.count, height, width).astype(np.float32)

    def encode(self, path: Path, filters: str, sound: list[str]) -> None:
        """Writes it as a clip; sound: ffmpeg's options for it."""
        options, graph = self._input(f"{filters},{TO_YUV}")
        output = ["-map", "[v]", *sound, "-frames:v", str(self.count), *CLIP_VIDEO, path]
        run_ffmpeg([*options, "-filter_complex", graph, *output])
        check_length(path, self.count)
