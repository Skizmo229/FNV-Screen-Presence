# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""How the trailer is cut: which takes, where each shot goes, and how the sounds come together. Needs no recordings."""
from __future__ import annotations

import tempfile
import unittest
from dataclasses import replace
from pathlib import Path
from unittest import mock

import numpy as np

from screenpresence.filming import PICTURES_PER_SECOND, film, take_check, takes, trailer_plan, trailer_sound
from screenpresence.filming.shots import SHOT_BY_NAME, Shot
from screenpresence.filming.takes import HeardVoice, Take
from screenpresence.filming.trailer_plan import SOUND_DELAY_S, TEAR, plan
from screenpresence.filming.trailer_sound import RATE, Sound
from screenpresence.filming.voices import name_of


def take_of(shot: Shot, first_word_s: float = 2.0, number: int = 1, good: bool = True, folder: Path = Path()) -> Take:
    """A take in which every line is two seconds long, with a second between them."""
    heard = tuple(
        HeardVoice(name_of(line.voice), first_word_s + 3 * index, 2.0, 0.9) for index, line in enumerate(shot.lines)
    )
    return Take(takes.take_file(folder, shot.name, number), shot.name, good, 0.0, 1, heard, (), 9.0, ())


class Plan(unittest.TestCase):
    """trailer_plan.py."""

    def test_one_after_the_other(self) -> None:
        """The first begins at 0; between two there is a tear."""
        chosen = [(SHOT_BY_NAME[name], take_of(SHOT_BY_NAME[name])) for name in ("cop", "hat", "mug1")]
        planned = plan(chosen)
        self.assertEqual(planned[0].first_frame, 0)
        for before, after in zip(planned, planned[1:]):
            self.assertEqual(after.first_frame, before.first_frame + before.frames + TEAR)
        self.assertEqual([shot.is_first for shot in planned], [True, False, False])

    def test_the_cuts_lie_at_the_voices(self) -> None:
        """So much before the first word, so much after the last."""
        shot = SHOT_BY_NAME["hat"]
        planned = plan([(shot, take_of(shot, 2.0))])[0]
        self.assertAlmostEqual(planned.begin_s, 2.0 - shot.cut.before_s)
        last_word_ends_s = 2.0 + 3 + 2
        self.assertAlmostEqual(planned.begin_s + planned.seconds, last_word_ends_s + shot.cut.after_s, delta=0.01)
        self.assertAlmostEqual(planned.picture_begin_s, planned.begin_s - SOUND_DELAY_S)
        self.assertAlmostEqual(
            planned.last_picture.second - planned.first_picture.second, (planned.frames - 1) / PICTURES_PER_SECOND
        )

    def test_a_voice_right_at_the_start(self) -> None:
        """The cut can't begin before the recording."""
        shot = SHOT_BY_NAME["cop"]
        planned = plan([(shot, take_of(shot, 0.1))])[0]
        self.assertEqual(planned.begin_s, SOUND_DELAY_S)
        self.assertEqual(planned.picture_begin_s, 0)

    def test_speech(self) -> None:
        """Where the voices are in the trailer: the music gets out of their way."""
        chosen = [(SHOT_BY_NAME[name], take_of(SHOT_BY_NAME[name])) for name in ("cop", "hat")]
        second = plan(chosen)[1]
        spans = second.speech()
        self.assertEqual(len(spans), 2)
        self.assertAlmostEqual(spans[0].begin_s, second.starts_s + second.shot.cut.before_s)
        self.assertAlmostEqual(spans[1].end_s - spans[0].begin_s, 5.0)

    def test_filters(self) -> None:
        """Only the first shot comes out of the dark, and only one gets lighter."""
        cop, red, mug = (SHOT_BY_NAME[name] for name in ("cop", "red", "mug1"))
        planned = plan([(cop, take_of(cop)), (red, take_of(red)), (mug, take_of(mug))])
        self.assertEqual(planned[0].filters(), trailer_plan.FROM_BLACK)
        self.assertIn("eval=frame", planned[1].filters())
        self.assertEqual(planned[2].filters(), mug.cut.grade)


class Choosing(unittest.TestCase):
    """takes.py."""

    def setUp(self) -> None:
        """Four takes of a shot: the last one is bad, and in the one before somebody says another line."""
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.shot = SHOT_BY_NAME["cop"]
        self.takes = [take_of(self.shot, number=number, folder=self.folder) for number in range(1, 5)]
        other_line = (replace(self.takes[2].voices[0], voice="another"),)
        self.takes[2] = replace(self.takes[2], voices=other_line)
        self.takes[3] = replace(self.takes[3], good=False)
        for take in self.takes:
            take.write()

    def chosen(self, numbers: dict[str, int]) -> Take:
        """The take that the trailer gets."""
        return takes.choose_takes(self.folder, numbers, [self.shot])[0][1]

    def test_the_newest_good_one(self) -> None:
        """It comes out of its file as it went in."""
        self.assertEqual(self.chosen({}), self.takes[1])

    def test_a_number(self) -> None:
        """Then it may also be a bad one."""
        self.assertEqual(self.chosen({"cop": 1}), self.takes[0])
        self.assertEqual(self.chosen({"cop": 4}), self.takes[3])

    def test_none(self) -> None:
        """The trailer can't be made."""
        with self.assertRaisesRegex(SystemExit, "no good take of cop"):
            self.chosen({"cop": 7})

    def test_the_next_number(self) -> None:
        """One more than the last recording has."""
        self.assertEqual(takes.next_number(self.folder, "cop"), 1)
        takes.take_file(self.folder, "cop", 11).touch()
        self.assertEqual(takes.next_number(self.folder, "cop"), 12)
        self.assertEqual(takes.next_number(self.folder, "vic"), 1)


class Trying(unittest.TestCase):
    """film.py: a shot is filmed again until it is good."""

    def setUp(self) -> None:
        """A folder for the notes of the takes, and somebody who films."""
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.shot = SHOT_BY_NAME["cop"]
        self.crew = film.FilmCrew(mock.Mock(), mock.Mock())

    def film(self, *results: tuple[bool, float | None]) -> tuple[bool, list[int]]:
        """Films with these results, (good, repeated pictures); whether it was good, and which takes count as good."""
        attempts = []
        for number, (good, repeated) in enumerate(results, 1):
            take = take_of(self.shot, number=number, good=good, folder=self.folder)
            take.write()
            attempts.append(film.Attempt(take, repeated))
        with mock.patch.object(self.crew, "_film_once", side_effect=attempts) as film_once:
            was_good = self.crew._film_until_good(self.shot, {})
        self.tries = film_once.call_count
        notes = sorted(self.folder.glob("*.json"))
        return was_good, [number for number, file in enumerate(notes, 1) if takes.read_take(file).good]

    def test_the_first_is_good(self) -> None:
        """Then that is all."""
        self.assertEqual(self.film((True, 0.0)), (True, [1]))
        self.assertEqual(self.tries, 1)

    def test_none_is_good(self) -> None:
        """The one that stutters least counts, but never one in which something is missing."""
        self.assertEqual(self.film((False, 0.05), (False, None), (False, 0.02)), (False, [3]))
        self.assertEqual(self.tries, film.TRIES)

    def test_nothing_is_complete(self) -> None:
        """Then there is no take."""
        self.assertEqual(self.film((False, None), (False, None), (False, None)), (False, []))


class Stuttering(unittest.TestCase):
    """take_check.py."""

    def pictures(self, count: int = 200) -> np.ndarray:
        """A film in which everything moves."""
        return np.random.default_rng(1).integers(20, 200, (count, 400), np.uint8)

    def test_a_smooth_film(self) -> None:
        """No picture comes twice."""
        found = take_check.stutter_of(self.pictures())
        self.assertEqual(found, (0.0, 1))
        self.assertTrue(found.is_smooth())

    def test_a_hang(self) -> None:
        """The same picture four times in a row."""
        pictures = self.pictures()
        pictures[101:104] = pictures[100]
        found = take_check.stutter_of(pictures)
        self.assertEqual(found.longest_hang, 4)
        self.assertAlmostEqual(found.repeated, 3 / 199)
        self.assertFalse(found.is_smooth())

    def test_a_film_in_which_nothing_moves(self) -> None:
        """That is no stutter."""
        still = np.full((100, 400), 80, np.uint8)
        self.assertEqual(take_check.stutter_of(still).repeated, 0)


class SomebodyElse(unittest.TestCase):
    """take_check.hears_somebody_else."""

    HEARD = (HeardVoice("a_line_1", 2.0, 3.0, 0.9),)
    HZ = 1000

    def hears(self, *noises: tuple[float, float]) -> bool:
        """noises: from when to when something else can be heard in a recording of 7 s, with a line from 2 s to 5 s."""
        sound = np.full(7 * self.HZ, 0.001)
        for begin_s, end_s in ((2.0, 5.0), *noises):
            sound[round(begin_s * self.HZ):round(end_s * self.HZ)] = 0.1
        return take_check.hears_somebody_else(sound, self.HEARD, self.HZ)

    def test_only_the_line(self) -> None:
        """It isn't somebody else, not even while it fades."""
        self.assertFalse(self.hears())
        self.assertFalse(self.hears((5.0, 5.1)))

    def test_beside_the_line(self) -> None:
        """Right before it or after it."""
        self.assertTrue(self.hears((1.5, 1.7)))
        self.assertTrue(self.hears((5.3, 5.6)))

    def test_far_from_the_line(self) -> None:
        """That isn't in the trailer."""
        self.assertFalse(self.hears((0.2, 0.6), (6.4, 6.6)))


class Mixing(unittest.TestCase):
    """trailer_sound.py."""

    def test_sounds_at_their_times(self) -> None:
        """They are added where they overlap; what is before the beginning or after the end is cut off."""
        second = np.ones((RATE, 2))
        mixed = trailer_sound.mix([Sound(-0.5, second), Sound(0.25, second), Sound(1.5, second)], 2.0)
        self.assertEqual(len(mixed), 2 * RATE)
        moments = {0.1: 1, 0.3: 2, 0.6: 1, 1.3: 0, 1.9: 1}
        for moment, height in moments.items():
            self.assertEqual(mixed[int(moment * RATE), 0], height, moment)

    def test_fades(self) -> None:
        """Soft at both ends, untouched between them, and the original stays."""
        sound = np.ones((RATE, 2))
        faded = trailer_sound.with_fades(sound, 0.1, 0.2)
        self.assertEqual(faded[0, 0], 0)
        self.assertEqual(faded[-1, 0], 0)
        self.assertEqual(faded[RATE // 2, 0], 1)
        self.assertEqual(sound[0, 0], 1)

    def test_rounded_peaks(self) -> None:
        """What is loud gets softer, but stays louder than the rest; nothing is cut off."""
        sound = np.array([[-2.0, -0.8], [0.5, 0.7], [0.8, 2.0]])
        rounded = trailer_sound.with_rounded_peaks(sound)
        self.assertEqual(rounded[1, 0], 0.5)
        self.assertLess(np.abs(rounded).max(), trailer_sound.ROUNDED_FROM + trailer_sound.ROUNDED_OVER)
        self.assertGreater(rounded[2, 1], rounded[2, 0])
        self.assertAlmostEqual(rounded[0, 0], -rounded[2, 1])


if __name__ == "__main__":
    unittest.main()
