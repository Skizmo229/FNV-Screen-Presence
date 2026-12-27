# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Takes and news: when a line needs a new verdict."""
from __future__ import annotations

import unittest

from review_lines import ReviewFolders, review_line
from screenpresence.json_files import read_json, write_json
from screenpresence.review import takes
from screenpresence.review.page_data import CHANGED, NEW
from screenpresence.review.takes import Judged, Take


class Takes(ReviewFolders):
    """takes.py."""

    def test_a_line_that_is_acted_the_same_keeps_its_take(self) -> None:
        """Also if the take began when acting was measured in another way."""
        known = {"a_1": Take("first", "now"), "b_1": Take("old", "old")}
        renewed = takes.renewed_takes(known, {"a_1": "now", "b_1": "other", "c_1": "new"})
        self.assertEqual(renewed["a_1"], Take("first", "now"))
        self.assertEqual(renewed["b_1"], Take("other", "other"))
        self.assertEqual(renewed["c_1"], Take("new", "new"))

    def test_takes_are_remembered(self) -> None:
        """They come back as they were."""
        self.assertEqual(takes.read_takes("jane"), {})
        takes.write_takes("jane", {"a_1": Take("first", "now")})
        self.assertEqual(takes.read_takes("jane"), {"a_1": Take("first", "now")})

    def test_news(self) -> None:
        """Another take is new, another film of the same take has only changed."""
        judged = {"a_1": Judged("take", "film")}
        for line, take, version, news in (
            ("a_1", "take", "film", ""),
            ("a_1", "take", "better film", CHANGED),
            ("a_1", "other take", "film", NEW),
            ("b_1", "take", "film", NEW),
        ):
            with self.subTest(line=line, take=take, version=version):
                self.assertEqual(takes.news_of(line, take, version, judged), news)

    def test_nothing_is_new_the_first_time(self) -> None:
        """Else every line would have the mark."""
        self.assertEqual(takes.news_of("a_1", "take", "film", {}), "")

    def test_what_was_judged_is_remembered(self) -> None:
        """Lines that weren't judged this time keep what is known about them."""
        takes.remember_judged("jane", [review_line(1), review_line(2)])
        takes.remember_judged("jane", [review_line(2, take="other")])
        judged = takes.read_judged("jane")
        self.assertEqual(judged["1_1"], Judged("take1", "film1"))
        self.assertEqual(judged["2_1"], Judged("other", "film1"))


class Files(ReviewFolders):
    """json_files.py."""

    def test_one_line_for_each_entry(self) -> None:
        """So that two versions of a file can be compared by eye."""
        path = self.memory / "jane" / "takes.json"
        write_json(path, {"a_1": "one", "b_1": ["two", 2]})
        self.assertEqual(path.read_text(encoding="utf-8"), '{\n"a_1": "one",\n"b_1": ["two", 2]\n}\n')
        write_json(path, {})
        self.assertEqual(read_json(path), {})
        self.assertEqual([found.name for found in path.parent.iterdir()], ["takes.json"])


if __name__ == "__main__":
    unittest.main()
