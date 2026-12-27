# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Fits the script's sounds to a recording: the best way through them, given how well each fits at every moment.

The script is a row of places: silence, the sounds of the first word, silence, and so on. The way through it starts at
the beginning, stays in each place for a while, and ends at the end. Silences between words may be left out; so may
whole words, but that costs a lot. (This is the Viterbi algorithm.) The costs were found by trying.
"""
from __future__ import annotations

from collections.abc import Sequence
from typing import NamedTuple

import numpy as np

from ..faces.acting.character import Character
from ..faces.acting.lines import Line
from ..faces.acting.word_times import split_script
from .lexicon import SILENCE, SOFT, VOICELESS, VOWELS, Lexicon, script_key
from .sound_levels import MOMENT_SECONDS, VOWEL_BANDS, VoiceLevel

NO_WORD = -1
IMPOSSIBLE = -1e9
UNSCRIPTED_FIT = -0.6       # how well something that isn't in the script fits a silence, at least
SHOUTED_VOWEL_FIT = -0.2    # how well a loud moment fits any vowel, at least: it may be one like none before
SHOUTED_LEVEL = -2.0        # from which band level on a moment is loud
LEFT_OUT_WORD_COST = 9.0
LEFT_OUT_SILENCE_COST = 0.1
LONGER_COST = 0.12          # for each further moment of a sound
LONGER_COSTS = {            # some sounds can't be long, others easily
    **dict.fromkeys(("P", "B", "T", "D", "K", "G", "HH"), 0.3),
    **dict.fromkeys(VOWELS, 0.02),
    SILENCE: 0.0,
}

SCORE_WEIGHT = 0.8          # of the detector, compared with the costs above
# for each dB: a vowel where the voice is quiet, silence where it is loud, a consonant where it doesn't get quieter
QUIET_VOWEL, LOUD_SILENCE, LOUD_CONSONANT = 0.06, 0.25, 0.1
VOWEL_BELOW_DB, SILENCE_BELOW_DB, VOICELESS_BELOW_DB, SOFT_BELOW_DB = 9, 16, 13, 6


class Place(NamedTuple):
    """One place of the script: a sound, and the number of its word (NO_WORD for a silence)."""

    sound: str
    word: int


class Fit(NamedTuple):
    """The best way through the places: the place for every moment, and how well it fits on average."""

    path: list[int]
    score: float


def places_of(line: Line, character: Character, lexicon: Lexicon) -> list[Place]:
    """The script of a line as a row of sounds. The sounds of an unscripted laugh get the number after the last word."""
    words, _ = split_script(line.text)
    laugh = character.listening.laughs.get(line.id) if character.listening else None
    silence = Place(SILENCE, NO_WORD)
    places = [silence]
    for number, word in enumerate(words):
        if laugh and number == laugh.before_word:
            places += [Place(sound, len(words)) for sound in lexicon[laugh.sounds_like]] + [silence]
        places += [Place(sound, number) for sound in lexicon[script_key(word)]] + [silence]
    if not words:       # a grunt
        places += [Place("AH", NO_WORD), silence]
    return places


def scores_from(
    log_likely: np.ndarray, prior: np.ndarray, sounds: Sequence[str], level: VoiceLevel
) -> np.ndarray:
    """How well every sound fits at every moment: what the detector says, and what the loudness forbids.

    prior: the logarithm of how common each sound is; what the detector says is compared with that.
    """
    scores = SCORE_WEIGHT * (log_likely - prior)
    below, has_voice = level
    for column, sound in enumerate(sounds):
        if sound in VOWELS:
            scores[:, column] -= QUIET_VOWEL * np.maximum(below - VOWEL_BELOW_DB, 0) * has_voice
        elif sound == SILENCE:
            scores[:, column] -= LOUD_SILENCE * np.maximum(SILENCE_BELOW_DB - below, 0) * has_voice
        elif sound in VOICELESS or sound in SOFT:
            least = VOICELESS_BELOW_DB if sound in VOICELESS else SOFT_BELOW_DB
            scores[:, column] -= LOUD_CONSONANT * np.maximum(least - below, 0) * has_voice
    return scores


def shouted_moments(bands: np.ndarray) -> np.ndarray:
    """The moments that are loud enough to be a vowel, whatever the detector says."""
    return np.flatnonzero(bands[:, VOWEL_BANDS].max(1) > SHOUTED_LEVEL)


def _steps_into(places: Sequence[Place], silent: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """(where from, gain) of the four ways into every place: stay, go on, over a silence, over a whole word."""
    count = len(places)
    here = np.arange(count)
    silences = np.flatnonzero(silent)
    word_before = np.zeros(count, int)
    word_before[silences[1:]] = silences[:-1]
    over_silence = np.r_[False, False, silent[1:-1]]
    come_from = np.stack([here, np.maximum(here - 1, 0), np.maximum(here - 2, 0), word_before])
    gain = np.full((4, count), IMPOSSIBLE)
    gain[0] = [-LONGER_COSTS.get(place.sound, LONGER_COST) for place in places]
    gain[1, 1:] = 0
    gain[2, over_silence] = -LEFT_OUT_SILENCE_COST
    gain[3, silences[1:]] = -LEFT_OUT_WORD_COST
    return come_from, gain


def fit(
    scores: np.ndarray, places: Sequence[Place], sounds: Sequence[str], shouted: np.ndarray, distance: np.ndarray
) -> Fit:
    """The best way through the places.

    scores: how well each of `sounds` fits at every moment. shouted: moments that may be any vowel. distance: what it
    costs a place to be at a moment, because its word was heard elsewhere.
    """
    moments, count = len(scores), len(places)
    fits = scores[:, [sounds.index(place.sound) for place in places]].copy()
    silent = np.array([place.sound == SILENCE for place in places])
    fits[:, silent] = np.maximum(fits[:, silent], UNSCRIPTED_FIT)
    vowel = np.array([place.sound in VOWELS for place in places])
    fits[np.ix_(shouted, vowel)] = np.maximum(fits[np.ix_(shouted, vowel)], SHOUTED_VOWEL_FIT)
    fits -= distance

    come_from, gain = _steps_into(places, silent)
    here = np.arange(count)
    best = np.full(count, IMPOSSIBLE)
    best[0], best[1] = fits[0, 0], fits[0, 1]
    came_from = np.zeros((moments, count), int)
    for moment in range(1, moments):
        ways = best[come_from] + gain
        chosen = ways.argmax(0)
        came_from[moment] = come_from[chosen, here]
        best = ways[chosen, here] + fits[moment]
    place = count - 1 if best[count - 1] >= best[count - 2] else count - 2     # the last silence may be missing
    total = best[place]
    path = [place]
    for moment in range(moments - 1, 0, -1):
        place = came_from[moment, place]
        path.append(int(place))
    return Fit(path[::-1], total / moments)


def seconds_of(moment: int) -> float:
    """The time of a moment, as the files write it."""
    return round(moment * MOMENT_SECONDS, 2)
