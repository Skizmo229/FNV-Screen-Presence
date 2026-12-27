# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Measures how a model of the game (.nif, version 20.2.0.7) lays its textures on its geometry.

A face looks right only if it is drawn with the proportions that the screen then gives it. As a program it prints, for
every geometry of a model, its name, its textures, the part of the texture it shows, and the proportions of one whole
texture on it: python -m screenpresence.fnv.nif <file.nif>
"""
from __future__ import annotations

import struct
import sys
from pathlib import Path
from typing import NamedTuple

import numpy as np

VERSION = 0x14020007
GEOMETRIES = ("NiTriShape", "NiTriStrips")
HAS_UV = 1                  # flags of a geometry's data
HAS_TANGENTS = 0x1000
MAX_TEXTURES_SHOWN = 3


class Block(NamedTuple):
    """One block of a model: its type, and where its data is."""

    type: str
    offset: int
    size: int


class Model(NamedTuple):
    """A model's bytes, its blocks and its table of strings."""

    data: bytes
    blocks: list[Block]
    strings: list[str]


class _Reader:
    """Reads numbers and strings one after the other."""

    def __init__(self, data: bytes, position: int = 0) -> None:
        self.data = data
        self.position = position

    def _number(self, code: str, size: int) -> int:
        value = struct.unpack_from("<" + code, self.data, self.position)[0]
        self.position += size
        return value

    def u8(self) -> int:
        """An unsigned byte."""
        return self._number("B", 1)

    def u16(self) -> int:
        """An unsigned number of two bytes."""
        return self._number("H", 2)

    def u32(self) -> int:
        """An unsigned number of four bytes."""
        return self._number("I", 4)

    def i32(self) -> int:
        """A signed number of four bytes; -1 where a block number is missing."""
        return self._number("i", 4)

    def floats(self, count: int = 1) -> tuple[float, ...]:
        """So many floats."""
        values = struct.unpack_from(f"<{count}f", self.data, self.position)
        self.position += 4 * count
        return values

    def skip(self, size: int) -> None:
        """Leaves out so many bytes."""
        self.position += size

    def sized_string(self) -> str:
        """A string with its length in four bytes before it."""
        length = self.u32()
        value = self.data[self.position:self.position + length].decode("cp1252")
        self.position += length
        return value

    def short_string(self) -> bytes:
        """A string with its length in one byte before it, as in the file's header."""
        length = self.u8()
        value = self.data[self.position:self.position + length]
        self.position += length
        return value


def read_model(path: Path | str) -> Model:
    """Reads a model's header: which blocks it has and where."""
    data = Path(path).read_bytes()
    reader = _Reader(data, data.index(b"\n") + 1)
    version = reader.u32()
    if version != VERSION:
        raise ValueError(f"{path}: version {version:#x} is not one of this game's")
    reader.u8()                         # byte order
    reader.u32()                        # user version
    block_count = reader.u32()
    reader.u32()                        # Bethesda's own version
    for _ in range(3):                  # who exported it, and how
        reader.short_string()
    types = [reader.sized_string() for _ in range(reader.u16())]
    type_numbers = [reader.u16() & 0x7FFF for _ in range(block_count)]
    sizes = [reader.u32() for _ in range(block_count)]
    string_count = reader.u32()
    reader.u32()                        # the longest string
    strings = [reader.sized_string() for _ in range(string_count)]
    reader.skip(4 * reader.u32())       # groups
    blocks = []
    offset = reader.position
    for type_number, size in zip(type_numbers, sizes):
        blocks.append(Block(types[type_number], offset, size))
        offset += size
    return Model(data, blocks, strings)


def _read_name(reader: _Reader, strings: list[str]) -> str:
    """The beginning of every named object: its name, its extra data, its controller."""
    number = reader.i32()
    reader.skip(4 * reader.u32())
    reader.i32()
    return strings[number] if 0 <= number < len(strings) else ""


def textures_of(model: Model, block_number: int) -> list[str]:
    """The paths of the textures that a shader property uses; empty for any other block."""
    block = model.blocks[block_number]
    if block.type not in ("BSShaderNoLightingProperty", "BSShaderPPLightingProperty"):
        return []
    reader = _Reader(model.data, block.offset)
    _read_name(reader, model.strings)
    # flags, shader type, two sets of shader flags, environment map scale, clamp mode
    reader.skip(2 + 4 + 4 + 4 + 4 + 4)
    if block.type == "BSShaderNoLightingProperty":
        return [reader.sized_string()]
    texture_set = reader.i32()
    if texture_set < 0 or model.blocks[texture_set].type != "BSShaderTextureSet":
        return []
    set_reader = _Reader(model.data, model.blocks[texture_set].offset)
    names = [set_reader.sized_string() for _ in range(set_reader.i32())]
    return [name for name in names if name]


def geometry_of(model: Model, block_number: int) -> tuple[np.ndarray | None, np.ndarray | None]:
    """(points, texture coordinates) of a geometry's data block; None for what it lacks."""
    reader = _Reader(model.data, model.blocks[block_number].offset)
    reader.i32()
    count = reader.u16()
    reader.skip(2)
    points = np.array(reader.floats(3 * count)).reshape(count, 3) if reader.u8() else None
    flags = reader.u16()
    if reader.u8():                     # normals
        reader.skip(12 * count)
        if flags & HAS_TANGENTS:
            reader.skip(24 * count)
    reader.skip(16)                     # middle and radius
    if reader.u8():                     # colours
        reader.skip(16 * count)
    coordinates = np.array(reader.floats(2 * count)).reshape(count, 2) if flags & HAS_UV else None
    return points, coordinates


class TextureSize(NamedTuple):
    """How large one whole texture is on a geometry, in game units, and how far its points are from lying flat."""

    width: float
    height: float
    error: float


def texture_size(points: np.ndarray, coordinates: np.ndarray) -> TextureSize:
    """Fits point = origin + a*u + b*v; the lengths of a and b are the width and the height of the texture."""
    equations = np.c_[np.ones(len(coordinates)), coordinates]
    solution, *_ = np.linalg.lstsq(equations, points, rcond=None)
    error = float(np.abs(equations @ solution - points).max())
    return TextureSize(float(np.linalg.norm(solution[1])), float(np.linalg.norm(solution[2])), error)


def describe(model: Model, number: int) -> str:
    """What main() prints about one geometry."""
    block = model.blocks[number]
    reader = _Reader(model.data, block.offset)
    name = _read_name(reader, model.strings)
    reader.skip(4 + 12 + 36 + 4)        # flags, place, turn, scale
    properties = [reader.i32() for _ in range(reader.u32())]
    reader.i32()                        # collision
    points, coordinates = geometry_of(model, reader.i32())
    lines = [f"[{number}] {name!r:12} {block.type}  points={0 if points is None else len(points)}"]
    if points is not None and coordinates is not None and len(points) >= 3:
        (u_min, v_min), (u_max, v_max) = coordinates.min(0), coordinates.max(0)
        size = texture_size(points, coordinates)
        lines.append(
            f"      u {u_min:.3f}..{u_max:.3f}  v {v_min:.3f}..{v_max:.3f}  "
            f"whole texture {size.width:.2f} x {size.height:.2f} => proportions {size.width / size.height:.3f}  "
            f"(at most {size.error:.3f} off a plane)"
        )
    textures = [path for link in properties if link >= 0 for path in textures_of(model, link)]
    lines += [f"      texture {path}" for path in textures[:MAX_TEXTURES_SHOWN]]
    return "\n".join(lines)


def main() -> None:
    """Prints every geometry of the model named on the command line."""
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    model = read_model(sys.argv[1])
    for number, block in enumerate(model.blocks):
        if block.type in GEOMETRIES:
            print(describe(model, number))


if __name__ == "__main__":
    main()
