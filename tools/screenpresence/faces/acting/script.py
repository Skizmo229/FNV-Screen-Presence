# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What is known about a face's lines besides the recordings.

In the repository, data/faces/<name>:

    moods.txt               how the face feels, from which word on, and its gestures; written by hand
    better_lips.json        single mouths that replace those the sounds give; made by screenpresence.lips
    no_blinks.json          blinks of the game that are left out; written by hand

In the workspace, faces/<name>, because the game's dialogue can be read from them (docs/WORKSPACE.md):

    words.json              when the speech recognition heard which word; made by screenpresence.lips
    sounds.json             when which sound is spoken; made by screenpresence.lips
    sounds_by_hand.json     the same for lines that were put right by hand; they come before those of sounds.json

A line of moods.txt is "<line>: <mood>; <mood or gesture> @<word>; ...". How the places are written:

    @word       at the next such word, or the next one that begins like this
    @one @two   at the first "two" after "one"
    @~word      in the silence before that word, where something dawns on him
    @1.5s       at that moment, for sounds that the script doesn't have
    @=1.5s      at that moment, and a new section starts there
    (nothing)   a mood after another one: as soon as that has been seen. A gesture: at the start

"approved" in front of the moods: the line was judged good before the rule existed that a face waits for the voice to be
heard. It keeps its timing.

What has proved right when moods are written:

- A mood holds until the next phrase starts, and a short line or a shout keeps one mood from start to end.
- No sudden dark mood (stern, angry) in the middle of a friendly sentence: it looks like a mistake.
- No friendly turn at the end of a worried, sorry or angry line. It takes back what was said.
- "thinking" lasts for the whole "hmm", and a guess after it ends suspicious rather than friendly.
- "laugh" wherever somebody can be heard laughing, and nowhere else.
"""
from __future__ import annotations

import functools
import re
from collections.abc import Sequence
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, NamedTuple

from ... import config
from ...json_files import read_json
from .character import Character
from .vocabulary import GESTURES

APPROVED = "approved"
MOMENT = re.compile(r"@(=?)([\d.]+)s")
SPOKEN_NUMBERS = {
    "0": "zero", "1": "one", "2": "two", "3": "three", "4": "four", "5": "five", "6": "six", "7": "seven",
    "8": "eight", "9": "nine", "10": "ten", "11": "eleven", "12": "twelve", "13": "thirteen", "14": "fourteen",
    "15": "fifteen", "16": "sixteen", "17": "seventeen", "18": "eighteen", "19": "nineteen", "20": "twenty",
    "30": "thirty", "40": "forty", "50": "fifty",
}  # the script writes digits, the speech recognition sometimes words


class NotInWorkspace(config.NotConfigured):
    """The workspace lacks what is known about a line. The message says how to make it."""


class HeardWord(NamedTuple):
    """A word that the speech recognition heard, in seconds."""

    start: float
    end: float
    text: str


class Sound(NamedTuple):
    """A sound that is spoken, in seconds. name: an ARPAbet symbol, or NOISE; word: its place in the script, or -1."""

    start: float
    end: float
    name: str
    word: int


NOISE = "~"     # the Sound for a noise that the script doesn't have, such as a laugh


class BetterLips(NamedTuple):
    """Mouths that replace those of the steps from first_step on."""

    first_step: int
    mouths: Sequence[str]


@dataclass(frozen=True)
class Place:
    """One place in a direction: a word (as plain_word writes it), or a moment."""

    word: str = ""
    seconds: float | None = None
    starts_section: bool = False    # only for a moment; for a word it depends on what is before it
    in_silence_before: bool = False


class Direction(NamedTuple):
    """A mood or a gesture, and the places that lead to where it starts: each is looked for behind the one before."""

    name: str
    places: tuple[Place, ...]


@dataclass(frozen=True)
class LineDirections:
    """What moods.txt says about a line."""

    directions: tuple[Direction, ...]
    approved: bool = False


@dataclass(frozen=True)
class Script:
    """Everything that is known about the lines of a face, by line id."""

    character: Character
    directions: dict[str, LineDirections] = field(default_factory=dict)
    heard_words: dict[str, list[HeardWord]] = field(default_factory=dict)
    sounds: dict[str, list[Sound]] = field(default_factory=dict)
    better_lips: dict[str, list[BetterLips]] = field(default_factory=dict)
    left_out_blinks: dict[str, list[int]] = field(default_factory=dict)     # the first step of each

    def directions_for(self, line_id: str) -> LineDirections:
        """The directions for a line; a line without any is calm."""
        return self.directions.get(line_id) or LineDirections((Direction(self.character.calm_mood, ()),))

    def heard_words_of(self, line_id: str) -> list[HeardWord]:
        """The words that were heard in a line."""
        return self._from_workspace(self.heard_words, line_id, "words.json")

    def sounds_of(self, line_id: str) -> list[Sound]:
        """The sounds of a line."""
        return self._from_workspace(self.sounds, line_id, "sounds.json")

    def _from_workspace(self, entries: dict[str, list[Any]], line_id: str, file_name: str) -> list[Any]:
        """The entry of a line, or an error that names the file."""
        if line_id not in entries:
            path = self.character.workspace_folder / file_name
            problem = f"has nothing about line {line_id}" if path.exists() else "is missing"
            raise NotInWorkspace(f"{path} {problem}: python tools/sp.py lips --help says how it's made")
        return entries[line_id]


def plain_word(word: str) -> str:
    """A word as words are compared: letters and digits only, small numbers in letters."""
    word = re.sub(r"[^a-z0-9]", "", word.lower())
    return SPOKEN_NUMBERS.get(word, word)


def _parse_place(text: str) -> Place:
    """Reads one "@..." of moods.txt."""
    moment = MOMENT.fullmatch(text)
    if moment:
        return Place(seconds=float(moment.group(2)), starts_section=bool(moment.group(1)))
    return Place(plain_word(text), in_silence_before=text.startswith("@~"))


def parse_directions(text: str, character: Character) -> LineDirections:
    """Reads what stands behind the line id in moods.txt."""
    parts = [part.split() for part in text.split(";") if part.strip()]
    approved = parts[0] == [APPROVED]
    directions = []
    for name, *places in parts[approved:]:
        if name not in character.moods and name not in GESTURES:
            raise ValueError(f"{character.name} has no mood or gesture {name!r}")
        directions.append(Direction(name, tuple(_parse_place(place) for place in places)))
    return LineDirections(tuple(directions), approved)


def _read_moods(path: Path, character: Character) -> dict[str, LineDirections]:
    """Reads moods.txt."""
    directions = {}
    for number, row in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not row.strip() or row.startswith("#"):
            continue
        line_id, text = row.split(":", 1)
        try:
            directions[line_id] = parse_directions(text, character)
        except ValueError as error:
            raise ValueError(f"{path}, line {number}: {error}") from error
    return directions


def read_sounds(path: Path) -> dict[str, list[Sound]]:
    """Reads a file like sounds.json; empty if there is none."""
    return {line_id: [Sound(*row) for row in rows] for line_id, rows in read_json(path).items()}


@functools.lru_cache(None)
def read_script(character: Character) -> Script:
    """What is known about the lines of a face.

    A face that shares the lines of another one has only its own additions in its files. Corrected lips and left-out
    blinks aren't shared: they depend on how the face looks.
    """
    if not character.has_words:
        return Script(character)
    folder, workspace = character.data_folder, character.workspace_folder
    shared = read_script(character.shares_script_of) if character.shares_script_of else Script(character)
    heard = read_json(workspace / "words.json")
    better = read_json(folder / "better_lips.json")
    return Script(
        character,
        {**shared.directions, **_read_moods(folder / "moods.txt", character)},
        {**shared.heard_words, **{line_id: [HeardWord(*row) for row in rows] for line_id, rows in heard.items()}},
        {**shared.sounds, **read_sounds(workspace / "sounds.json"), **read_sounds(workspace / "sounds_by_hand.json")},
        {line_id: [BetterLips(*row) for row in rows] for line_id, rows in better.items()},
        read_json(folder / "no_blinks.json"),
    )
