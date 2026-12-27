# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""A minimal reader for the plugin files of Fallout 3 and New Vegas (.esm, .esp).

Only what the tools need: walking through groups and records, splitting a record into its subrecords, and
decompressing. The buffers are bytes or memoryviews of a whole file.
"""
from __future__ import annotations

import struct
import zlib
from collections.abc import Iterator
from typing import NamedTuple

GROUP = b"GRUP"
HEADER_SIZE = 24            # of a record and of a group, in this game
COMPRESSED = 0x00040000     # a record's flag: its data is a length and a zlib stream

Buffer = bytes | memoryview


class Parent(NamedTuple):
    """A group that holds a record: its label (a type, a form id or a block number) and what kind of group it is."""

    label: bytes
    kind: int


class Record:
    """One record of a plugin; its data is read when it is asked for."""

    __slots__ = ("type", "flags", "formid", "data_offset", "size", "_buffer")

    def __init__(self, buffer: Buffer, record_type: str, flags: int, formid: int, data_offset: int, size: int) -> None:
        self._buffer = buffer
        self.type = record_type
        self.flags = flags
        self.formid = formid
        self.data_offset = data_offset
        self.size = size

    def data(self) -> bytes:
        """The record's data, decompressed."""
        raw = self._buffer[self.data_offset:self.data_offset + self.size]
        if self.flags & COMPRESSED:
            return zlib.decompress(raw[4:])
        return bytes(raw)

    def subrecords(self) -> Iterator[tuple[str, bytes]]:
        """(type, data) of each subrecord. One longer than 64 KiB has its length in an XXXX subrecord before it."""
        data = self.data()
        position = 0
        long_size = None
        while position + 6 <= len(data):
            subrecord_type = data[position:position + 4]
            size = struct.unpack_from("<H", data, position + 4)[0]
            position += 6
            if subrecord_type == b"XXXX":
                long_size = struct.unpack_from("<I", data, position)[0]
                position += size
                continue
            if long_size is not None:
                size, long_size = long_size, None
            yield subrecord_type.decode("ascii", "replace"), data[position:position + size]
            position += size


def walk(
    buffer: Buffer, start: int = 0, end: int | None = None, parents: tuple[Parent, ...] = ()
) -> Iterator[tuple[Record, tuple[Parent, ...]]]:
    """Every record between start and end, in the file's order, with the groups that hold it, outermost first."""
    end = len(buffer) if end is None else end
    position = start
    while position < end:
        tag = bytes(buffer[position:position + 4])
        size, first, second = struct.unpack_from("<III", buffer, position + 4)
        if tag == GROUP:
            label = bytes(buffer[position + 8:position + 12])
            yield from walk(buffer, position + HEADER_SIZE, position + size, parents + (Parent(label, second),))
            position += size
        else:
            # a record's flags and its form id
            yield Record(buffer, tag.decode("ascii", "replace"), first, second, position + HEADER_SIZE, size), parents
            position += HEADER_SIZE + size


def top_groups(buffer: Buffer) -> Iterator[tuple[str, int, int]]:
    """(record type, start, end) of each top-level group; the plugin's own header is left out."""
    position = HEADER_SIZE + struct.unpack_from("<I", buffer, 4)[0]
    while position < len(buffer):
        size = struct.unpack_from("<I", buffer, position + 4)[0]
        label = bytes(buffer[position + 8:position + 12]).decode("ascii", "replace")
        yield label, position + HEADER_SIZE, position + size
        position += size


def text(data: bytes) -> str:
    """A zero-terminated string in the game's code page."""
    return data.split(b"\0", 1)[0].decode("cp1252")


def uint32(data: bytes, offset: int = 0) -> int:
    """An unsigned number of four bytes, for example a form id."""
    return struct.unpack_from("<I", data, offset)[0]
