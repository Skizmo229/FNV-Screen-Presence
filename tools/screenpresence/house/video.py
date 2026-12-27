# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Videos read, written and measured with ffmpeg, as raw pictures.

Colours are always said outright (BT.709, limited range): ffmpeg's own choice depends on where a picture came from, and
then a loop is a little darker than the clip it follows.
"""
from __future__ import annotations

import json
import re
import subprocess
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path
from typing import NamedTuple

import numpy as np

from ..ffmpeg import run_ffmpeg

VIDEO_SUFFIXES = (".mp4", ".mov", ".webm", ".mkv")
BYTES_PER_PIXEL = 4                             # raw pictures are BGRX, as the plugin's own
_COLOURS = ("-color_range", "tv", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709")
TO_YUV = "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p"
FROM_YUV = "scale=flags=bicubic+accurate_rnd+full_chroma_int"     # as exact as possible, for clips written once more


def x264(preset: str, quality: int, *more: str) -> list[str]:
    """ffmpeg's options for a H.264 video. A smaller number is a better quality."""
    return ["-c:v", "libx264", "-preset", preset, "-crf", str(quality), *more, "-pix_fmt", "yuv420p", *_COLOURS]


CLIP_VIDEO = x264("faster", 16)
# The idle plays all the time while the player is in his room, so it is made light to decode.
IDLE_VIDEO = x264("slow", 18, "-tune", "fastdecode")


class Size(NamedTuple):
    """The size of a picture."""

    width: int
    height: int


class VideoInfo(NamedTuple):
    """What a video is like."""

    width: int
    height: int
    seconds: float
    fps: float


def _ask_ffprobe(path: Path, *arguments: str) -> str:
    """What ffprobe says about the pictures of a video."""
    command = ["ffprobe", "-v", "error", "-select_streams", "v:0", *arguments, str(path)]
    return subprocess.run(command, check=True, capture_output=True, text=True).stdout


def probe(path: Path) -> VideoInfo:
    """Measures a video."""
    entries = "stream=width,height,r_frame_rate:format=duration"
    found = json.loads(_ask_ffprobe(path, "-show_entries", entries, "-of", "json"))
    stream = found["streams"][0]
    numerator, denominator = stream["r_frame_rate"].split("/")
    fps = float(numerator) / float(denominator)
    return VideoInfo(stream["width"], stream["height"], float(found["format"]["duration"]), fps)


def shown_pictures(path: Path) -> int:
    """How many pictures of a video will really be shown: those that are marked "discard" won't."""
    flags = _ask_ffprobe(path, "-show_entries", "packet=flags", "-of", "csv=p=0").split()
    return sum("D" not in flag for flag in flags)


def seconds_of_pictures(path: Path) -> float:
    """How long the pictures of a video last; its sound may be longer."""
    return float(_ask_ffprobe(path, "-show_entries", "stream=duration", "-of", "csv=p=0"))


def check_length(path: Path, expected: int) -> None:
    """Stops when a video that was just written doesn't have as many pictures as it should."""
    written = shown_pictures(path)
    if written != expected:
        raise SystemExit(f"{path}: {written} pictures written, expected {expected}")


def filter_path(path: Path) -> str:
    """A path as an argument of an ffmpeg filter, where a colon separates arguments."""
    return "'" + str(path.absolute()).replace("\\", "/").replace(":", "\\:") + "'"


def tint_filter(table: Path) -> str:
    """The filter that gives grey pictures their colour."""
    return f"lut3d={filter_path(table)}"


def size_after(filters: str) -> Size:
    """The size that a picture of 1920 x 1080 has after these filters."""
    command = ["ffmpeg", "-v", "error", "-f", "lavfi", "-i", "color=s=1920x1080:r=1", "-frames:v", "1"]
    command += ["-vf", filters + ",showinfo", "-f", "null", "-", "-loglevel", "info"]
    log = subprocess.run(command, check=True, capture_output=True, text=True).stderr
    width, height = re.findall(r" s:(\d+)x(\d+) ", log)[-1]
    return Size(int(width), int(height))


@dataclass(frozen=True)
class Span:
    """A part of a video in seconds; None = to its end."""

    start_s: float = 0.0
    seconds: float | None = None

    def options(self) -> list[str]:
        """ffmpeg's options for it, before the input."""
        options = ["-ss", f"{self.start_s:.3f}"] if self.start_s else []
        return options + (["-t", f"{self.seconds:.3f}"] if self.seconds else [])


def read_grey(
    path: Path, width: int, height: int, *, count: int | None = None, span: Span = Span(), before: str = ""
) -> np.ndarray:
    """Pictures of a video as grey ones of this size: pictures x height x width.

    count: at most so many. before: filters that come before the change of size, for example "fps=1,".
    """
    options = [*span.options(), "-i", path, "-vf", f"{before}scale={width}:{height}:flags=area"]
    if count is not None:
        options += ["-frames:v", str(count)]
    raw = run_ffmpeg([*options, "-f", "rawvideo", "-pix_fmt", "gray", "-"])
    return np.frombuffer(raw, np.uint8).reshape(-1, height, width)


class PictureWriter:
    """Writes raw BGRX pictures to a video, one after the other. Leaving its block checks that all have arrived."""

    def __init__(self, path: Path, width: int, height: int, fps: float, options: Sequence[str]) -> None:
        self._path = path
        self._size = width * height * BYTES_PER_PIXEL
        self._bytes = 0
        command = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "bgr0"]
        command += ["-s", f"{width}x{height}", "-r", str(fps), "-i", "-", "-vf", TO_YUV, *options, str(path)]
        self._process = subprocess.Popen(command, stdin=subprocess.PIPE)

    @property
    def count(self) -> int:
        """How many pictures have been written."""
        return self._bytes // self._size

    def write(self, pictures: bytes) -> None:
        """Adds one or more pictures."""
        self._process.stdin.write(pictures)
        self._bytes += len(pictures)

    def __enter__(self) -> PictureWriter:
        return self

    def __exit__(self, error: type[BaseException] | None, *_: object) -> None:
        self._process.stdin.close()
        failed = self._process.wait()
        if error:
            return
        if failed:
            raise SystemExit(f"{self._path}: ffmpeg failed")
        check_length(self._path, self.count)
