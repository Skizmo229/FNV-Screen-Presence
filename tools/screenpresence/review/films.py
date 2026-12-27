# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Films the lines of a drawn face: its part of the robot's screen, with the voice of the game.

A line is filmed only when something about it has changed: how it is acted, a drawing, the program that draws, or the
settings here. films.json in the folder of the films remembers what each one was made from. Its version changes only
with its pictures, so a program that was built anew and draws the same leaves everything as it is.
"""
from __future__ import annotations

import hashlib
import json
import os
from collections.abc import Mapping, Sequence
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path
from typing import NamedTuple

from ..faces.acting.lines import Line
from ..faces.drawing.game_picture import SCREEN_GAIN
from ..ffmpeg import run_ffmpeg
from ..json_files import read_json, write_json
from . import live_drawing
from .face_file_lines import FaceFile
from .face_review import Part
from .workspace_files import FILMS

LEAD_S = 0.48                   # what is seen before the voice: a multiple of a drawing's time, so that none is cut
TAIL_S = 1.2                    # and after it
PAIR_TAIL_S = 0.7               # the same when two versions are compared
SIZE = 600                      # of a film, in pixels
PAIR_SIZE = 500                 # of each half of a film with two versions
AT_ONCE = 4
PAIRS_AT_ONCE = 3               # each is drawn twice
VERSION_LENGTH = 8
INDEX = "films.json"

AS_BRIGHT_AS_THE_SCREEN = "lutrgb=" + ":".join(f"{colour}=min(val*{SCREEN_GAIN}\\,255)" for colour in "rgb")
TO_YUV = "out_color_matrix=bt709,format=yuv420p"
VIDEO = ("-colorspace", "bt709", "-c:v", "libx264", "-threads", "2", "-preset", "slow", "-tune", "animation")
VOICE = ("-c:a", "aac", "-ac", "1", "-b:a", "72k")
FOR_THE_WEB = ("-movflags", "+faststart")       # so that it can start before all of it is there


class Film(NamedTuple):
    """A film that is ready."""

    path: Path
    version: str
    seconds: float


@dataclass(frozen=True)
class Shot:
    """A line to be filmed, from one face file, or from two for a film with both versions side by side."""

    label: str                  # how its files are called
    line: Line
    part: Part                  # of the drawing
    versions: tuple[FaceFile, ...]

    @property
    def seconds(self) -> float:
        """How long the film will be."""
        return LEAD_S + self.line.seconds + (PAIR_TAIL_S if len(self.versions) > 1 else TAIL_S)

    def stamp(self, program: str) -> str:
        """Changes with everything that the film is made from."""
        settings = [self.part, LEAD_S, self.seconds, SIZE, PAIR_SIZE, AS_BRIGHT_AS_THE_SCREEN, *VIDEO, *VOICE]
        parts = [version.drawings_digest + version.steps(self.line.name).hex() for version in self.versions]
        return hashlib.md5(json.dumps([program, *parts, *settings]).encode()).hexdigest()


def _cut_out(part: Part, size: int) -> str:
    """The filters that show a part of the drawing, as bright as the robot's screen, in this size."""
    crop = f"crop={part.size}:{part.size}:{part.left}:{part.top}"
    return f"{crop},{AS_BRIGHT_AS_THE_SCREEN},scale={size}:{size}:flags=area"


def _voice_filter(source: int, seconds: float) -> str:
    """The filter that puts the voice of this input at its place in the film."""
    return f"[{source}:a]adelay={round(LEAD_S * 1000)}:all=1,apad=whole_dur={seconds:.2f}[a]"


def _draw_silent(shot: Shot, target: Path) -> None:
    """The pictures of a film with one version."""
    output = ["-vf", f"{_cut_out(shot.part, SIZE)}:{TO_YUV}", *VIDEO, "-crf", "27", "-g", "25", "-f", "mp4", target]
    live_drawing.draw_line(shot.versions[0].path, shot.line.name, LEAD_S, shot.seconds, output)


def _draw_silent_pair(shot: Shot, target: Path) -> None:
    """The pictures of a film with two versions. They are in one film so that they always run together."""
    halves = [target.with_suffix(f".{side}.mkv") for side in ("left", "right")]
    for version, half in zip(shot.versions, halves, strict=True):
        output = ["-vf", _cut_out(shot.part, PAIR_SIZE), "-c:v", "ffv1", "-threads", "2", half]
        live_drawing.draw_line(version.path, shot.line.name, LEAD_S, shot.seconds, output)
    joined = ["-filter_complex", f"[0:v][1:v]hstack,scale={TO_YUV}", *VIDEO, "-crf", "29", "-g", "25"]
    run_ffmpeg(["-i", halves[0], "-i", halves[1], *joined, target])
    for half in halves:
        half.unlink()


def _version_of(video: Path) -> str:
    """A name for the pictures of a film."""
    digest = run_ffmpeg(["-i", video, "-c", "copy", "-f", "md5", "-"]).decode().strip()
    return digest.removeprefix("MD5=")[:VERSION_LENGTH]


def _film(shot: Shot, folder: Path) -> Film:
    """Makes one film, <label>.<version>.mp4, and removes the one before."""
    silent, voice = folder / f"{shot.label}.silent.mp4", folder / f"{shot.label}.ogg"
    if len(shot.versions) > 1:
        _draw_silent_pair(shot, silent)
    else:
        _draw_silent(shot, silent)
    version = _version_of(silent)
    voice.write_bytes(shot.line.ogg)
    film = folder / f"{shot.label}.{version}.mp4"
    unfinished = folder / f"{shot.label}.unfinished.mp4"
    run_ffmpeg([
        "-i", silent, "-i", voice, "-filter_complex", _voice_filter(1, shot.seconds), "-map", "0:v", "-map", "[a]",
        "-c:v", "copy", *VOICE, "-t", f"{shot.seconds:.2f}", *FOR_THE_WEB, unfinished,
    ])
    os.replace(unfinished, film)
    for old in (silent, voice, *(path for path in folder.glob(f"{shot.label}.*.mp4") if path not in (film, silent))):
        old.unlink()
    return Film(film, version, round(shot.seconds, 2))


class FilmShelf:
    """The films of a face, and what they were made from."""

    def __init__(self, who: str) -> None:
        self._folder = FILMS / who
        self._folder.mkdir(parents=True, exist_ok=True)
        self._index = read_json(self._folder / INDEX)       # {label: [stamp, version]}

    def _find(self, shot: Shot, stamp: str = "") -> Film | None:
        """The film there is of this line; with a stamp only if it was made from that."""
        known = self._index.get(shot.label)
        if not known or stamp and known[0] != stamp:
            return None
        path = self._folder / f"{shot.label}.{known[1]}.mp4"
        return Film(path, known[1], round(shot.seconds, 2)) if path.exists() else None

    def film(self, shots: Sequence[Shot]) -> dict[str, Film]:
        """The films of these lines, by label. Only what has changed is filmed."""
        program = live_drawing.program_digest()
        stamps = {shot.label: shot.stamp(program) for shot in shots}
        films = {shot.label: self._find(shot, stamps[shot.label]) for shot in shots}
        missing = [shot for shot in shots if films[shot.label] is None]
        with_pairs = any(len(shot.versions) > 1 for shot in missing)
        with ThreadPoolExecutor(PAIRS_AT_ONCE if with_pairs else AT_ONCE) as pool:
            for shot, film in zip(missing, pool.map(lambda shot: _film(shot, self._folder), missing)):
                films[shot.label] = film
                self._index[shot.label] = [stamps[shot.label], film.version]
                write_json(self._folder / INDEX, self._index)
        print(f"{len(missing)} films made, {len(shots) - len(missing)} were there")
        return films

    def on_the_shelf(self, shots: Sequence[Shot]) -> Mapping[str, Film]:
        """The films that there are of these lines, even if something has changed since."""
        found = {shot.label: self._find(shot) for shot in shots}
        return {label: film for label, film in found.items() if film}
