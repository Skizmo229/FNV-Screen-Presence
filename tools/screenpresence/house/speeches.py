# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""His recordings, joined to speeches, and speeches packed into pieces of up to a minute.

A speech is one dialogue record: its lines are said one after the other, and between speeches he goes back to his idle.
A piece is the sound of one generated video. It never holds a part of a speech, so his face keeps moving from line to
line, and behind every speech there is silence for his face to come to rest.

For each set of pieces three things are written into a folder: audio/<piece>.wav, a list of the pieces (chunks.csv), and
the cut list, which says where every line is, so that cutting.py can cut the video into one clip for each line again.
"""
from __future__ import annotations

import wave
from collections.abc import Iterable, Sequence
from dataclasses import dataclass
from pathlib import Path
from typing import NamedTuple

import numpy as np

from .. import config
from ..ffmpeg import voice_samples
from ..fnv import dialogue
from . import folders, script
from .screens import Screen
from .tables import CUT_LIST, NEXT_LINE, PIECE_AUDIO, PIECE_LIST, CutLine, write_cut_list, write_table

SAMPLE_RATE = 24000         # of his voice files, which are mono
LINE_PAUSE_S = 0.25         # between the lines of a speech
REST_S = 1.0                # after a speech
ANSWER_REST_S = 3.0         # after a speech that waits for the player's answer: enough to make a loop of
SHORTEST_PIECE_S = 3.0      # for a speech by itself
LONGEST_PIECE_S = 60.0


class Recording(NamedTuple):
    """A line and its sound."""

    line: script.ScriptLine
    samples: np.ndarray


@dataclass(frozen=True)
class Speech:
    """What he says without a break. Its number is its place among the conversations."""

    number: int
    name: str
    recordings: list[Recording]
    after: str                      # what follows it
    rest_s: float                   # the silence behind it

    @property
    def seconds(self) -> float:
        """How long he speaks, with the pauses between the lines."""
        return sample_count(self.recordings) / SAMPLE_RATE + LINE_PAUSE_S * (len(self.recordings) - 1)


class _Placed(NamedTuple):
    """A line in a piece: its first sample, the one after its last, and what follows it."""

    line: script.ScriptLine
    start: int
    end: int
    after: str


@dataclass(frozen=True)
class Piece:
    """The sound of one video."""

    name: str
    speeches: list[Speech]
    samples: np.ndarray
    cuts: list[CutLine]

    @property
    def lines(self) -> list[script.ScriptLine]:
        """Everything he says in it."""
        return [recording.line for speech in self.speeches for recording in speech.recordings]


def sample_count(recordings: Iterable[Recording]) -> int:
    """How many samples these recordings have together."""
    return sum(len(recording.samples) for recording in recordings)


def silence(seconds: float) -> np.ndarray:
    """So much silence."""
    return np.zeros(round(seconds * SAMPLE_RATE), np.int16)


def write_wav(path: Path, samples: np.ndarray) -> None:
    """Writes a sound."""
    with wave.open(str(path), "wb") as file:
        file.setparams((1, 2, SAMPLE_RATE, 0, "NONE", ""))
        file.writeframes(samples.tobytes())


def _split(recordings: Sequence[Recording]) -> list[list[Recording]]:
    """A speech that is too long for a piece, divided between lines; any other as it is."""
    parts: list[list[Recording]] = []
    part: list[Recording] = []
    seconds = 0.0
    for recording in recordings:
        more = len(recording.samples) / SAMPLE_RATE + (LINE_PAUSE_S if part else 0)
        if part and seconds + more > LONGEST_PIECE_S:
            parts.append(part)
            part, seconds = [], 0.0
            more = len(recording.samples) / SAMPLE_RATE
        part.append(recording)
        seconds += more
    parts.append(part)
    return parts


def read_speeches(screen: Screen) -> list[Speech]:
    """All speeches on a screen, from the game's voice files, in the script's order."""
    source = script.VOICES[screen.voice].source
    voices = {voice.file.lower(): voice.ogg for voice in dialogue.voice_files(config.game_data(), source)}
    records: dict[str, list[Recording]] = {}
    for line in script.read_script(screen.voice):
        if line.video_target == screen.target:
            samples = voice_samples(voices[line.voice_file.lower()], SAMPLE_RATE)
            records.setdefault(line.record, []).append(Recording(line, samples))
    speeches: list[Speech] = []
    for record, recordings in records.items():
        parts = _split(recordings)
        for part_number, part in enumerate(parts, 1):
            number = len(speeches) + 1
            name = f"{number:03d}_{record}" + (f"-{part_number}" if len(parts) > 1 else "")
            ends = part_number == len(parts)
            after = part[-1].line.after_speech if ends else script.HE_CONTINUES
            rest_s = ANSWER_REST_S if after == script.PLAYER_CHOICE else REST_S
            speeches.append(Speech(number, name, part, after, rest_s))
    return speeches


def lay_out(name: str, speeches: list[Speech], shortest_s: float = 0.0) -> Piece:
    """The speeches one after the other, with their silences, as one sound."""
    parts: list[np.ndarray] = []
    placed: list[_Placed] = []
    position = 0
    for speech in speeches:
        for index, recording in enumerate(speech.recordings):
            is_last = index == len(speech.recordings) - 1
            end = position + len(recording.samples)
            placed.append(_Placed(recording.line, position, end, speech.after if is_last else NEXT_LINE))
            pause = silence(speech.rest_s if is_last else LINE_PAUSE_S)
            parts += [recording.samples, pause]
            position = end + len(pause)
    missing = round(shortest_s * SAMPLE_RATE) - position
    if missing > 0:
        parts.append(np.zeros(missing, np.int16))
        position += missing
    # A line's clip goes on until the next line starts, over the silence; the last one to the end of the piece.
    clip_ends = [voice.start for voice in placed[1:]] + [position]
    cuts = [
        CutLine(
            piece=name,
            line_id=voice.line.line_id,
            voice_file=voice.line.voice_file,
            start_s=voice.start / SAMPLE_RATE,
            voice_end_s=voice.end / SAMPLE_RATE,
            clip_end_s=clip_end / SAMPLE_RATE,
            after=voice.after,
            text=voice.line.house_line,
        )
        for voice, clip_end in zip(placed, clip_ends)
    ]
    return Piece(name, speeches, np.concatenate(parts), cuts)


def pack(speeches: Sequence[Speech], prefix: str) -> list[Piece]:
    """Pieces of up to LONGEST_PIECE_S, filled with one speech after the other."""
    groups: list[list[Speech]] = []
    group: list[Speech] = []
    seconds = 0.0
    for speech in speeches:
        more = speech.seconds + speech.rest_s
        if group and seconds + more > LONGEST_PIECE_S:
            groups.append(group)
            group, seconds = [], 0.0
        group.append(speech)
        seconds += more
    groups.append(group)
    return [
        lay_out(f"{prefix}{number:02d}_{group[0].number:03d}-{group[-1].number:03d}", group)
        for number, group in enumerate(groups, 1)
    ]


def _describe(piece: Piece) -> dict[str, object]:
    """The piece's row in the list of pieces."""
    first = piece.speeches[0].recordings[0].line
    texts = (" / ".join(recording.line.house_line for recording in speech.recordings) for speech in piece.speeches)
    return {
        "chunk": piece.name,
        "audio_file": f"{PIECE_AUDIO}/{piece.name}.wav",
        "speeches": " ".join(speech.name for speech in piece.speeches),
        "lines": len(piece.lines),
        "duration_s": f"{len(piece.samples) / SAMPLE_RATE:.2f}",
        "speech_s": f"{sum(speech.seconds for speech in piece.speeches):.2f}",
        "choices": sum(speech.after == script.PLAYER_CHOICE for speech in piece.speeches),
        "topic": first.topic,
        "player_prompt": first.player_prompt,
        "text": " // ".join(texts),
        "directions": " | ".join(line.directions for line in piece.lines if line.directions),
    }


def write_pieces(pieces: Sequence[Piece], folder: Path) -> None:
    """Writes the sound of the pieces, their list and their cut list."""
    (folder / PIECE_AUDIO).mkdir(parents=True, exist_ok=True)
    for piece in pieces:
        write_wav(folder / PIECE_AUDIO / f"{piece.name}.wav", piece.samples)
    write_table(folder / PIECE_LIST, [_describe(piece) for piece in pieces])
    write_cut_list(folder / CUT_LIST, [cut for piece in pieces for cut in piece.cuts])


def run(screen: Screen, packed: bool) -> None:
    """The step "speeches": one piece for each speech, or packed ones. Only the big screen has both."""
    speeches = read_speeches(screen)
    if packed or screen.recordings in ("", screen.packed):
        pieces, folder = pack(speeches, screen.prefix), folders.videos() / screen.packed
    else:
        pieces = [lay_out(speech.name, [speech], SHORTEST_PIECE_S) for speech in speeches]
        folder = folders.videos() / screen.recordings
    write_pieces(pieces, folder)
    seconds = sorted(len(piece.samples) / SAMPLE_RATE for piece in pieces)
    print(f"{len(pieces)} pieces with {len(speeches)} speeches in {folder}, {sum(seconds) / 60:.1f} minutes together")
    print(f"the shortest has {seconds[0]:.1f} s, the longest {seconds[-1]:.1f} s")
