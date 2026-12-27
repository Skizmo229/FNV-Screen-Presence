# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Taking the verdicts of a page over."""
from __future__ import annotations

import json
import unittest
from collections.abc import Sequence

from review_lines import ReviewFolders, made_up_pair, review_line
from screenpresence.packaging import NotReady
from screenpresence.review import approve, takes
from screenpresence.review.notes import parse_notes
from screenpresence.review.page_data import Remake, ReviewLine, lines_json
from screenpresence.review.takes import Take


class Approve(ReviewFolders):
    """approve.py."""

    def approve(self, who: str, lines: Sequence[ReviewLine], notes: dict[str, dict], general: str = "") -> str:
        """Runs the step for a page with these lines and notes; what it said."""
        self.write(self.sites / who / "lines.json", lines_json(lines).encode())
        contents = {"notes": notes, "rounds": {"all": {"text": general}}}
        self.write(self.memory / who / "notes.json", json.dumps(contents).encode())
        approve.approve(who)
        return self.printed.getvalue()

    def approved(self, path: str) -> dict:
        """The approved lines in a file of the workspace."""
        return json.loads((self.memory.parent / path).read_text(encoding="utf-8"))

    def test_only_right_lines_are_approved(self) -> None:
        """With how they are acted, which the export compares."""
        takes.write_takes("jane", {f"{number}_1": Take(f"take{number}", f"acting{number}") for number in (1, 2, 3, 4)})
        self.write(self.memory.parent / "faces" / "jane" / "approved.json", b'{"9_1": "before"}')
        said = self.approve(
            "jane",
            [review_line(number) for number in (1, 2, 3, 4)],
            {
                "1_1@take1": {"choice": "good", "text": ""},
                "2_1@take2": {"choice": "minor", "text": "a bit late"},
                "3_1@take3": {"choice": "fix", "text": "eyes shut\ntoo long"},
                "4_1@take_before": {"choice": "good", "text": ""},
            },
            general="Nice.",
        )
        self.assertEqual(self.approved("faces/jane/approved.json"), {"9_1": "before", "1_1": "acting1"})
        for expected in ("1 of 4 lines are right", "a bit late", "too long", "not judged yet: 1 (4)", "Nice."):
            self.assertIn(expected, said)
        self.assertEqual(set(takes.read_judged("jane")), {"1_1", "2_1", "3_1"})

    def test_a_take_that_was_not_watched(self) -> None:
        """The acting has changed since the page was made: nobody has seen how it is now."""
        takes.write_takes("jane", {"1_1": Take("newer", "newer")})
        self.approve("jane", [review_line(1)], {"1_1@take1": {"choice": "good"}})
        self.assertEqual(self.approved("faces/jane/approved.json"), {})

    def test_the_same_words_again(self) -> None:
        """They follow the verdict on the first recording, but only if it is right and they have none of their own."""
        lines = [review_line(1), review_line(2, same_as="1_1"), review_line(3, same_as="1_1")]
        for choice, right, not_judged in (("good", [1, 2], []), ("minor", [], [2])):
            notes = parse_notes({"notes": {"1_1@take1": {"choice": choice}, "3_1@take3": {"choice": "fix"}}})
            verdicts = approve.sort_by_verdict(lines, notes)
            with self.subTest(choice=choice):
                self.assertEqual([line.number for line in verdicts.right], right)
                self.assertEqual([line.number for line in verdicts.not_judged], not_judged)
                self.assertEqual([line.number for line in verdicts.needs_fix], [3])

    def test_two_versions(self) -> None:
        """Only the one that is in the face file now can be approved."""
        lines = [review_line(1, pair=made_up_pair("second")), review_line(2, pair=made_up_pair("first"))]
        notes = {f"{number}_1@take{number}-mark": {"choice": "good", "version": "second"} for number in (1, 2)}
        verdicts = approve.sort_by_verdict(lines, parse_notes({"notes": notes}))
        self.assertEqual([line.number for line in verdicts.right], [1])
        self.assertEqual([line.number for line in verdicts.other_version], [2])

    def test_mr_house(self) -> None:
        """His takes are remembered, and what can go into the game and what a fix costs is said."""
        speech = Remake("001", 2, 7)
        lines = [review_line(1), review_line(2, in_game=True)]
        lines += [review_line(number, remake=speech) for number in (3, 4)]
        said = self.approve("house", lines, {
            "1_1@take1": {"choice": "minor"}, "2_1@take2": {"choice": "good"},
            "3_1@take3": {"choice": "fix"}, "4_1@take4": {"choice": "fix"},
        })
        self.assertEqual(self.approved("review/house/approved.json"), {"2_1": "take2"})
        self.assertRegex(said, r"into the game's: 1_1\n")
        self.assertIn("making 1 speech again takes about 7 credits", said)

    def test_without_a_page(self) -> None:
        """It says what to do."""
        with self.assertRaisesRegex(NotReady, "review make jane"):
            approve.approve("jane")


if __name__ == "__main__":
    unittest.main()
