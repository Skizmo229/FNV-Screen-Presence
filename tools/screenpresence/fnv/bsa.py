# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""A reader for the game's archives (.bsa, version 104), and the length of the sounds in them.

As a program it lists or unpacks: python -m screenpresence.fnv.bsa <archive.bsa> <part of a path>
[--durations] [--extract FOLDER]
"""
from __future__ import annotations

import argparse
import struct
import zlib
from collections import Counter
from collections.abc import Iterator
from pathlib import Path
from typing import NamedTuple

VERSIONS = (103, 104)
HAS_FOLDER_NAMES = 0x001    # flags of an archive
HAS_FILE_NAMES = 0x002
COMPRESSED = 0x004
EMBEDS_NAMES = 0x100        # every file begins with its own path
OTHER_COMPRESSION = 0x40000000  # flag in a file's size: compressed if the archive isn't, and the other way round


class Entry(NamedTuple):
    """A file in an archive."""

    path: str           # with backslashes, as the game writes it
    size: int           # as it is stored
    offset: int
    compressed: bool


class Archive:
    """An open archive. `entries` lists its files in their order; read() gives the contents of one."""

    def __init__(self, path: Path | str) -> None:
        self._file = open(path, "rb")
        header = struct.unpack("<4sIIIIIIIHH", self._file.read(36))
        magic, version, _, self._flags, folder_count, _, _, file_names_size, _, _ = header
        if magic != b"BSA\0" or version not in VERSIONS:
            self._file.close()
            raise ValueError(f"{path} is not an archive of this game")
        folders = self._read_folders(folder_count)
        names: list[str] = []
        if self._flags & HAS_FILE_NAMES:
            blob = self._file.read(file_names_size)
            names = [name.decode("cp1252") for name in blob.split(b"\0")[:len(folders)]]
        self.entries = [
            Entry(
                folder + "\\" + name,
                size & ~OTHER_COMPRESSION & 0x7FFFFFFF,
                offset,
                bool(self._flags & COMPRESSED) ^ bool(size & OTHER_COMPRESSION),
            )
            for (folder, size, offset), name in zip(folders, names)
        ]

    def _read_folders(self, count: int) -> list[tuple[str, int, int]]:
        """(folder, size with its flag, offset) of every file."""
        headers = [struct.unpack("<QII", self._file.read(16)) for _ in range(count)]
        files = []
        for _, file_count, _ in headers:
            folder = ""
            if self._flags & HAS_FOLDER_NAMES:
                length = self._file.read(1)[0]
                folder = self._file.read(length)[:-1].decode("cp1252")
            for _ in range(file_count):
                _, size, offset = struct.unpack("<QII", self._file.read(16))
                files.append((folder, size, offset))
        return files

    def read(self, entry: Entry) -> bytes:
        """The contents of a file, decompressed."""
        self._file.seek(entry.offset)
        data = self._file.read(entry.size)
        if self._flags & EMBEDS_NAMES:
            data = data[1 + data[0]:]
        if entry.compressed:
            data = zlib.decompress(data[4:])
        return data

    def find(self, part: str) -> Iterator[Entry]:
        """The files whose path contains this, whatever its case."""
        part = part.lower()
        return (entry for entry in self.entries if part in entry.path.lower())

    def close(self) -> None:
        """Closes the file."""
        self._file.close()

    def __enter__(self) -> Archive:
        return self

    def __exit__(self, *_: object) -> None:
        self.close()


def ogg_duration(data: bytes) -> float | None:
    """The length of an Ogg Vorbis file in seconds; None if it isn't one."""
    start = data.find(b"\x01vorbis")
    if start < 0:
        return None
    rate = struct.unpack_from("<I", data, start + 12)[0]
    last_page = data.rfind(b"OggS")
    samples = struct.unpack_from("<q", data, last_page + 6)[0]
    return samples / rate if rate else None


def wav_duration(data: bytes) -> float | None:
    """The length of a WAV file in seconds; None if it isn't one."""
    if data[:4] != b"RIFF":
        return None
    position, bytes_per_second = 12, None
    while position + 8 <= len(data):
        chunk, length = struct.unpack_from("<4sI", data, position)
        if chunk == b"fmt ":
            bytes_per_second = struct.unpack_from("<I", data, position + 16)[0]
        if chunk == b"data" and bytes_per_second:
            return length / bytes_per_second
        position += 8 + length + (length & 1)
    return None


def main() -> None:
    """Lists the matching files of an archive, adds up their lengths, or unpacks them."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("archive", type=Path)
    parser.add_argument("part", help="part of the paths to list")
    parser.add_argument("--durations", action="store_true", help="the total length of the sounds instead of a list")
    parser.add_argument("--extract", type=Path, metavar="FOLDER", help="write the files there")
    args = parser.parse_args()
    durations = []
    kinds: Counter[str] = Counter()
    with Archive(args.archive) as archive:
        for entry in archive.find(args.part):
            kind = Path(entry.path.replace("\\", "/")).suffix.lower()
            kinds[kind] += 1
            if not args.durations:
                print(f"{entry.size:>10}  {entry.path}")
            elif kind in (".ogg", ".wav"):
                measure = ogg_duration if kind == ".ogg" else wav_duration
                durations.append(measure(archive.read(entry)) or 0)
            if args.extract:
                target = args.extract / entry.path.replace("\\", "/")
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(archive.read(entry))
    print(f"{sum(kinds.values())} files: {dict(kinds)}")
    if args.durations:
        print(f"{len(durations)} sounds, {sum(durations):.1f} seconds ({sum(durations) / 60:.1f} minutes)")


if __name__ == "__main__":
    main()
