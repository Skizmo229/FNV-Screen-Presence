# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The step `align`: fits every sound of the script to the recording.

First by what the teachers' voices taught. Then the voice's own sounds, as they were found, teach too, twice. Each line
is judged by a detector that hasn't learned from it, or it would only repeat its mistakes.

It writes two files: the sounds, and how likely each sound is in every moment, which `check`, `listen` and `repair` use.
"""
from __future__ import annotations

from collections.abc import Mapping, Sequence
from typing import NamedTuple

import numpy as np

from ..faces.acting.character import Character
from ..faces.acting.lines import Line, read_lines
from ..faces.acting.runs import runs_of
from ..faces.acting.script import NOISE, Sound, read_script
from ..faces.acting.word_times import split_script
from ..json_files import write_json
from . import work_files
from .detector import Detector, Examples, average, examples_of, join, teachers_of
from .fitting import NO_WORD, Fit, Place, fit, places_of, scores_from, seconds_of, shouted_moments
from .hearing import DEPTH_SIZE, DEPTHS, Features, read_heard
from .lexicon import SILENCE, Lexicon, all_sounds, read_lexicon, script_key
from .locating import word_ranges
from .packages import need
from .sound_levels import MOMENT_SECONDS, VOICE_BANDS, band_levels, moments_in, voice_level

ALL_NUMBERS = slice(0, DEPTH_SIZE * len(DEPTHS))
FIRST_DETECTORS, FIRST_ROUNDS = 3, 900      # their answers are averaged
OWN_VOICE_PASSES, OWN_VOICE_ROUNDS = 2, 700
PARTS = 5                       # the lines are split into so many parts; each is judged by what the others teach
OWN_VOICE_SHARE = 0.4           # of the examples, once the voice teaches too

WORD_TOLERANCE_SECONDS = 0.25   # a word may be this far from where `locate` found it
WORD_DISTANCE_COST = 6          # for each second further
END_DISTANCE_COST = 60          # for each second after the end of the last word, where that is given

UNSCRIPTED_LEVEL = -1.6         # louder than this without a sound of the script: a noise
SHORTEST_NOISE = 5              # moments


class Fitted(NamedTuple):
    """The script of a line and the way through it."""

    places: list[Place]
    fit: Fit

    @property
    def sounds(self) -> list[str]:
        """The sound in every moment."""
        return [self.places[place].sound for place in self.fit.path]


def _distance(line: Line, places: Sequence[Place], ranges: np.ndarray, last_word_ends: float | None) -> np.ndarray:
    """What it costs each place to be at each moment, because its word was located elsewhere: [moment, place]."""
    times = np.arange(moments_in(line)) * MOMENT_SECONDS
    distance = np.zeros((len(times), len(places)))
    if not len(ranges):
        return distance
    earliest, latest = ranges[:, 0] - WORD_TOLERANCE_SECONDS, ranges[:, 1] + WORD_TOLERANCE_SECONDS
    last = len(ranges) - 1
    for column, place in enumerate(places):
        word = place.word
        if not 0 <= word <= last:
            continue
        if word:
            distance[:, column] += np.maximum(earliest[word] - times, 0) * WORD_DISTANCE_COST
        if word < last:
            distance[:, column] += np.maximum(times - latest[word + 1], 0) * WORD_DISTANCE_COST
        elif last_word_ends is not None:
            distance[:, column] += np.maximum(times - last_word_ends, 0) * END_DISTANCE_COST
    return distance


class _Aligner:
    """Fits the lines of one face, given what a detector says about them."""

    def __init__(self, character: Character, prior: np.ndarray) -> None:
        self._character = character
        self._prior = prior
        self._lexicon: Lexicon = read_lexicon(character)
        self._ranges = word_ranges(character)

    def missing_words(self, lines: Sequence[Line]) -> set[str]:
        """Words of the script that the lexicon doesn't have."""
        words = {script_key(word) for line in lines for word in split_words(line)}
        return words - set(self._lexicon)

    def align(self, line: Line, log_likely: np.ndarray) -> Fitted:
        """The best way through the script of a line."""
        places = places_of(line, self._character, self._lexicon)
        count = moments_in(line)
        scores = scores_from(log_likely, self._prior, all_sounds(), voice_level(line, count))
        ends = self._character.listening.last_word_ends.get(line.id)
        distance = _distance(line, places, self._ranges.get(line.id, np.zeros((0, 2))), ends)
        shouted = shouted_moments(band_levels(line, count))
        return Fitted(places, fit(scores, places, all_sounds(), shouted, distance))


def split_words(line: Line) -> list[str]:
    """The words of a line's script."""
    return split_script(line.text)[0]


def _sounds_of(line: Line, fitted: Fitted) -> list[Sound]:
    """The way through a line as a list of sounds, with a NOISE where it's loud without any."""
    words = len(split_words(line))
    path = fitted.fit.path
    sounds = []
    first = 0
    for moment in range(1, len(path) + 1):
        if moment == len(path) or path[moment] != path[first]:
            name, word = fitted.places[path[first]]
            if name != SILENCE:
                sounds.append(Sound(seconds_of(first), seconds_of(moment), name, word if word < words else NO_WORD))
            first = moment
    loud = band_levels(line, len(path))[:, VOICE_BANDS].max(1) > UNSCRIPTED_LEVEL
    unscripted = loud & np.array([name == SILENCE for name in fitted.sounds])
    for run in runs_of(unscripted):
        if len(run) >= SHORTEST_NOISE:
            sounds.append(Sound(seconds_of(run.start), seconds_of(run.stop), NOISE, NO_WORD))
    return sorted(sounds)


def _own_examples(lines: Sequence[Line], fitted: Mapping[str, Fitted], views: Sequence[Features]) -> Examples:
    """What the voice itself teaches, with the sounds that were found so far."""
    torch = need("torch")
    names = all_sounds()
    heard = np.concatenate([view[line.id] for line in lines for view in views])
    labels = np.concatenate([
        np.array([names.index(sound) for sound in fitted[line.id].sounds]) for line in lines for _ in views
    ])
    return Examples(
        torch.tensor(heard, device="cuda"),
        torch.tensor(labels, device="cuda"),
        torch.full((len(labels),), 1 / len(labels), device="cuda"),
    )


def _report(character: Character, lines: Sequence[Line], fitted: Mapping[str, Fitted]) -> None:
    """Says which lines fit worst, and which words seem not to be said."""
    worst = sorted((round(float(fitted[line.id].fit.score), 2), line.id) for line in lines)[:12]
    print("fits worst:", ", ".join(f"{line_id} ({score})" for score, line_id in worst))
    for line in lines:
        places = fitted[line.id].places
        passed = {places[place].word for place in fitted[line.id].fit.path}
        missing = [word for number, word in enumerate(split_words(line)) if number not in passed]
        if missing:
            print(f"{character.name} {line.id}: not said: {' '.join(missing)}")


def align(character: Character) -> None:
    """Writes aligned_<face>.json and likely_<face>.npz."""
    lines = read_lines(character)
    examples, prior = examples_of(teachers_of(character), ALL_NUMBERS)
    aligner = _Aligner(character, prior)
    missing = aligner.missing_words(lines)
    if missing:
        raise ValueError(f"these words are missing in {character.data_folder / 'lexicon.txt'}: {sorted(missing)}")
    views = [read_heard(character)]
    if work_files.heard_file(character, slower=True).exists():
        views.append(read_heard(character, slower=True))

    detectors = [Detector(examples, seed, FIRST_ROUNDS) for seed in range(FIRST_DETECTORS)]
    likely = {line.id: average(detectors, views, line.id, ALL_NUMBERS) for line in lines}
    fitted = {line.id: aligner.align(line, likely[line.id]) for line in lines}

    # lines in which nothing of the script is said can't teach how the script sounds
    by_hand = read_script(character).sounds
    teaching = [line for line in lines if line.id not in by_hand or any(s.word >= 0 for s in by_hand[line.id])]
    for number in range(OWN_VOICE_PASSES):
        previous = fitted
        fitted = {}
        for part in range(PARTS):
            judged = lines[part::PARTS]
            own = _own_examples([line for line in teaching if line not in judged], previous, views)
            detector = Detector(join(examples, own, OWN_VOICE_SHARE), 0, OWN_VOICE_ROUNDS)
            for line in judged:
                likely[line.id] = average([detector], views, line.id, ALL_NUMBERS)
                fitted[line.id] = aligner.align(line, likely[line.id])
        moved = np.mean([
            np.mean([new != old for new, old in zip(fitted[line.id].sounds, previous[line.id].sounds)])
            for line in lines
        ])
        print(f"pass {number + 1}: {moved:.1%} of the moments have another sound", flush=True)

    sounds = {line.id: _sounds_of(line, fitted[line.id]) for line in lines}
    write_json(work_files.aligned_file(character), sounds)
    kept = {line_id: numbers.astype(np.float16) for line_id, numbers in likely.items()}
    np.savez(work_files.likely_file(character), **{work_files.PRIOR: prior}, **kept)
    _report(character, lines, fitted)
