# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Builds small made-up files in the game's formats, for the tests of the readers in screenpresence.fnv."""
from __future__ import annotations

import struct
import zlib
from collections.abc import Mapping, Sequence

COMPRESSED_RECORD = 0x00040000
LONGEST_SUBRECORD = 0xFFFF
ARCHIVE_VERSION = 104
ARCHIVE_FLAGS = 0x003               # it has the names of its folders and files
COMPRESSED_ARCHIVE = 0x004
FILE_IS_DIFFERENT = 0x40000000      # compressed if the archive isn't, and the other way round


def subrecord(kind: str, data: bytes) -> bytes:
    """A subrecord. A long one has its length in an XXXX subrecord before it."""
    if len(data) <= LONGEST_SUBRECORD:
        return kind.encode() + struct.pack("<H", len(data)) + data
    return b"XXXX" + struct.pack("<HI", 4, len(data)) + kind.encode() + struct.pack("<H", 0) + data


def record(kind: str, form_id: int, *subrecords: bytes, compressed: bool = False) -> bytes:
    """A record."""
    data = b"".join(subrecords)
    flags = 0
    if compressed:
        data = struct.pack("<I", len(data)) + zlib.compress(data)
        flags = COMPRESSED_RECORD
    return kind.encode() + struct.pack("<IIIII", len(data), flags, form_id, 0, 0) + data


def group(label: bytes, kind: int, *members: bytes) -> bytes:
    """A group of records or of other groups."""
    data = b"".join(members)
    return b"GRUP" + struct.pack("<I4sIII", len(data) + 24, label, kind, 0, 0) + data


def plugin(*groups: bytes) -> bytes:
    """A plugin file: its header record, then its groups."""
    return record("TES4", 0, subrecord("HEDR", bytes(12))) + b"".join(groups)


def text(value: str) -> bytes:
    """A string as records have it."""
    return value.encode("cp1252") + b"\0"


def archive(files: Mapping[str, bytes], compressed: bool = False, different: Sequence[str] = ()) -> bytes:
    """An archive with these files, {path: contents}. different: the ones that are not stored as the archive says."""
    folders: dict[str, list[tuple[str, bytes]]] = {}
    for path, contents in files.items():
        folder, name = path.rsplit("\\", 1)
        size_flag = FILE_IS_DIFFERENT if path in different else 0
        if compressed != (path in different):
            contents = struct.pack("<I", len(contents)) + zlib.compress(contents)
        folders.setdefault(folder, []).append((name, struct.pack("<I", len(contents) | size_flag) + contents))
    names = b"".join(name.encode() + b"\0" for members in folders.values() for name, _ in members)
    folder_names_size = sum(len(folder) + 1 for folder in folders)
    flags = ARCHIVE_FLAGS | (COMPRESSED_ARCHIVE if compressed else 0)
    header = struct.pack("<4sIII", b"BSA\0", ARCHIVE_VERSION, 36, flags)
    header += struct.pack("<IIIIHH", len(folders), len(files), folder_names_size, len(names), 0, 0)
    offset = len(header) + 16 * len(folders) + folder_names_size + len(folders) + 16 * len(files) + len(names)
    folder_list, file_lists, blob = b"", b"", b""
    for folder, members in folders.items():
        folder_list += struct.pack("<QII", 0, len(members), 0)
        file_lists += bytes([len(folder) + 1]) + folder.encode() + b"\0"
        for _, stored in members:
            contents = stored[4:]
            file_lists += struct.pack("<Q", 0) + stored[:4] + struct.pack("<I", offset + len(blob))
            blob += contents
    return header + folder_list + file_lists + names + blob


def ogg(seconds: float, rate: int = 44100) -> bytes:
    """As much of an Ogg Vorbis file as is needed to tell its length."""
    identification = b"\x01vorbis" + struct.pack("<IBI", 0, 1, rate)
    first_page = b"OggS" + bytes(24) + identification
    last_page = b"OggS" + bytes(2) + struct.pack("<q", round(seconds * rate)) + bytes(12)
    return first_page + last_page


def wav(seconds: float, rate: int = 44100) -> bytes:
    """A WAV file with one channel of silence, 16 bits."""
    data = bytes(2 * round(seconds * rate))
    parts = struct.pack("<4sIHHIIHH", b"fmt ", 16, 1, 1, rate, 2 * rate, 2, 16)
    parts += struct.pack("<4sI", b"data", len(data))
    return b"RIFF" + struct.pack("<I", 4 + len(parts) + len(data)) + b"WAVE" + parts + data
