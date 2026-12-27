# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Two versions of a line: reading them out of the face files, and finding where they differ."""
from __future__ import annotations

import unittest
from unittest import mock

import numpy as np

from review_lines import ReviewFolders
from screenpresence.faces.acting.lines import Line
from screenpresence.faces.export.lines import COUNT, LINE, STEP
from screenpresence.review import pairs
from screenpresence.review.face_file_lines import FaceFile, different_steps
from screenpresence.review.page_data import Stretch, WordStart


def step(mouth: int = 0, eyes: int = 0, brow: int = 0, head: float = 0.0) -> bytes:
    """A step as a face file has it."""
    return STEP.pack(mouth, eyes, brow, 0, 0, 0, 0, head, 0.0, 0.0)


def face_file(drawings: bytes, lines: dict[str, list[bytes]]) -> bytes:
    """A made-up face file."""
    packed = [LINE.pack(name.encode(), 1.0, len(steps)) + b"".join(steps) for name, steps in lines.items()]
    return drawings + COUNT.pack(len(packed)) + b"".join(packed)


class TwoVersions(ReviewFolders):
    """face_file_lines.py and pairs.py."""

    def read(self, name: str, drawings: bytes, lines: dict[str, list[bytes]]) -> FaceFile:
        """Writes a face file and reads it."""
        path = self.write(self.folder / name, face_file(drawings, lines))
        return FaceFile(path, ["greeting_00000a_1", "topic_00000b_1", "topic_00000c_1"])

    def lines(self) -> list[Line]:
        """The lines that it can have."""
        return [
            Line(name, name.split("_", 1)[1], "", 1.0, b"", np.zeros(0), None)
            for name in ("greeting_00000a_1", "topic_00000b_1", "topic_00000c_1")
        ]

    def test_reading_a_face_file(self) -> None:
        """The lines are found behind drawings of any length."""
        lines = {"greeting_00000a_1": [step(1), step(2)], "topic_00000b_1": [step()]}
        found = self.read("one.dat", b"drawing" * 9, lines)
        self.assertEqual(found.steps("greeting_00000a_1"), step(1) + step(2))
        self.assertIn("topic_00000b_1", found)
        self.assertNotIn("topic_00000c_1", found)

    def test_only_lines_that_differ_are_compared(self) -> None:
        """A line that the older file doesn't have has nothing to be compared with."""
        older = self.read("old.dat", b"same", {"greeting_00000a_1": [step()], "topic_00000b_1": [step(1)]})
        now = self.read(
            "new.dat", b"same", {"greeting_00000a_1": [step()], "topic_00000b_1": [step(2)], "topic_00000c_1": [step()]}
        )
        found = pairs.before_and_now(self.lines(), older, now)
        self.assertEqual(list(found), ["00000b_1"])
        self.assertEqual(found["00000b_1"].current, pairs.SECOND)

    def test_other_drawings_concern_every_line(self) -> None:
        """They are seen everywhere."""
        older = self.read("old.dat", b"old drawings", {"greeting_00000a_1": [step()]})
        now = self.read("new.dat", b"new ones", {"greeting_00000a_1": [step()]})
        self.assertEqual(list(pairs.before_and_now(self.lines(), older, now)), ["00000a_1"])

    def test_what_differs(self) -> None:
        """Every aspect of a step has its own bytes."""
        before = step() + step(1) + step() + step(eyes=2, head=1.5)
        now = step() + step(3) + step(brow=-4) + step()
        self.assertEqual(different_steps(before, now), {1: {"mouth"}, 2: {"brows"}, 3: {"eyes", "head"}})
        self.assertEqual(different_steps(step(), step() + step()), {1: {"mouth", "eyes", "brows", "head"}})

    def test_changes_that_are_close_are_looped_together(self) -> None:
        """With some time around them, but not beyond the film."""
        changes = [Stretch(0.5, 0.6), Stretch(1.2, 1.3), Stretch(3.0, 3.5)]
        self.assertEqual(pairs.loops_around(changes, 4.0), [Stretch(0.0, 2.0), Stretch(2.3, 3.98)])

    def test_describing_a_pair(self) -> None:
        """Steps in a row are one change; times count from the start of the film."""
        name = "greeting_00000a_1"
        older = self.read("old.dat", b"same", {name: [step(), step(1), step(1), step()]})
        now = self.read("new.dat", b"same", {name: [step(), step(2), step(2), step()]})
        line = self.lines()[0]
        versions = pairs.before_and_now([line], older, now)[line.id]
        character = mock.Mock()
        character.name = "nobody"
        pair = pairs.describe_pair(character, line, versions, 2.2, (WordStart(0.5, "Hey,"),), (0.1, 0.2, 0.3))
        self.assertEqual(pair.changes, (Stretch(0.56, 0.72),))
        self.assertEqual(pair.remarks, ("mouth: 2 drawings",))
        self.assertEqual((pair.first, pair.second, pair.current), ("Before", "Now", "second"))

    def test_words_during_a_change(self) -> None:
        """Without their punctuation."""
        words = [WordStart(0.5, "One,"), WordStart(1.0, "two"), WordStart(1.5, "..."), WordStart(1.6, "three!")]
        self.assertEqual(pairs.words_during(words, 2.0, Stretch(0.9, 1.7)), ["One", "two", "three"])
        self.assertEqual(pairs.words_during(words, 2.0, Stretch(1.0, 1.5)), ["two"])


if __name__ == "__main__":
    unittest.main()
