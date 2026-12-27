# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The step `repair`: single drawings of the mouth that clearly contradict the voice, for a face that was judged good.

With other sounds nearly every mouth of a line would change, and the line would have to be judged again. So the sounds
stay, and only where a viewer can see that a mouth is wrong it is replaced by the one that the fitted sounds give. The
result is better_lips.json: {line: [[first drawing, [mouth, ...]], ...]}. Three passes:

    find        places where the mouth doesn't fit: it makes none of the sounds heard there while the new one does,
                it's shut although the voice is loud, or lips that meet or teeth on the lip are missing
    replace     them, together with lips that meet at their edges, so that these are neither lost nor seen twice
    take back   what fits worse than before; mostly a hummed m, which is loud with shut lips

heard_otherwise.json in the workspace, written by hand, tells where the voice says something else than the script, or a
word at another time: [from, to, [[from, to, sound], ...] or null, why]. The sounds replace the fitted ones there.

A face that shares the recordings of another one is repaired in the same places, with its own mouths.
"""
from __future__ import annotations

import enum
from collections.abc import Sequence
from dataclasses import dataclass
from typing import NamedTuple

import numpy as np

from ..faces.acting.character import Character
from ..faces.acting.lines import Line, read_lines
from ..faces.acting.loudness import AUDIBLE, step_loudness
from ..faces.acting.mouths import mouths_of
from ..faces.acting.plan import LAUGH, make_plan
from ..faces.acting.runs import runs_of
from ..faces.acting.script import BetterLips, Script, Sound, read_script
from ..faces.acting.vocabulary import SECONDS_AFTER_LINE, STEP_SECONDS
from ..json_files import read_json, write_json
from . import work_files
from .finishing import OPEN_WITHIN_DB, trim_closures
from .mouth_fit import during, fit_of, places_of
from .sound_levels import FINE_SECONDS, MOMENTS_PER_STEP, brightness_db

CLOSED, TEETH_ON_LIP = "closed", "fv"
MUST_BE_SEEN = (CLOSED, TEETH_ON_LIP)
MOUTH_OF = {"P": CLOSED, "B": CLOSED, "M": CLOSED, "F": TEETH_ON_LIP, "V": TEETH_ON_LIP}
LIPS_MEET, TEETH_SOUNDS = "P B M", "F V"

LOUD, QUITE_LOUD = 0.3, 0.35            # below the first, nobody looks at the mouth
FITS_NOT, FITS_WELL = 0.25, 0.5         # what the old mouth may fit at most, and the new one must at least
HARDLY_CLOSED, SURELY_THERE = 0.15, 0.7     # likelihood of a sound that shuts the lips, or of one that must be seen
MANY_SINGLE, SOME_SINGLE, SOME_SHARE = 3, 2, 0.12   # from so many wrong single drawings on, they are replaced too
FITS_BETTER_BY = 0.1                    # what an open mouth must fit better than a shut one

FINE_PER_STEP = round(STEP_SECONDS / FINE_SECONDS)
NEARBY_BEFORE, NEARBY_BEHIND = 35, 43   # of FINE_SECONDS, that the brightness is compared with
OPEN_SHARE = 0.6                        # of a drawing in which the lips sound open

TAKE_BACK_BY = 0.2                      # what the old mouth must fit better than the new one
FITS_ENOUGH = 0.3                       # a new mouth that fits this well stays all the same ...
HUMMED = 0.5                            # ... unless the old one is shut and a p, b or m is this likely

SAME_START_SECONDS = 0.011              # sounds of the same name that start this close together are the same


class Reason(str, enum.Enum):
    """Why drawings are replaced."""

    NO_FIT = "the mouth doesn't fit the sound"
    SHUT_BUT_LOUD = "the mouth is shut while the voice is loud"
    LIPS_APART = "the lips don't meet for a p, b or m"
    NO_TEETH = "the f or v can't be seen"
    ONE_NO_FIT = "one drawing doesn't fit the sound"
    SHUTS_EARLY = "the mouth shuts one drawing too early"
    BY_HAND = "heard_otherwise.json"


class Wrong(NamedTuple):
    """Drawings to replace, from first up to and without end."""

    first: int
    end: int
    reason: Reason


class Otherwise(NamedTuple):
    """An entry of heard_otherwise.json."""

    start: float
    end: float
    sounds: list[tuple[float, float, str]] | None   # None: the script's words, only at another time
    why: str


@dataclass(frozen=True)
class Case:
    """A line with everything that decides about its mouths."""

    line: Line
    fitted: list[Sound]         # the script's sounds, as `align` found them
    sounds: list[Sound]         # the same with those of heard_otherwise.json in their places
    loudness: np.ndarray
    laughs: list[bool]
    probability: np.ndarray     # [moment, sound]
    now: list[str]              # the mouths that were judged good
    new: list[str]              # those that `sounds` give
    held: list[str]             # those of now, with glides that last as long as their sound (Character.holds_glides)

    @property
    def judged_steps(self) -> int:
        """The drawings during the recording."""
        return min(len(self.now), len(self.probability) // MOMENTS_PER_STEP)

    def counts(self, step: int) -> bool:
        """Whether anybody looks at the mouth in this drawing. A laugh has its own mouths."""
        return bool(self.loudness[step] > LOUD) and not self.laughs[step]


# ---------------------------------------------------------------- finding

def _sounds_open(brightness: np.ndarray, step: int) -> bool:
    """Whether the recording sounds as if the lips were open during most of a drawing."""
    first = step * FINE_PER_STEP
    here = brightness[first:first + FINE_PER_STEP]
    if not len(here):
        return False
    brightest = np.percentile(brightness[max(0, first - NEARBY_BEFORE):first + NEARBY_BEHIND], 90)
    return bool((brightest - here < OPEN_WITHIN_DB).mean() > OPEN_SHARE)


def _likelihood(case: Case, step: int, sounds: str, margin: int = 0) -> float:
    """The highest likelihood that one of these sounds is spoken in a moment of this drawing."""
    return float(during(case.probability, step, margin)[:, places_of(sounds)].sum(1).max())


def _find_wrong(case: Case) -> list[Wrong]:
    """Where the mouths clearly contradict the voice."""
    steps = range(case.judged_steps)
    no_fit = [
        case.counts(step)
        and case.now[step] != case.new[step]
        and fit_of(case.now[step], case.probability, step) < FITS_NOT
        and fit_of(case.new[step], case.probability, step) > FITS_WELL
        for step in steps
    ]
    wrong = [Wrong(run.start, run.stop, Reason.NO_FIT) for run in runs_of(no_fit) if len(run) >= 2]

    brightness = brightness_db(case.line)
    shut_but_loud = [
        case.now[step] == CLOSED
        and case.new[step] != CLOSED
        and case.loudness[step] > QUITE_LOUD
        and not case.laughs[step]
        and _sounds_open(brightness, step)
        for step in steps
    ]
    for run in runs_of(shut_but_loud):
        if len(run) >= 2 or _likelihood(case, run.start, LIPS_MEET, 2) < HARDLY_CLOSED:
            wrong.append(Wrong(run.start, run.stop, Reason.SHUT_BUT_LOUD))

    for sounds, mouth, reason in (
        (LIPS_MEET, CLOSED, Reason.LIPS_APART),
        (TEETH_SOUNDS, TEETH_ON_LIP, Reason.NO_TEETH),
    ):
        needed = [case.new[step] == mouth and _likelihood(case, step, sounds) > SURELY_THERE for step in steps]
        for run in runs_of(needed):
            if mouth not in case.now[max(0, run.start - 1):min(len(steps), run.stop + 1)]:
                wrong.append(Wrong(run.start, run.stop, reason))

    # a single wrong drawing is hardly noticed, unless the line has more of them
    count = sum(no_fit)
    loud_steps = sum(case.loudness[:len(steps)] > LOUD)
    if wrong or count >= MANY_SINGLE or (count >= SOME_SINGLE and count >= SOME_SHARE * loud_steps):
        wrong += [Wrong(run.start, run.stop, Reason.ONE_NO_FIT) for run in runs_of(no_fit) if len(run) == 1]
    return wrong


def _find_early_shut(case: Case, found: Sequence[Wrong]) -> list[Wrong]:
    """Drawings, besides those already found, where the mouth shuts before an "oh", "eye" or "ow" has ended."""
    early = []
    for step in range(case.judged_steps):
        shuts = case.now[step] == CLOSED and case.held[step] != CLOSED and case.counts(step)
        if not shuts or any(place.first <= step < place.end for place in found):
            continue
        held_fit = fit_of(case.held[step], case.probability, step)
        if held_fit > fit_of(CLOSED, case.probability, step) + FITS_BETTER_BY:
            early.append(Wrong(step, step + 1, Reason.SHUTS_EARLY))
    return early


# ---------------------------------------------------------------- replacing

def _widen(place: Wrong, now: Sequence[str], source: Sequence[str]) -> tuple[int, int]:
    """The place, up to two drawings longer on each side where lips that meet would be cut in two or seen twice."""
    first, end = place.first, min(place.end, len(now))

    def at_seam(step: int) -> bool:
        """Whether the two disagree here about lips that meet or teeth on the lip."""
        return now[step] != source[step] and (now[step] in MUST_BE_SEEN or source[step] in MUST_BE_SEEN)

    if place.reason is not Reason.SHUTS_EARLY:
        for _ in range(2):
            if first > 0 and at_seam(first - 1):
                first -= 1
            if end < len(now) and at_seam(end):
                end += 1
    return first, end


def _replace(case: Case, places: Sequence[Wrong]) -> list[str]:
    """The mouths with the new ones in these places."""
    mouths = list(case.now)
    for place in places:
        early = place.reason is Reason.SHUTS_EARLY and case.new[place.first] == CLOSED
        source = case.held if early else case.new
        first, end = _widen(place, case.now, source)
        mouths[first:end] = source[first:end]

    voice_starts = int(np.argmax(case.loudness > AUDIBLE))      # nothing before that is ever seen
    for sound in case.sounds:       # what could be seen before must still be seen
        mouth = MOUTH_OF.get(sound.name)
        near = range(
            max(voice_starts, int(sound.start / STEP_SECONDS) - 1),
            min(len(mouths), int((sound.end - 0.005) / STEP_SECONDS) + 2),
        )
        if mouth and any(case.now[step] == mouth for step in near) and not any(mouths[step] == mouth for step in near):
            for step in near:
                mouths[step] = case.now[step]
    return mouths


# ---------------------------------------------------------------- taking back

def _shown(sounds: Sequence[Sound], mouths: Sequence[str]) -> set[int]:
    """Which of the sounds that must be seen can be seen."""
    shown = set()
    for index, sound in enumerate(sounds):
        first = max(0, int(sound.start / STEP_SECONDS) - 1)
        end = int(np.ceil(sound.end / STEP_SECONDS)) + 1
        if sound.name in MOUTH_OF and MOUTH_OF[sound.name] in mouths[first:end]:
            shown.add(index)
    return shown


def _take_back(case: Case, mouths: Sequence[str]) -> list[str]:
    """The mouths without the new ones that fit worse than those before, unless one hides a sound that must be seen."""
    kept = list(mouths)
    for step in range(len(kept)):
        before = case.now[step]
        if kept[step] == before or step * MOMENTS_PER_STEP >= len(case.probability):
            continue
        fits_before = fit_of(before, case.probability, step)
        fits_now = fit_of(kept[step], case.probability, step)
        if fits_before <= fits_now + TAKE_BACK_BY:
            continue
        lips_meet = during(case.probability, step).mean(0)[places_of(LIPS_MEET)].sum()
        hummed = before == CLOSED and lips_meet > HUMMED
        if fits_now >= FITS_ENOUGH and not hummed:
            continue
        trial = [*kept[:step], before, *kept[step + 1:]]
        # what must be seen is taken from the script here, also where other words are spoken
        if _shown(case.fitted, kept) <= _shown(case.fitted, trial):
            kept = trial
    return kept


# ---------------------------------------------------------------- the whole face

def _read_otherwise(character: Character) -> dict[str, list[Otherwise]]:
    """heard_otherwise.json, and that of the face whose lines are shared."""
    shared = _read_otherwise(character.shares_script_of) if character.shares_script_of else {}
    contents = read_json(character.workspace_folder / "heard_otherwise.json")
    return {**shared, **{line_id: [Otherwise(*row) for row in rows] for line_id, rows in contents.items()}}


def _with_heard(sounds: Sequence[Sound], heard: Sequence[Otherwise]) -> list[Sound]:
    """The fitted sounds with those of heard_otherwise.json in their places."""
    result = list(sounds)
    for start, end, spoken, _ in heard:
        if spoken is None:
            continue
        instead = [Sound(*sound, word=0) for sound in spoken]

        def is_known(sound: Sound, others: Sequence[Sound]) -> bool:
            """Whether this sound is one of the others too."""
            return any(
                abs(sound.start - other.start) < SAME_START_SECONDS and sound.name == other.name for other in others
            )

        kept = [s for s in result if s.start >= end or s.end <= start or is_known(s, instead)]
        result = sorted(kept + [sound for sound in instead if not is_known(sound, result)])
    return result


def _case_of(
    line: Line, script: Script, fitted: list[Sound], heard: Sequence[Otherwise], probability: np.ndarray
) -> Case:
    """Works out the mouths of a line, old and new."""
    sounds = _with_heard(fitted, heard)
    loudness = step_loudness(line.samples, int((line.seconds + SECONDS_AFTER_LINE) / STEP_SECONDS))
    moods = make_plan(line, script, loudness).moods
    approved = script.sounds_of(line.id)
    return Case(
        line,
        fitted,
        sounds,
        loudness,
        [mood == LAUGH for mood in moods],
        probability,
        mouths_of(approved, loudness, moods, script),
        mouths_of(sounds, loudness, moods, script, holds_glides=True),
        mouths_of(approved, loudness, moods, script, holds_glides=True),
    )


def _drawings(start: float, end: float) -> tuple[int, int]:
    """The drawings that a stretch of time touches."""
    return int(start / STEP_SECONDS), int(np.ceil(end / STEP_SECONDS))


def _shared_places(character: Character) -> dict[str, list[Wrong]]:
    """Where the face whose lines are shared was repaired."""
    if character.shares_script_of is None:
        return {}
    other = character.shares_script_of
    contents = read_json(work_files.existing(work_files.repairs_file(other), f"repair {other.name}"))
    return {
        line_id: [Wrong(first, end, Reason(reason)) for first, end, reason in rows]
        for line_id, rows in contents.items()
    }


def _aligned_sounds(character: Character) -> dict[str, list[Sound]]:
    """What `align` found; for shared lines, what it found for the face they are shared with."""
    aligned = work_files.aligned_sounds(character)
    if character.shares_script_of:
        aligned.update(work_files.aligned_sounds(character.shares_script_of))
    return aligned


def _changes(now: Sequence[str], mouths: Sequence[str]) -> list[BetterLips]:
    """The rows of drawings that differ."""
    differs = [before != after for before, after in zip(now, mouths)]
    return [BetterLips(run.start, mouths[run.start:run.stop]) for run in runs_of(differs)]


def _places(case: Case, heard: Sequence[Otherwise]) -> list[Wrong]:
    """All drawings of a line that have to be replaced."""
    places = _find_wrong(case)
    places += [Wrong(*_drawings(place.start, place.end), Reason.BY_HAND) for place in heard]
    return places + _find_early_shut(case, places)


class Repairs(NamedTuple):
    """What is wrong in the lines of a face and what replaces it, by line id."""

    places: dict[str, list[Wrong]]
    better_lips: dict[str, list[BetterLips]]


def find_repairs(character: Character) -> Repairs:
    """Looks through all lines of a face."""
    script = read_script(character)
    likely = work_files.Likely(character)
    aligned = _aligned_sounds(character)
    otherwise = _read_otherwise(character)
    shared_places = _shared_places(character)
    shared_ids = set(read_script(character.shares_script_of).sounds) if character.shares_script_of else set()
    repairs = Repairs({}, {})
    for line in read_lines(character):
        is_shared = line.id in shared_ids
        if not line.text.strip() or (is_shared and line.id not in shared_places):
            continue
        heard = otherwise.get(line.id, ())
        fitted = trim_closures(line, aligned[line.id])
        case = _case_of(line, script, fitted, heard, likely.probability(line.id))
        found = shared_places[line.id] if is_shared else _places(case, heard)
        if not found:
            continue
        repairs.places[line.id] = found
        changes = _changes(case.now, _take_back(case, _replace(case, found)))
        if changes:
            repairs.better_lips[line.id] = changes
    return repairs


def repair(character: Character) -> None:
    """Writes the face's better_lips.json, and the reasons into repairs_<face>.json."""
    places, better = find_repairs(character)
    write_json(work_files.repairs_file(character), places)
    path = character.data_folder / "better_lips.json"
    write_json(path, better)
    drawings = sum(len(mouths) for changes in better.values() for _, mouths in changes)
    print(f"{path}: {len(better)} lines, {drawings} drawings")
