# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""How the review page writes places and wishes into a note: page/js/note_text.js, run by Node.js if there is one."""
from __future__ import annotations

import json
import shutil
import subprocess
import unittest
from typing import Any

from screenpresence.review.site import PAGE_FILES

NODE = shutil.which("node")
MODULE = PAGE_FILES / "js" / "note_text.js"
ANSWER_CALLS = """
import { readFileSync } from "node:fs";
import { createInterface } from "node:readline";
const module = await import("data:text/javascript," + encodeURIComponent(readFileSync(process.argv[1], "utf8")));
for await (const call of createInterface({ input: process.stdin })) {
    const [name, ...values] = JSON.parse(call);
    console.log(JSON.stringify(module[name](...values) ?? null));
}
"""

LINE = {
    "words": [[0.5, "\u201cOne,"], [1.0, "two"], [1.5, "three!"], [2.0, "four."]],
    "voice_ends_s": 2.6,
    "seconds": 3.8,
}
WAITING_LINE = LINE | {"waits_from_s": 3.0, "seconds": 9.0}
MOODS, FLAWS = ["happy", "sad"], ["stares", "lips off"]


@unittest.skipUnless(NODE, "Node.js isn't installed")
class NoteText(unittest.TestCase):
    """note_text.js. One Node.js answers all calls, because it takes a while to start."""

    @classmethod
    def setUpClass(cls) -> None:
        cls.node = subprocess.Popen(
            [NODE, "--input-type=module", "-e", ANSWER_CALLS, str(MODULE)],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8",
        )

    @classmethod
    def tearDownClass(cls) -> None:
        cls.node.communicate()

    def call(self, name: str, *values: Any) -> Any:
        """What a function of the module returns."""
        self.node.stdin.write(json.dumps([name, *values]) + "\n")
        self.node.stdin.flush()
        return json.loads(self.node.stdout.readline())

    def test_a_moment_has_its_word(self) -> None:
        """A word counts from a little before it starts; its punctuation is left out."""
        self.assertEqual(self.call("momentLabel", LINE, 0.98), '1.0s "two": ')
        self.assertEqual(self.call("momentLabel", LINE, 0.6), '0.6s "One": ')
        self.assertEqual(self.call("momentLabel", LINE, 0.1), "0.1s: ")

    def test_a_moment_after_the_voice(self) -> None:
        """There he waits, or the line is just over."""
        self.assertEqual(self.call("momentLabel", LINE, 3.0), "3.0s (after the voice): ")
        self.assertEqual(self.call("momentLabel", WAITING_LINE, 5.0), "5.0s (waiting): ")

    def test_selected_words(self) -> None:
        """They are named with the time from the first to the end of the last."""
        self.assertEqual(self.call("stretchLabel", LINE, [1, 2]), '1.0-2.0s "two three": ')
        self.assertEqual(self.call("stretchLabel", LINE, [2, 3]), '1.5-2.6s "three! four": ')

    def test_many_selected_words_are_shortened(self) -> None:
        """Three at each end are enough to find them."""
        line = {"words": [[number, f"w{number}"] for number in range(10)], "voice_ends_s": 10, "seconds": 11}
        self.assertEqual(self.call("selectedWords", line, [0, 8]), "w0 w1 w2 ... w6 w7 w8")

    def test_the_place_of_a_wish(self) -> None:
        """The selected words, else the moment, else the whole line."""
        whole = "Whole line: "
        for line, seconds, selection, label in (
            (LINE, 1.0, [1, 2], '1.0-2.0s "two three": '),
            (LINE, 1.0, [0, 3], whole),
            (LINE, 1.1, None, '1.1s "two": '),
            (LINE, 0.0, None, whole),
            (LINE, 3.0, None, whole),
            (WAITING_LINE, 5.0, None, "5.0s (waiting): "),
        ):
            with self.subTest(seconds=seconds, selection=selection):
                self.assertEqual(self.call("placeOf", line, seconds, selection)["label"], label)

    def test_a_mood_is_put_in_and_taken_out(self) -> None:
        """What somebody wrote stays."""
        label = '1.0s "two": '
        text = self.call("withWish", "Too fast.\n", label, "happy", MOODS, FLAWS)
        self.assertEqual(text, 'Too fast.\n1.0s "two": happy')
        self.assertEqual(self.call("withWish", text, label, "happy", MOODS, FLAWS), "Too fast.")

    def test_one_mood_but_several_flaws(self) -> None:
        """Another mood replaces the first one of this place, a flaw doesn't."""
        label = "Whole line: "
        text = ""
        for wish in ("happy", "stares", "sad", "lips off"):
            text = self.call("withWish", text, label, wish, MOODS, FLAWS)
        self.assertEqual(text, "Whole line: sad\nWhole line: stares\nWhole line: lips off")

    def test_a_noted_moment_waits_for_its_mood(self) -> None:
        """A place without anything behind it gets the wish."""
        label = '1.0s "two": '
        text = self.call("withPlace", "First.", label)
        self.assertEqual(text, "First.\n" + label)
        self.assertEqual(self.call("withWish", text, label, "sad", MOODS, FLAWS), 'First.\n1.0s "two": sad')

    def test_a_remark_is_no_wish(self) -> None:
        """A row in which somebody wrote words of their own is left alone."""
        text = "Whole line: happy, but slower"
        self.assertEqual(self.call("wishesAt", text, "Whole line: ", MOODS + FLAWS), [])
        changed = self.call("withWish", text, "Whole line: ", "sad", MOODS, FLAWS)
        self.assertEqual(changed, text + "\nWhole line: sad")


if __name__ == "__main__":
    unittest.main()
