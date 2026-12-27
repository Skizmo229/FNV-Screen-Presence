# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""When each word of the script starts, and which words begin a new section.

Two sources know something about it. The speech recognition (words.json) hears most words, a little inexactly; the
words it missed are spread between the others. Once the sounds of a line are known (sounds.json), the first sound of a
word is its start: that is exact.

A section begins where the voice comes back after a pause. A mood that changes there waits for the voice (plan.py).
"""
from __future__ import annotations

import difflib
import re
from collections.abc import Sequence
from dataclasses import dataclass
from typing import NamedTuple

import numpy as np

from .lines import Line
from .loudness import pauses
from .script import HeardWord, Script, Sound, plain_word

LETTERS_PER_SECOND = 14             # how fast they speak, for words before the first and after the last one heard
SLOWEST_LETTER_SECONDS, FASTEST_LETTER_SECONDS = 1 / LETTERS_PER_SECOND, 0.02
SECTION_GAP_SECONDS = 0.14          # silence between the sounds of two words that makes a new section

BREAK = re.compile(r"\.{2,}|\u2026|--+|\s-+\s|\s-+$")     # "..." or a dash, but not a hyphen within a word
BREAK_MARK = " ~ "
ENDS_SECTION = re.compile(r"[.,!?;:~]\W*$")
NOT_AN_END = "mr"                   # its full stop belongs to the word


class PauseReach(NamedTuple):
    """How far before and after a pause a word can seem to start and still be the first word after it, in seconds."""

    before: float
    after: float


# after a comma, a full stop or a dash a pause is likely, so the word may have been heard much too early
AFTER_PUNCTUATION = PauseReach(0.35, 0.1)
WITHIN_SENTENCE = PauseReach(0.1, 0.05)     # here it's a hesitation


@dataclass(frozen=True)
class WordTimes:
    """The words of a line and when each starts."""

    words: Sequence[str]        # as the script writes them
    starts: np.ndarray          # seconds
    known: int                  # how many of them were heard; the times of the others are guessed
    sections: frozenset[int]    # the words that begin a new section


def split_script(text: str) -> tuple[list[str], set[int]]:
    """The words of the script, and the places among them where its punctuation makes a break."""
    words = []
    breaks = set()
    for word in BREAK.sub(BREAK_MARK, text).replace("-", " ").split():
        if plain_word(word):
            words.append(word)
        if ENDS_SECTION.search(word) and plain_word(word) != NOT_AN_END:
            breaks.add(len(words))
    return words, breaks


def _split_heard(heard: Sequence[HeardWord]) -> list[HeardWord]:
    """What was heard, with "lucky-38" as two words that share its time."""
    split = []
    for start, end, text in heard:
        parts = re.split(r"[-\s]", text)
        for index, part in enumerate(parts):
            if plain_word(part):
                split.append(HeardWord(start + (end - start) * index / len(parts), end, part))
    return split


def _match(words: Sequence[str], heard: Sequence[HeardWord]) -> dict[int, float]:
    """{place in the script: start} of the words that were heard as they are written."""
    matcher = difflib.SequenceMatcher(
        None, [plain_word(word) for word in words], [plain_word(word.text) for word in heard], autojunk=False
    )
    known = {}
    for in_script, in_heard, length in matcher.get_matching_blocks():
        for index in range(length):
            known[in_script + index] = heard[in_heard + index].start
    return known


def _fill_in(words: Sequence[str], known: dict[int, float], seconds: float) -> np.ndarray:
    """A start for every word: those that weren't heard lie between the others, as their letters do."""
    letters_before = np.cumsum([0] + [len(word) + 1 for word in words])
    if not known:
        return np.array([seconds * letters / letters_before[-1] for letters in letters_before[:-1]])
    places = sorted(known)
    known_letters = [letters_before[place] for place in places]
    known_starts = [known[place] for place in places]
    starts = np.interp(letters_before[:-1], known_letters, known_starts)
    for index in range(len(words)):
        letters = letters_before[index]
        if index < places[0]:
            starts[index] = max(0.0, known_starts[0] - (known_letters[0] - letters) / LETTERS_PER_SECOND)
        elif index > places[-1]:
            left = (seconds - known_starts[-1]) / (letters_before[-1] - known_letters[-1])
            per_letter = min(SLOWEST_LETTER_SECONDS, max(FASTEST_LETTER_SECONDS, left))
            starts[index] = known_starts[-1] + (letters - known_letters[-1]) * per_letter
    return starts


def _times_from_hearing(line: Line, heard: Sequence[HeardWord]) -> WordTimes:
    """The word times that the speech recognition gives, moved to where the voice comes back after a pause."""
    words, breaks = split_script(line.text)
    known = _match(words, _split_heard(heard))
    starts = _fill_in(words, known, line.seconds)
    sections = {index for index in breaks if 0 < index < len(words)}
    silences = pauses(line)
    for index in range(1, len(words)):
        reach = AFTER_PUNCTUATION if index in breaks else WITHIN_SENTENCE
        ends = [
            (abs(pause.end - starts[index]), pause.end)
            for pause in silences
            if pause.start - reach.before <= starts[index] <= pause.end + reach.after
        ]
        if ends:
            starts[index] = min(ends)[1]
            sections.add(index)
    return WordTimes(words, np.maximum.accumulate(starts), len(known), frozenset(sections))


def _times_from_sounds(guessed: WordTimes, sounds: Sequence[Sound]) -> WordTimes:
    """The word times that the sounds give; a word that isn't spoken keeps its guessed time."""
    first: dict[int, float] = {}
    last: dict[int, float] = {}
    for sound in sounds:
        first.setdefault(sound.word, sound.start)
        last[sound.word] = sound.end
    starts = [first.get(word, start) for word, start in enumerate(guessed.starts)]
    sections = {
        word
        for word in range(1, len(guessed.words))
        if word in first and word - 1 in last and first[word] - last[word - 1] >= SECTION_GAP_SECONDS
    }
    known = sum(word in first for word in range(len(guessed.words)))
    return WordTimes(guessed.words, np.maximum.accumulate(starts), known, frozenset(sections))


def word_times(line: Line, script: Script) -> WordTimes:
    """When each word of a line starts, from the best source there is for it."""
    times = _times_from_hearing(line, script.heard_words_of(line.id))
    if script.character.words_timed_by_sounds and line.id in script.sounds:
        return _times_from_sounds(times, script.sounds[line.id])
    return times
