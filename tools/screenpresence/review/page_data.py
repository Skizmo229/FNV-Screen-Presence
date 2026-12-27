# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What a page is told: about whose lines they are (page.json), and about every line (lines.json).

The names of the fields are those in the JSON files, which page/js reads. Seconds count from the start of the film.
"""
from __future__ import annotations

import json
from collections.abc import Iterable
from dataclasses import asdict, dataclass, fields
from typing import Any, NamedTuple

NEW = "new"             # it has to be judged: there is no verdict on this take, or it was never judged
CHANGED = "changed"     # it is acted as before, so its verdict stands, but the film isn't the same


class Tab(NamedTuple):
    """A tab of the page: lines that are said on the same occasion."""

    id: str
    title: str


class Accent(NamedTuple):
    """The one colour of a page, and that of letters on it: for a light and for a dark screen."""

    light: str
    on_light: str
    dark: str
    on_dark: str


@dataclass(frozen=True)
class Page:
    """Everything that isn't about a single line."""

    who: str                        # as on the command line; the site's folder
    title: str
    accent: Accent
    tabs: tuple[Tab, ...]
    step_s: float                   # how far the arrow keys go: one drawing, or one picture
    picture_ratio: str              # width / height of the films, as CSS writes it
    lane_hint: str                  # what the strip under the film shows
    moods: tuple[str, ...]          # what can be asked for at a moment, one at a time
    flaws: tuple[str, ...] = ()     # what can be wrong at a moment, as many as there are
    mood_picture: str = ""          # the file with a small face for each mood, side by side; site.py enters it


class WordStart(NamedTuple):
    """A word as the script writes it, and when it is said."""

    seconds: float
    word: str


class LaneMark(NamedTuple):
    """Something in the strip under the film: a mood, a gesture, or what the generator was asked for."""

    seconds: float
    name: str


class Stretch(NamedTuple):
    """A part of a film."""

    start_s: float
    end_s: float


@dataclass(frozen=True)
class Pair:
    """Two versions of a line, side by side in one film."""

    first: str                      # what the left one is called
    second: str
    current: str                    # which of them is the line as it is now: "first" or "second"
    mark: str                       # another pair of the same take has another one
    changes: tuple[Stretch, ...]    # where they differ
    loops: tuple[Stretch, ...]      # what is played over and over: the changes with some time around them
    remarks: tuple[str, ...]        # what differs, in words
    mouth: tuple[float, float, float]       # left, top and size of the part that the close-up shows


@dataclass(frozen=True)
class Remake:
    """What it takes to make a line of Mr. House again: a video is made of whole speeches."""

    speech: str
    lines: int                      # so many lines the speech has
    credits: int


@dataclass(frozen=True)
class ReviewLine:
    """A line on the page."""

    id: str
    number: int                     # its place among all lines; people say "line 107"
    tab: str
    cue: str                        # what it answers, or when it is said
    text: str
    take: str                       # one way of acting it; a verdict belongs to a take
    version: str                    # of the film
    seconds: float                  # length of the film
    voice_ends_s: float
    words: tuple[WordStart, ...]
    lane: tuple[LaneMark, ...]
    video: str = ""                 # "file#from-to": its bytes in a file with several films
    answer: str = ""                # what is said back about a note
    news: str = ""                  # NEW, CHANGED or nothing
    same_as: str | None = None      # another line with the same words and moods: its verdict counts here too
    waits_from_s: float | None = None       # from here on he waits for an answer, as a loop
    in_game: bool = False           # for Mr. House: the clip is among those that the game plays
    remake: Remake | None = None
    pair: Pair | None = None

    @property
    def note_id(self) -> str:
        """Under which name notes on it are kept, as page/js/lines.js makes it too."""
        return f"{self.id}@{self.take}" + (f"-{self.pair.mark}" if self.pair else "")


def page_json(page: Page) -> str:
    """page.json. The colours aren't in it: site.py writes them into the page itself, so that they are there at once."""
    values = asdict(page)
    del values["accent"]
    return json.dumps(values, ensure_ascii=False, indent=1) + "\n"


def _fields_of(line: ReviewLine) -> dict[str, Any]:
    """The fields of a line by name, without those that say no more than their default."""
    values = asdict(line)
    return {field.name: values[field.name] for field in fields(line) if values[field.name] != field.default}


def lines_json(lines: Iterable[ReviewLine]) -> str:
    """lines.json: one row for each line. What a line doesn't have is left out."""
    rows = [json.dumps(_fields_of(line), ensure_ascii=False) for line in lines]
    return "[\n" + ",\n".join(rows) + "\n]\n"


def parse_lines(text: str) -> list[ReviewLine]:
    """The lines in a lines.json. What is a tuple of tuples here comes back as lists; nothing needs more than that."""
    lines = []
    for row in json.loads(text):
        for name, record in (("pair", Pair), ("remake", Remake)):
            if name in row:
                row[name] = record(**row[name])
        lines.append(ReviewLine(**row))
    return lines
