# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The step `picture`: the recording of a line as a picture, with the sounds written underneath where they were placed.

Three rows of sounds: those the face uses, those that `align` found, and what is heard without knowing the script.
Whoever writes sounds_by_hand.json looks at this while listening.
"""
from __future__ import annotations

from collections.abc import Sequence
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from ..faces.acting.character import Character
from ..faces.acting.lines import SAMPLE_RATE, Line, read_lines
from ..faces.acting.script import Sound, read_script
from . import work_files
from .aligning import split_words
from .lexicon import SILENCE
from .listening import sounds_without_script
from .sound_levels import FULL_SCALE

PIXELS_PER_SECOND = 170
WINDOW, FFT_SIZE = 512, 1024        # samples
SHOWN_BINS, SPECTRUM_HEIGHT = 448, 224      # up to 7000 Hz, two frequencies in each row of pixels
SPECTRUM_RANGE_DB, LOUDNESS_RANGE_DB = 65, 45
LOUDNESS_HEIGHT, LOUDNESS_ROOM = 46, 50
ROW_HEIGHT = 46
MARGIN = 6
FONT, FONT_SIZE = "arial.ttf", 12

LIPS_COLOUR, TEETH_COLOUR, OTHER_COLOUR = (255, 205, 205), (205, 225, 255), (215, 245, 215)
FRAME_COLOUR, WORD_COLOUR, LOUDNESS_COLOUR = (90, 90, 90), (160, 0, 0), (120, 150, 200)
LIPS_SOUNDS = ("P", "B", "M")
TEETH_SOUNDS = ("T", "D", "S", "Z", "K", "G", "CH", "JH", "SH")


def _font() -> ImageFont.ImageFont | ImageFont.FreeTypeFont:
    """The font of the labels."""
    try:
        return ImageFont.truetype(FONT, FONT_SIZE)
    except OSError:
        return ImageFont.load_default()


def _scaled(decibels: np.ndarray, value_range: float) -> np.ndarray:
    """From 0, this far below the highest one, to 1."""
    return np.clip((decibels - decibels.max() + value_range) / value_range, 0, 1)


def _windows(line: Line, start: float, width: int) -> np.ndarray:
    """The samples around the moment of each column of pixels."""
    samples = np.pad(line.samples / FULL_SCALE, (WINDOW, 2 * WINDOW + SAMPLE_RATE))
    times = start + (np.arange(width) + 0.5) / PIXELS_PER_SECOND
    middles = (times * SAMPLE_RATE).astype(int) + WINDOW
    return np.stack([samples[middle - WINDOW // 2:middle + WINDOW // 2] for middle in middles]) * np.hanning(WINDOW)


def _draw_sounds(
    draw: ImageDraw.ImageDraw, sounds: Sequence[Sound], words: Sequence[str], start: float, end: float, top: int
) -> None:
    """One row of sounds, with each word over its first one."""
    font = _font()
    last_word = None
    for sound in sounds:
        if sound.end < start or sound.start > end or sound.name == SILENCE:
            continue
        left, right = ((time - start) * PIXELS_PER_SECOND for time in (sound.start, sound.end))
        colour = OTHER_COLOUR
        if sound.name in LIPS_SOUNDS:
            colour = LIPS_COLOUR
        elif sound.name in TEETH_SOUNDS:
            colour = TEETH_COLOUR
        draw.rectangle([left, top + 16, right, top + 44], fill=colour, outline=FRAME_COLOUR)
        draw.text((left + 1, top + 18), sound.name, fill="black", font=font)
        if sound.word != last_word and 0 <= sound.word < len(words):
            draw.text((left, top + 1), words[sound.word], fill=WORD_COLOUR, font=font)
        last_word = sound.word


def draw_line(line: Line, rows: Sequence[Sequence[Sound]], start: float, end: float) -> Image.Image:
    """The picture of a part of a line."""
    width = int((end - start) * PIXELS_PER_SECOND)
    windows = _windows(line, start, width)
    spectrum = 20 * np.log10(np.abs(np.fft.rfft(windows, FFT_SIZE)) + 1e-4)[:, :SHOWN_BINS]
    darkness = _scaled(spectrum, SPECTRUM_RANGE_DB).reshape(width, SPECTRUM_HEIGHT, 2).max(2).T[::-1]
    loudness = _scaled(20 * np.log10(np.sqrt((windows ** 2).mean(1)) + 1e-5), LOUDNESS_RANGE_DB)

    picture = Image.new("RGB", (width, SPECTRUM_HEIGHT + LOUDNESS_ROOM + len(rows) * ROW_HEIGHT), "white")
    picture.paste(Image.fromarray((255 - darkness * 255).astype(np.uint8)), (0, 0))
    draw = ImageDraw.Draw(picture)
    bottom = SPECTRUM_HEIGHT + LOUDNESS_ROOM - 2
    for column in range(width):
        draw.line([(column, bottom), (column, bottom - int(LOUDNESS_HEIGHT * loudness[column]))], fill=LOUDNESS_COLOUR)
    for tenth in range(int(start * 10), int(end * 10) + 1):
        left = (tenth / 10 - start) * PIXELS_PER_SECOND
        draw.line([(left, 0), (left, 6 if tenth % 10 else 14)], fill="red")
        if tenth % 5 == 0:
            draw.text((left + 2, 0), f"{tenth / 10:.1f}", fill="red", font=_font())
    words = split_words(line)
    for index, sounds in enumerate(rows):
        _draw_sounds(draw, sounds, words, start, end, SPECTRUM_HEIGHT + LOUDNESS_ROOM + index * ROW_HEIGHT)
    return picture


def picture(character: Character, wanted: Sequence[str]) -> Path:
    """Draws lines, or parts of them ("<line>:<from>:<to>", in seconds), one below the other."""
    lines = {line.id: line for line in read_lines(character)}
    script = read_script(character)
    likely = work_files.Likely(character)
    aligned = work_files.aligned_sounds(character)
    pictures = []
    for text in wanted:
        line_id, *times = text.split(":")
        line = lines[line_id]
        start, end = (float(time) for time in times) if times else (0.0, len(line.samples) / SAMPLE_RATE)
        free = sounds_without_script(likely.logarithm(line_id), likely.prior)
        pictures.append(draw_line(line, [script.sounds.get(line_id, []), aligned[line_id], free], start, end))
    height = sum(part.height + MARGIN for part in pictures)
    sheet = Image.new("RGB", (max(part.width for part in pictures), height), "white")
    top = 0
    for part in pictures:
        sheet.paste(part, (0, top))
        top += part.height + MARGIN
    path = work_files.folder() / f"picture_{character.name}.png"
    sheet.save(path)
    print(path)
    return path
