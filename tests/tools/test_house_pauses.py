# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The moments at which Mr. House may rest between two sentences."""
from __future__ import annotations

import unittest

import numpy as np

from screenpresence.house.pauses import Line, quiet_moment


class QuietMoment(unittest.TestCase):
    """quiet_moment, for the last ten pictures of a clip: 0.4 s, and his voice ends in the middle."""

    LINE = Line("a_1_1", 2.0, "a_1_2")
    FIRST_OF_NEXT = 10
    SECONDS = 1.8 + np.arange(10) / 25

    def find(self, changes: dict[int, float], shut_eyes: tuple[int, ...] = ()) -> float | None:
        """changes: from which picture to the next one more happens than usual."""
        steps = np.ones(14)
        for picture, change in changes.items():
            steps[picture] = change
        open_eyes = np.full(15, 0.95)
        open_eyes[list(shut_eyes)] = 0.6
        return quiet_moment(steps, open_eyes, self.FIRST_OF_NEXT, self.SECONDS, self.LINE)

    def test_the_quietest_one_after_his_voice(self) -> None:
        """Not one before the voice is over, and not one right before the end."""
        self.assertAlmostEqual(self.find({1: 0, 2: 0, 5: 0.2, 6: 0.2, 8: 0, 9: 0}), 1.8 + 6 / 25)

    def test_not_with_shut_eyes(self) -> None:
        """He would look asleep: another moment, or none."""
        self.assertNotAlmostEqual(self.find({5: 0.2, 6: 0.2}, shut_eyes=(6,)), 1.8 + 6 / 25)
        self.assertIsNone(self.find({}, shut_eyes=(4, 5, 6, 7, 8, 9)))

    def test_only_in_one_piece_of_footage(self) -> None:
        """If the next clip begins with quite another picture, he can't glide into it."""
        self.assertIsNone(self.find({9: 12}))


if __name__ == "__main__":
    unittest.main()
