# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The recordings of the shots, <shot>_<number>.mkv, and what was found out about each of them, in a .json beside it."""
from __future__ import annotations

import json
import re
from collections.abc import Mapping, Sequence
from dataclasses import dataclass, replace
from pathlib import Path

from .shots import SHOTS, Shot
from .voices import name_of


@dataclass(frozen=True)
class HeardVoice:
    """Where a voice is in a recording."""

    voice: str
    at_s: float
    seconds: float
    sure: float                     # see voices.IS_THERE

    @property
    def end_s(self) -> float:
        """When its last sound is over."""
        return self.at_s + self.seconds


@dataclass(frozen=True)
class Take:
    """A recording and how good it is."""

    file: Path
    shot: str
    good: bool                      # all voices are there and the picture is smooth, or it is the best there is
    repeated: float                 # which share of the pictures comes twice: the game was too slow
    longest_hang: int               # how many pictures long the picture stood still at most
    voices: tuple[HeardVoice, ...]
    cameras: tuple[tuple[float, ...], ...]      # the first and the last view
    seconds: float
    log: tuple[str, ...]            # what the plugin wrote meanwhile

    @property
    def sheet(self) -> Path:
        """The file with a few of its pictures."""
        return self.file.with_suffix(".jpg")

    def write(self) -> None:
        """Writes the .json."""
        voices = [
            {"voice": heard.voice, "at": heard.at_s, "seconds": heard.seconds, "sure": heard.sure}
            for heard in self.voices
        ]
        values = {
            "shot": self.shot, "good": self.good, "repeated": self.repeated, "hang": self.longest_hang,
            "voices": voices, "cam": self.cameras, "seconds": self.seconds, "log": self.log,
        }
        self.file.with_suffix(".json").write_text(json.dumps(values, indent=1), encoding="utf-8", newline="\n")

    def accepted(self) -> Take:
        """The same take, counted as good although it isn't quite."""
        return replace(self, good=True)


def read_take(notes: Path) -> Take:
    """Reads the .json of a take."""
    values = json.loads(notes.read_text(encoding="utf-8"))
    voices = tuple(
        HeardVoice(heard["voice"], heard["at"], heard["seconds"], heard["sure"]) for heard in values["voices"]
    )
    return Take(
        notes.with_suffix(".mkv"), values["shot"], values["good"], values.get("repeated", 0.0), values.get("hang", 1),
        voices, tuple(map(tuple, values.get("cam", ()))), values.get("seconds", 0.0), tuple(values.get("log", ())),
    )


def _numbered(folder: Path, shot: str, ending: str) -> dict[int, Path]:
    """The files of a shot's takes by their numbers."""
    found = {}
    for file in folder.iterdir() if folder.is_dir() else ():
        match = re.fullmatch(rf"{re.escape(shot)}_(\d+)\.{ending}", file.name)
        if match:
            found[int(match.group(1))] = file
    return found


def next_number(folder: Path, shot: str) -> int:
    """The number for the next take of a shot."""
    return 1 + max(_numbered(folder, shot, "mkv"), default=0)


def take_file(folder: Path, shot: str, number: int) -> Path:
    """The recording of a take."""
    return folder / f"{shot}_{number:02d}.mkv"


def _chosen_take(folder: Path, shot: Shot, number: int | None) -> Take:
    """The newest good take of a shot, or the one with this number."""
    lines = [name_of(line.voice) for line in shot.lines]
    candidates = {}
    for found, notes in _numbered(folder, shot.name, "json").items():
        take = read_take(notes)
        if [heard.voice for heard in take.voices] != lines:
            continue                # of a time when somebody said something else in this shot
        if found == number or (number is None and take.good):
            candidates[found] = take
    if not candidates:
        raise SystemExit(f"no good take of {shot.name} in {folder}")
    return candidates[max(candidates)]


def choose_takes(folder: Path, numbers: Mapping[str, int], shots: Sequence[Shot] = SHOTS) -> list[tuple[Shot, Take]]:
    """A take for every shot. numbers: {shot: the number of the take} where it isn't to be the newest good one."""
    return [(shot, _chosen_take(folder, shot, numbers.get(shot.name))) for shot in shots]
