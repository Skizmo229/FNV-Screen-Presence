# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The readers in screenpresence.fnv, on small made-up files."""
from __future__ import annotations

import struct
import tempfile
import unittest
from pathlib import Path

import numpy as np

import game_files as made
from screenpresence.fnv import bsa, dialogue, esm, nif

QUEST, TOPIC, INFO, SPEAKER = 0x100, 0x200, 0x300, 0x400
TOPIC_CHILDREN = 7
SPEAKER_IS = 72             # the condition function GetIsID
HAPPY = 5


def a_plugin() -> bytes:
    """A quest, and a topic with one answer of two responses that two people can give."""
    condition = struct.pack("<B3xfHHI", 0, 1.0, SPEAKER_IS, 0, SPEAKER + 1) + bytes(8)
    answer = made.record(
        "INFO", INFO,
        made.subrecord("DATA", bytes((0, 0, 1))),
        made.subrecord("QSTI", struct.pack("<I", QUEST)),
        made.subrecord("TRDT", struct.pack("<Ii4xB3x", HAPPY, 50, 1)),
        made.subrecord("NAM1", made.text("First words.")),
        made.subrecord("NAM2", made.text("a note")),
        made.subrecord("TRDT", struct.pack("<Ii4xB3x", 0, 0, 2)),
        made.subrecord("NAM1", made.text("More words.")),
        made.subrecord("CTDA", condition),
        made.subrecord("TCLT", bytes(4)),
        made.subrecord("ANAM", struct.pack("<I", SPEAKER)),
        compressed=True,
    )
    other_answer = made.record("INFO", INFO + 1)
    topic = made.record(
        "DIAL", TOPIC,
        made.subrecord("EDID", made.text("ATopic")), made.subrecord("FULL", made.text("A question?")),
        made.subrecord("DATA", b"\0\0"),
    )
    quest = made.record("QUST", QUEST, made.subrecord("EDID", made.text("AQuest")))
    children = made.group(struct.pack("<I", TOPIC), TOPIC_CHILDREN, answer, other_answer)
    return made.plugin(made.group(b"QUST", 0, quest), made.group(b"DIAL", 0, topic, children))


class Plugins(unittest.TestCase):
    """esm.py."""

    def test_groups_and_records(self) -> None:
        """The records come in the file's order, with the groups around them."""
        plugin = a_plugin()
        self.assertEqual([label for label, _, _ in esm.top_groups(plugin)], ["QUST", "DIAL"])
        found = [(record.type, record.formid, len(parents)) for record, parents in esm.walk(plugin)]
        expected = [("TES4", 0, 0), ("QUST", QUEST, 1), ("DIAL", TOPIC, 1), ("INFO", INFO, 2), ("INFO", INFO + 1, 2)]
        self.assertEqual(found, expected)

    def test_a_long_subrecord(self) -> None:
        """Its length is in the subrecord before it."""
        long = bytes(range(256)) * 300
        note = made.record("NOTE", 1, made.subrecord("DATA", long), made.subrecord("EDID", made.text("x")))
        plugin = made.plugin(note)
        record = [record for record, _ in esm.walk(plugin)][1]
        self.assertEqual(list(record.subrecords()), [("DATA", long), ("EDID", b"x\0")])


class Dialogue(unittest.TestCase):
    """dialogue.py."""

    def test_a_record(self) -> None:
        """Only the record that was asked for is read, with its topic and its quest."""
        read = dialogue.read_dialogue(a_plugin(), [INFO])
        self.assertEqual(list(read.infos), [INFO])
        info = read.infos[INFO]
        self.assertEqual((info.topic, info.quest, info.goodbye, info.choices), (TOPIC, QUEST, True, 1))
        self.assertEqual({number: response.text for number, response in info.responses.items()},
                         {1: "First words.", 2: "More words."})
        self.assertEqual((info.responses[1].emotion, info.responses[1].notes), ("Happy", "a note"))
        self.assertEqual(dialogue.speakers_of(info), {SPEAKER, SPEAKER + 1})
        topic = read.topics[TOPIC]
        self.assertEqual((topic.editor_id, topic.text, topic.type_name), ("ATopic", "A question?", "Topic"))
        self.assertEqual(read.quests[QUEST].editor_id, "AQuest")

    def test_a_placed_robot(self) -> None:
        """A reference is named together with what it is an instance of."""
        robot = made.record("CREA", 0x10, made.subrecord("EDID", made.text("ARobot")))
        placed = made.record("ACRE", 0x20, made.subrecord("NAME", struct.pack("<I", 0x10)))
        forms = dialogue.resolve_forms(made.plugin(made.group(b"CREA", 0, robot, placed)), {0x20})
        self.assertEqual(dialogue.name_of(0x20, forms), "00000020 (ref of ARobot)")
        self.assertEqual(dialogue.name_of(0x99, forms), "00000099")

    def test_stage_directions(self) -> None:
        """They are taken out of the text and kept beside it."""
        self.assertEqual(dialogue.split_directions("{softly}One {Beat}two."), ("One two.", "softly | Beat"))

    def test_voice_files(self) -> None:
        """A recording that a later archive has too is taken from there; names without a number are left out."""
        folder = "sound\\voice\\Some.esm\\SomeVoice"
        source = dialogue.VoiceSource("Some.esm\\SomeVoice", ("one.bsa", "two.bsa", "none.bsa"), "Some.esm")
        with tempfile.TemporaryDirectory() as data:
            first = {f"{folder}\\Topic_0000ABCD_1.ogg": made.ogg(1), f"{folder}\\Topic.ogg": made.ogg(1)}
            Path(data, "one.bsa").write_bytes(made.archive(first))
            Path(data, "two.bsa").write_bytes(made.archive({f"{folder}\\topic_0000abcd_1.ogg": made.ogg(2.5)}))
            found = dialogue.voice_files(Path(data), source)
        self.assertEqual(len(found), 1)
        self.assertEqual((found[0].archive, found[0].formid, found[0].response), ("two.bsa", 0x0100ABCD, 1))
        self.assertAlmostEqual(found[0].seconds, 2.5, places=3)

    def test_voice_files_of_a_mod(self) -> None:
        """Most mods have them as files of their own, not in an archive."""
        source = dialogue.VoiceSource("Some.esp\\SomeVoice", (), "Some.esp", "some_mod")
        with tempfile.TemporaryDirectory() as data:
            folder = Path(data, "Sound", "Voice", "Some.esp", "SomeVoice")
            folder.mkdir(parents=True)
            Path(folder, "Topic_0000ABCD_2.ogg").write_bytes(made.ogg(1.5))
            Path(folder, "Topic_0000ABCD_2.lip").write_bytes(b"lips")
            Path(folder, "Notes.ogg").write_bytes(made.ogg(1))
            found = dialogue.voice_files(Path(data), source)
        self.assertEqual([(voice.file, voice.formid, voice.response) for voice in found],
                         [("Topic_0000ABCD_2.ogg", 0x0100ABCD, 2)])
        self.assertAlmostEqual(found[0].seconds, 1.5, places=3)

    def test_numbers_of_a_mod(self) -> None:
        """A mod's own records are numbered behind those of all the plugin files that it is built on."""
        def first_form(masters: int) -> int:
            return dialogue.VoiceSource("Some.esm\\SomeVoice", (), "Some.esm", "some_mod", masters).first_form

        self.assertEqual((first_form(1), first_form(6)), (0x01000000, 0x06000000))
        self.assertEqual(dialogue.VoiceSource("falloutnv.esm\\robotvictor", (), "FalloutNV.esm").first_form, 0)


class Archives(unittest.TestCase):
    """bsa.py."""

    def test_reading(self) -> None:
        """Files are found whatever their case, and come out as they went in, compressed or not."""
        files = {"textures\\One.dds": b"one" * 100, "textures\\two.dds": b"two", "sound\\three.wav": b"three" * 9}
        for compressed in (False, True):
            with self.subTest(compressed=compressed), tempfile.TemporaryDirectory() as folder:
                path = Path(folder, "test.bsa")
                path.write_bytes(made.archive(files, compressed, different=["textures\\two.dds"]))
                with bsa.Archive(path) as archive:
                    self.assertEqual({entry.path: archive.read(entry) for entry in archive.entries}, files)
                    self.assertEqual([entry.path for entry in archive.find("ONE.")], ["textures\\One.dds"])

    def test_another_file(self) -> None:
        """What isn't an archive is refused."""
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder, "test.bsa")
            path.write_bytes(bytes(100))
            with self.assertRaisesRegex(ValueError, "not an archive"):
                self._open_and_close(path)

    @staticmethod
    def _open_and_close(path: Path) -> None:
        """Opens an archive."""
        with bsa.Archive(path):
            pass

    def test_lengths_of_sounds(self) -> None:
        """In seconds; None for what isn't a sound."""
        self.assertAlmostEqual(bsa.ogg_duration(made.ogg(3.25)), 3.25, places=3)
        self.assertAlmostEqual(bsa.wav_duration(made.wav(0.5)), 0.5, places=3)
        self.assertIsNone(bsa.ogg_duration(b"nothing"))
        self.assertIsNone(bsa.wav_duration(b"nothing"))


class Models(unittest.TestCase):
    """nif.py."""

    def test_the_size_of_a_texture(self) -> None:
        """A screen of 4 by 3 units that shows half of the texture's width."""
        points = np.array([[0, 0, 0], [4, 0, 0], [4, 0, -3], [0, 0, -3]], float)
        coordinates = np.array([[0, 0], [0.5, 0], [0.5, 1], [0, 1]], float)
        size = nif.texture_size(points, coordinates)
        self.assertAlmostEqual(size.width, 8)
        self.assertAlmostEqual(size.height, 3)
        self.assertAlmostEqual(size.error, 0)


if __name__ == "__main__":
    unittest.main()
