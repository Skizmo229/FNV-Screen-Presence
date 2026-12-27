# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""What the pages say about the lines, as far as that needs no game: words and their times, tabs, cues, numbers."""
from __future__ import annotations

import dataclasses
import unittest

from review_lines import ReviewFolders, review_line
from screenpresence.faces.acting.script import Script, parse_directions
from screenpresence.faces.characters.jane import JANE
from screenpresence.fnv.dialogue import Quest, Topic
from screenpresence.house.script import ScriptLine
from screenpresence.house.tables import CutLine
from screenpresence.review import drawn_lines, house_lines, house_takes, house_words
from screenpresence.review.house_films import ClipFilm
from screenpresence.review.house_words import HeardStart
from screenpresence.review.occasions import DRAWN_FACES, house, yes_man
from screenpresence.review.page_data import LaneMark, Remake


def script_line(**changes: object) -> ScriptLine:
    """A line of Mr. House's script."""
    values = {field.name: "" for field in dataclasses.fields(ScriptLine)}
    return ScriptLine(**(values | {"duration_s": 2.0, "emotion_value": None} | changes))


class Words(unittest.TestCase):
    """drawn_lines.py: the words of a line and their moments."""

    def test_words_that_the_acting_counts(self) -> None:
        """It splits at hyphens, and leaves out what has no letters."""
        counts = {"two": 1, "Lucky-38": 2, "--": 0, "well...no": 2, "...": 0}
        self.assertEqual({word: drawn_lines.spoken_parts(word) for word in counts}, counts)

    def test_every_word_has_a_moment(self) -> None:
        """Counted from the start of the film; the last ones share a time if there are too few."""
        words = drawn_lines.words_of("One-two - three four", [0.0, 0.5, 1.0])
        expected = [(0.48, "One-two"), (1.48, "-"), (1.48, "three"), (1.48, "four")]
        self.assertEqual([tuple(word) for word in words], expected)

    def test_a_noise_has_no_times(self) -> None:
        """Its description starts with the voice."""
        self.assertEqual([word.seconds for word in drawn_lines.words_of("(breaks down)", [])], [0.48, 0.48])


class Repeats(unittest.TestCase):
    """Lines with the words of another one."""

    def link(self, second_text: str, second_moods: str) -> str | None:
        """Whether the second line follows the first."""
        directions = {
            "1_1": parse_directions("happy", JANE), "2_1": parse_directions(second_moods, JANE)
        }
        lines = [review_line(1, text="Would you like a drink?"), review_line(2, tab="again", text=second_text)]
        linked = drawn_lines.link_repeats(lines, "again", Script(JANE, directions))
        self.assertIsNone(linked[0].same_as)
        return linked[1].same_as

    def test_the_same_words_and_moods(self) -> None:
        """Punctuation doesn't matter."""
        self.assertEqual(self.link("Would you like a drink", "happy"), "1_1")

    def test_other_moods_or_words(self) -> None:
        """Then the line has to be judged by itself."""
        self.assertIsNone(self.link("Would you like a drink?", "sorry"))
        self.assertIsNone(self.link("Would you like some cake?", "happy"))


class Occasions(unittest.TestCase):
    """review/occasions."""

    def test_tabs_exist(self) -> None:
        """Every fixed place is a tab of its page, and nothing is about a line twice."""
        for review in DRAWN_FACES.values():
            tabs = {tab.id for tab in review.page.tabs}
            self.assertEqual(len(tabs), len(review.page.tabs))
            self.assertLessEqual({review.repeats} - {""}, tabs)
        for members in (house.PIECES_OF_TAB, house.SPEECHES_OF_TAB, house.GROUPED_PIECES_OF_TAB, house.LINES_OF_TAB):
            self.assertLessEqual(set(members), {tab.id for tab in house.TABS})
            every = [member for text in members.values() for member in text.split()]
            self.assertEqual(len(every), len(set(every)))

    def test_a_shout_a_greeting_and_an_answer(self) -> None:
        """What a topic of the game tells about a line."""
        victor = DRAWN_FACES["victor"]
        quest = Quest("VFreeformGoodsprings")
        for topic, occasion in (
            (Topic(1, "AlertToCombat", "AlertToCombat"), ("shouts", "He finds an enemy")),
            (Topic(1, "GREETING", "GREETING"), ("goodsprings", "He greets you")),
            (Topic(1, "Something", "{Curious} Who are you? "), ("goodsprings", "You: Who are you?")),
            (Topic(1, "Something", "Something"), ("goodsprings", "")),
        ):
            with self.subTest(topic=topic.editor_id):
                self.assertEqual(tuple(victor.occasion_of(quest, topic)), occasion)

    def test_yes_man_s_headings(self) -> None:
        """A heading counts until the next one."""
        text = "# a remark\n1_1: happy\n# --- the plan\n2_1: happy; wink\n\n3_1: sly\n# --- shouts\n4_1: happy\n"
        self.assertEqual(yes_man.read_tabs(text), {"1_1": "hello", "2_1": "plan", "3_1": "plan", "4_1": "shouts"})

    def test_where_a_line_of_mr_house_belongs(self) -> None:
        """A single line comes before its piece, a speech before an automatic piece."""
        for arguments, tab in (
            (("1228a0_1", "g37", 1, "g01"), "sent"), (("a_1", "h29", 38, "g01"), "fled"),
            (("a_1", "h40", 38, "g01"), "boomers"), (("a_1", "h40", 1, "g19"), "who"),
        ):
            with self.subTest(arguments=arguments):
                self.assertEqual(house.tab_of(*arguments), tab)


class MrHouse(ReviewFolders):
    """house_lines.py, house_takes.py and house_words.py."""

    def test_what_a_line_answers(self) -> None:
        """The player's words without stage directions, and the writers' notes in small letters, but for names."""
        line = script_line(player_prompt="{Angry} No.", topic="topic", directions="BENNY FLED | House sighs")
        self.assertEqual(house_lines.cue_of(line), "You: No. (script note: Benny fled; House sighs)")
        self.assertEqual(house_lines.cue_of(script_line(player_prompt="GREETING", topic="GREETING")), "He speaks first")

    def test_times_of_words(self) -> None:
        """As heard where the words are the same, spread evenly between them, and never backwards."""
        heard = [HeardStart(0.4, "one"), HeardStart(1.0, "tooth"), HeardStart(1.6, "Four,")]
        self.assertEqual(house_words.word_starts("One two three four five", heard, 2.0), [0.4, 0.8, 1.2, 1.6, 1.8])
        self.assertEqual(house_words.word_starts("One two", [], 2.0), [0.67, 1.33])

    def test_a_wait_that_was_made_again_is_another_take(self) -> None:
        """Of the same video."""
        self.assertEqual(house_takes.take_name("1a2b", None), "1a2b")
        self.assertEqual(house_takes.take_name("1a2b", 3), "1a2b-wait3")

    def test_what_the_film_adds(self) -> None:
        """A long silence at the end is marked, and the voice can't end after the film."""
        line = review_line(1, voice_ends_s=2.0, lane=(LaneMark(0.0, "calm"),))
        waiting = house_lines.with_film(line, ClipFilm(self.folder, 8.0, 2.2, True))
        self.assertEqual(waiting.lane, (LaneMark(0.0, "calm"), LaneMark(2.0, "waits for you")))
        self.assertEqual((waiting.waits_from_s, waiting.in_game), (2.2, True))
        short = house_lines.with_film(line, ClipFilm(self.folder, 1.9, None, False))
        self.assertEqual((short.lane, short.voice_ends_s), ((LaneMark(0.0, "calm"),), 1.9))

    def test_making_a_speech_again(self) -> None:
        """All lines of a speech are made in one video, which has a minute for 20 credits."""

        def cut(line_id: str, start_s: float, end_s: float) -> CutLine:
            """A line in a recording."""
            return CutLine("001", line_id, "voice.ogg", start_s, end_s, end_s, "", "")

        remakes = house_lines.remakes_of([cut("A_1", 0, 10), cut("A_2", 10, 28.5), cut("B_1", 0, 1)])
        self.assertEqual(remakes, {"A": Remake("A", 2, 10), "B": Remake("B", 1, 1)})


if __name__ == "__main__":
    unittest.main()
