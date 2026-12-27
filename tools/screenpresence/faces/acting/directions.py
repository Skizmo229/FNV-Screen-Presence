# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""When each mood and gesture of a line starts: what moods.txt says, with its words turned into moments."""
from __future__ import annotations

import enum
from typing import NamedTuple

from .lines import Line
from .loudness import pauses
from .script import Direction, Place, Script, plain_word
from .vocabulary import GESTURES
from .word_times import WordTimes, word_times

SEEN_AFTER_SECONDS = 0.7        # a mood without a place comes this long after the last one: long enough to be seen
FIRST_GESTURE_AT = 0.15         # a gesture without a place, at the start of a line
DAWNS_AT = 0.4                  # something dawns on him after this share of the silence
SILENCE_TOLERANCE = 0.12        # seconds between the end of a silence and the word that must follow it


class Start(enum.Enum):
    """How a mood starts. It decides when the face changes (plan.py)."""

    IN_SENTENCE = enum.auto()   # just before the word
    NEW_SECTION = enum.auto()   # when the voice is back: through the pause before it the old mood stays
    IN_SILENCE = enum.auto()    # with a blink, while he says nothing


class Mark(NamedTuple):
    """A mood or a gesture with the moment it starts."""

    seconds: float
    name: str
    start: Start


def _find_word(place: Place, times: WordTimes, behind: int) -> int:
    """The first word from `behind` on that is this one, or else the first that begins like it."""
    words = [plain_word(word) for word in times.words]
    for index in range(behind, len(words)):
        if words[index] == place.word:
            return index
    for index in range(behind, len(words)):
        if words[index].startswith(place.word):
            return index
    raise ValueError(f"there is no word {place.word!r} after word {behind + 1}")


class _Reader:
    """Goes through the directions of one line and remembers how far it has come."""

    def __init__(self, line: Line, times: WordTimes) -> None:
        self._line = line
        self._times = times
        self._word = 0              # the last word that was found; the search for the next one starts with it
        self._said_at = 0.0         # the moment of the last place

    def mark(self, direction: Direction, last: Mark | None) -> Mark:
        """The moment at which this direction starts."""
        seconds = last.seconds if last else 0.0
        start = Start.IN_SENTENCE
        for place in direction.places:
            if place.seconds is not None:
                seconds = self._said_at = place.seconds
                start = Start.NEW_SECTION if place.starts_section else Start.IN_SENTENCE
            else:
                seconds, start = self._at_word(place)
        if not direction.places:
            if last:
                seconds = self._said_at + SEEN_AFTER_SECONDS
            elif direction.name in GESTURES:
                seconds = FIRST_GESTURE_AT
        return Mark(seconds, direction.name, start)

    def _at_word(self, place: Place) -> tuple[float, Start]:
        """The moment of a word, or of the silence before it."""
        self._word = _find_word(place, self._times, self._word)
        seconds = self._said_at = float(self._times.starts[self._word])
        if not place.in_silence_before:
            return seconds, Start.NEW_SECTION if self._word in self._times.sections else Start.IN_SENTENCE
        silence = min(pauses(self._line), key=lambda pause: abs(pause.end - seconds))
        if abs(silence.end - seconds) >= SILENCE_TOLERANCE:
            raise ValueError(f"there is no silence before {place.word!r}")
        return silence.start + DAWNS_AT * (silence.end - silence.start), Start.IN_SILENCE


def marks_of(line: Line, script: Script) -> list[Mark]:
    """The moods and gestures of a line with their moments, in the order in which moods.txt has them."""
    reader = _Reader(line, word_times(line, script))
    marks: list[Mark] = []
    for direction in script.directions_for(line.id).directions:
        try:
            marks.append(reader.mark(direction, marks[-1] if marks else None))
        except ValueError as error:
            raise ValueError(f"{script.character.name}, line {line.id}, {direction.name!r}: {error}") from error
    return marks
