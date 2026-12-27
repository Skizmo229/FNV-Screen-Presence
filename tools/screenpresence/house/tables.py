# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Reading and writing the tables: CSV files with a header, which also open in a spreadsheet.

The cut list, which says where each line is in a piece, has a record of its own here, because the pieces are made by
one part of the package and cut by another.
"""
from __future__ import annotations

import csv
from collections.abc import Iterable, Sequence
from dataclasses import dataclass
from pathlib import Path

ENCODING = "utf-8-sig"              # with the mark that makes a spreadsheet read it as UTF-8
CUT_LIST = "cut_list.csv"           # the names of the tables in a folder of pieces
PIECE_LIST = "chunks.csv"
PIECE_AUDIO = "audio"               # and of the folder with their sound
NEXT_LINE = "next line"             # what follows a line that isn't the last of its speech


def read_table(path: Path, delimiter: str = ",") -> list[dict[str, str]]:
    """The rows of a table, by the names in its header."""
    with open(path, encoding=ENCODING, newline="") as file:
        return list(csv.DictReader(file, delimiter=delimiter))


def write_table(path: Path, rows: Sequence[dict[str, object]], columns: Iterable[str] | None = None) -> None:
    """Writes a table; its columns are those of the first row unless they are given."""
    with open(path, "w", encoding=ENCODING, newline="") as file:
        writer = csv.DictWriter(file, list(columns or rows[0]))
        writer.writeheader()
        writer.writerows(rows)


@dataclass(frozen=True)
class CutLine:
    """Where a line is in the sound of its piece, in seconds."""

    piece: str
    line_id: str
    voice_file: str
    start_s: float
    voice_end_s: float
    clip_end_s: float               # where the next line begins, or the piece ends
    after: str                      # NEXT_LINE, or what the script says about the end of the speech
    text: str

    @property
    def clip_name(self) -> str:
        """What the line's clip is called: as its voice file, without the ending."""
        return Path(self.voice_file).stem

    @property
    def record(self) -> str:
        """The dialogue record it belongs to: the lines of a speech have the same one."""
        return self.line_id.split("_")[0]


def read_cut_list(path: Path) -> list[CutLine]:
    """The lines of a cut list, in the order of the sound."""
    return [
        CutLine(
            piece=row["chunk"],
            line_id=row["line_id"],
            voice_file=row["voice_file"],
            start_s=float(row["start_s"]),
            voice_end_s=float(row["voice_end_s"]),
            clip_end_s=float(row["clip_end_s"]),
            after=row["after"],
            text=row["house_line"],
        )
        for row in read_table(path)
    ]


def write_cut_list(path: Path, lines: Iterable[CutLine]) -> None:
    """Writes a cut list."""
    rows = [
        {
            "chunk": line.piece,
            "line_id": line.line_id,
            "voice_file": line.voice_file,
            "start_s": f"{line.start_s:.4f}",
            "voice_end_s": f"{line.voice_end_s:.4f}",
            "clip_end_s": f"{line.clip_end_s:.4f}",
            "after": line.after,
            "house_line": line.text,
        }
        for line in lines
    ]
    write_table(path, rows)
