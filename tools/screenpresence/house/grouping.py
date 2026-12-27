# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Pieces put together by hand: speeches that belong together in story and mood, as a table in data/house names them.

They cost less than the automatic ones of speeches.py: behind a speech there is only as much silence as his face needs
to come to rest, because he waits for an answer in his idle (rests.py). Lines that the game never plays are refused.
"""
from __future__ import annotations

import math
import wave
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path
from typing import NamedTuple

import numpy as np

from . import folders, generator
from .screens import Screen
from .speeches import SAMPLE_RATE, silence, write_wav
from .tables import CUT_LIST, PIECE_AUDIO, PIECE_LIST, CutLine, read_cut_list, read_table, write_cut_list, write_table

REST_S = 0.8                # after a speech
LAST_REST_S = 1.0           # after the last one: the generator's videos end 0.1 s early
LONGEST_PIECE_S = 60.5


class SpeechNumber(NamedTuple):
    """A speech, by its place among the recordings; with a line, only that one of its lines."""

    speech: int
    line: int | None = None

    @classmethod
    def parse(cls, text: str) -> SpeechNumber:
        """Reads "228", or "228.3" for the third line of speech 228."""
        speech, _, line = text.partition(".")
        return cls(int(speech), int(line) if line else None)


@dataclass(frozen=True)
class Group:
    """A row of the table."""

    piece: str
    numbers: list[SpeechNumber]
    last_rest_s: float
    direction: str                  # how he feels, for the generator

    @property
    def name(self) -> str:
        """The piece's whole name: with the first and the last speech."""
        return f"{self.piece}_{self.numbers[0].speech:03d}-{self.numbers[-1].speech:03d}"


@dataclass
class GroupedPiece:
    """A piece that is made of recordings of whole speeches."""

    name: str
    direction: str
    speech_names: list[str]
    parts: list[np.ndarray]         # the voices and the silences between them
    cuts: list[CutLine]
    texts: list[str]                # what he says, for each speech

    @property
    def sample_count(self) -> int:
        """How long it is so far."""
        return sum(len(part) for part in self.parts)

    @property
    def seconds(self) -> float:
        """The same in seconds."""
        return self.sample_count / SAMPLE_RATE


def read_groups(screen: Screen) -> list[Group]:
    """The table of a screen."""
    if not screen.grouping:
        raise SystemExit(f"there is no table that puts pieces together for {screen.name}: use the step speeches")
    return [
        Group(
            piece=row["piece"],
            numbers=[SpeechNumber.parse(number) for number in row["speeches"].split()],
            last_rest_s=float(row.get("last_silence_s") or LAST_REST_S),
            direction=row["direction"],
        )
        for row in read_table(folders.TABLES / screen.grouping, delimiter="|")
    ]


def _read_recorded_speeches(folder: Path) -> list[list[CutLine]]:
    """The lines of each speech in a folder of recordings, in its cut list's order; speech 1 comes first."""
    records: dict[str, list[CutLine]] = {}
    for line in read_cut_list(folder / CUT_LIST):
        records.setdefault(line.record, []).append(line)
    return list(records.values())


def _read_voice(folder: Path, lines: Sequence[CutLine]) -> np.ndarray:
    """The sound of a speech, or of a part of one, without the silence behind it."""
    with wave.open(str(folder / PIECE_AUDIO / f"{lines[0].piece}.wav")) as file:
        if (file.getnchannels(), file.getsampwidth(), file.getframerate()) != (1, 2, SAMPLE_RATE):
            raise SystemExit(f"{lines[0].piece}.wav is not a recording that speeches.py made")
        samples = np.frombuffer(file.readframes(file.getnframes()), np.int16)
    return samples[round(lines[0].start_s * SAMPLE_RATE):round(lines[-1].voice_end_s * SAMPLE_RATE)]


def _add_speech(
    piece: GroupedPiece, number: SpeechNumber, lines: Sequence[CutLine], voice: np.ndarray, rest_s: float
) -> None:
    """Puts a speech and the silence behind it at the end of a piece."""
    begin_s = piece.seconds
    offset_s = lines[0].start_s             # 0 unless its recording holds more than this speech
    for index, line in enumerate(lines):
        is_last = index + 1 == len(lines)
        end_s = len(voice) / SAMPLE_RATE + rest_s if is_last else lines[index + 1].start_s - offset_s
        cut = CutLine(
            piece=piece.name,
            line_id=line.line_id,
            voice_file=line.voice_file,
            start_s=begin_s + line.start_s - offset_s,
            voice_end_s=begin_s + line.voice_end_s - offset_s,
            clip_end_s=begin_s + end_s,
            after=line.after,
            text=line.text,
        )
        piece.cuts.append(cut)
    piece.parts += [voice, silence(rest_s)]
    piece.speech_names.append(f"{number.speech:03d}_{lines[0].record}")
    piece.texts.append(" / ".join(line.text for line in lines))


def make_pieces(screen: Screen) -> list[GroupedPiece]:
    """The pieces that the screen's table describes."""
    folder = folders.videos() / screen.recordings
    if not (folder / CUT_LIST).exists() or not (folder / PIECE_AUDIO).is_dir():
        raise SystemExit(f"{folder} has no recordings yet: python tools/sp.py house speeches {screen.name}")
    speeches = _read_recorded_speeches(folder)
    unheard = generator.unheard_files()
    used: set[SpeechNumber] = set()
    pieces = []
    for group in read_groups(screen):
        piece = GroupedPiece(group.name, group.direction, [], [], [], [])
        for number in group.numbers:
            if number in used:
                raise SystemExit(f"speech {number} is in two pieces")
            used.add(number)
            lines = speeches[number.speech - 1]
            if number.line is not None:
                lines = [lines[number.line - 1]]
            if any(line.voice_file in unheard for line in lines):
                raise SystemExit(f"the game never plays speech {number}")
            rest_s = group.last_rest_s if number == group.numbers[-1] else REST_S
            _add_speech(piece, number, lines, _read_voice(folder, lines), rest_s)
        if piece.seconds > LONGEST_PIECE_S:
            raise SystemExit(f"{piece.name} is {piece.seconds:.1f} s long: at most {LONGEST_PIECE_S} s")
        pieces.append(piece)
    return pieces


def _describe(piece: GroupedPiece) -> dict[str, object]:
    """The piece's row in the list of pieces."""
    return {
        "chunk": piece.name,
        "audio_file": f"{PIECE_AUDIO}/{piece.name}.wav",
        "speeches": " ".join(piece.speech_names),
        "lines": len(piece.cuts),
        "duration_s": f"{piece.seconds:.2f}",
        "credits": math.ceil(generator.cost(piece.seconds)),
        "direction": piece.direction,
        "text": " // ".join(piece.texts),
    }


def run(screen: Screen) -> None:
    """The step "group": the sound, the lists and the requests of the pieces that the screen's table describes."""
    pieces = make_pieces(screen)
    folder = folders.videos() / screen.grouped
    (folder / PIECE_AUDIO).mkdir(parents=True, exist_ok=True)
    for piece in pieces:
        write_wav(folder / PIECE_AUDIO / f"{piece.name}.wav", np.concatenate(piece.parts))
        generator.write_request(folder, piece.name, generator.request(screen.portrait, piece.direction))
        credits = generator.cost(piece.seconds)
        print(f"{piece.name}: {piece.seconds:.1f} s, {len(piece.cuts)} lines, about {credits:.1f} credits")
    write_table(folder / PIECE_LIST, [_describe(piece) for piece in pieces])
    write_cut_list(folder / CUT_LIST, [cut for piece in pieces for cut in piece.cuts])
    minutes = sum(piece.seconds for piece in pieces) / 60
    credits = sum(generator.cost(piece.seconds) for piece in pieces)
    print(f"{len(pieces)} videos of {minutes:.1f} minutes together, about {credits:.0f} credits: {folder}")
