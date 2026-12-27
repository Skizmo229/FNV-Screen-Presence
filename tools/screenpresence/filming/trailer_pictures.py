# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The pictures of the trailer that nobody has filmed: the static between two shots, the screen going out, the titles.

Each effect gives its pictures one after the other: height x width x red, green, blue. The random numbers come from the
generator that is handed over. The pieces of the trailer are made at the same time, so which numbers an effect gets, and
with them its pattern of static, can be another one the next time.
"""
from __future__ import annotations

from collections.abc import Iterator
from dataclasses import dataclass
from typing import NamedTuple

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

from . import HEIGHT, PICTURES_PER_SECOND, WIDTH
from .trailer_plan import DARKNESS, GOING_OUT, TEAR

Colour = tuple[float, float, float]
FONT = "bahnschrift.ttf"                # comes with Windows


class Colours(NamedTuple):
    """The colours of an old screen."""

    letters: Colour
    glow: Colour
    wide_glow: Colour
    glass: Colour


class Words(NamedTuple):
    """A line on a title card."""

    text: str
    size: int
    baseline: int
    spacing: int                        # extra room between the letters
    brightness: int                     # up to 255


@dataclass(frozen=True)
class Card:
    """A title card."""

    frames: int
    colours: Colours
    lines: tuple[Words, ...]


GREEN = Colours((190, 255, 205.), (60, 190, 95.), (30, 120, 55.), (3, 13, 7.))
AMBER = Colours((255, 222, 165.), (205, 130, 40.), (125, 72, 18.), (12, 7, 2.))
TITLE = Card(270, GREEN, (
    Words("SCREEN PRESENCE", 196, 730, 26, 255),
    Words("ANIMATED MR. HOUSE AND SECURITRONS", 54, 850, 15, 215),
    Words("A mod for Fallout: New Vegas", 42, 1180, 0, 120),
))
TEASER_CARD = Card(270, AMBER, (
    Words("THE FOLLOWING IS A", 52, 588, 15, 200),
    Words("TEASER", 170, 762, 34, 255),
    Words("FOR A WIP MOD", 52, 860, 15, 200),
))


# ---------------------------------------------------------------- from one shot to the next

def _static(random: np.random.Generator, brightness: float) -> Image.Image:
    """A picture of television static, in streaks along the lines."""
    noise = random.random((HEIGHT // 4, WIDTH // 8), np.float32) ** 1.6
    noise = 0.6 * noise + 0.4 * np.roll(noise, 1, 1)
    small = Image.fromarray((noise * 255 * brightness).astype(np.uint8))
    grey = np.array(small.resize((WIDTH, HEIGHT), Image.BILINEAR))
    grey[::4] = grey[::4] // 4 * 3
    one_colour = Image.fromarray(grey)
    return Image.merge("RGB", (one_colour, one_colour, one_colour))


def _torn(random: np.random.Generator, picture: np.ndarray, amount: float) -> np.ndarray:
    """A picture whose lines are pushed sideways, in bands."""
    if amount <= 0:
        return picture
    torn = picture.copy()
    top = 0
    while top < HEIGHT:
        band = int(random.integers(12, 150))
        torn[top:top + band] = np.roll(picture[top:top + band], int(random.normal(0, 260) * amount), 1)
        top += band
    return torn


def tear(random: np.random.Generator, before: np.ndarray, after: np.ndarray) -> Iterator[np.ndarray]:
    """From the last picture of a shot to the first of the next: it tears, and turns to static."""
    for frame in range(TEAR):
        share = (frame + 0.5) / TEAR
        strength = 1 - abs(2 * share - 1)           # most in the middle
        torn = Image.fromarray(_torn(random, before if share < 0.5 else after, strength))
        yield np.asarray(Image.blend(torn, _static(random, 0.8), 0.85 * strength))


# ---------------------------------------------------------------- the end

LINE_HEIGHT = 3                         # what the picture falls together to
FALLS_UNTIL = 0.45                      # shares of the time: the picture is a line from then on
FADES_FROM, FADES_OVER = 0.8, 0.2
GLOWS_BELOW = 200                       # so low the picture lights up what is around it


def go_out(picture: np.ndarray) -> Iterator[np.ndarray]:
    """The picture falls together into a line, and the line into a point."""
    source = Image.fromarray(picture)
    for frame in range(GOING_OUT):
        share = (frame + 1) / GOING_OUT
        falls = share < FALLS_UNTIL
        height = max(LINE_HEIGHT, int(HEIGHT * (1 - min(1, share / FALLS_UNTIL)) ** 2)) if falls else LINE_HEIGHT
        width = WIDTH if falls else max(4, int(WIDTH * (1 - (share - FALLS_UNTIL) / (1 - FALLS_UNTIL)) ** 2))
        glow = min(1.0, share / 0.35)
        small = np.asarray(source.resize((width, height), Image.BILINEAR), np.float32)
        small = np.clip(small * (1 - glow) + (225 + 30 * glow) * glow, 0, 255)
        small = small * (1 if share < FADES_FROM else (1 - share) / FADES_OVER)
        screen = np.zeros((HEIGHT, WIDTH, 3), np.uint8)
        top, left = (HEIGHT - height) // 2, (WIDTH - width) // 2
        screen[top:top + height, left:left + width] = small.astype(np.uint8)
        yield np.maximum(screen, _light_around(screen)) if height < GLOWS_BELOW else screen


def _light_around(screen: np.ndarray) -> np.ndarray:
    """The light that a bright line throws."""
    quarter = Image.fromarray(screen).resize((WIDTH // 4, HEIGHT // 4), Image.BILINEAR)
    blurred = quarter.filter(ImageFilter.GaussianBlur(7)).resize((WIDTH, HEIGHT), Image.BILINEAR)
    return np.clip(np.asarray(blurred, np.float32) * 1.6, 0, 255).astype(np.uint8)


def darkness() -> Iterator[np.ndarray]:
    """Nothing."""
    for _ in range(DARKNESS):
        yield np.zeros((HEIGHT, WIDTH, 3), np.uint8)


# ---------------------------------------------------------------- titles

def _write_spaced(draw: ImageDraw.ImageDraw, words: Words) -> None:
    """Writes a line in the middle, with its extra room between the letters."""
    font = ImageFont.truetype(FONT, words.size)
    width = sum(draw.textlength(letter, font) for letter in words.text) + words.spacing * (len(words.text) - 1)
    x = (WIDTH - width) / 2
    for letter in words.text:
        draw.text((x, words.baseline), letter, font=font, fill=words.brightness, anchor="ls")
        x += draw.textlength(letter, font) + words.spacing


def _card_picture(random: np.random.Generator, card: Card) -> np.ndarray:
    """The card at its brightest: letters with a glow, on glass that has lines."""
    mask = Image.new("L", (WIDTH, HEIGHT))
    draw = ImageDraw.Draw(mask)
    for words in card.lines:
        _write_spaced(draw, words)
    letters, glow, wide_glow, glass = (np.array(colour) for colour in card.colours)

    def blurred(smaller: int, radius: float) -> np.ndarray:
        small = mask.resize((WIDTH // smaller, HEIGHT // smaller)).filter(ImageFilter.GaussianBlur(radius))
        return np.asarray(small.resize((WIDTH, HEIGHT), Image.BICUBIC), np.float32) / 255

    text = np.asarray(mask, np.float32) / 255
    rows = 0.80 + 0.20 * np.cos(np.arange(HEIGHT) * 2 * np.pi / 6)[:, None]
    light = (text * rows)[..., None] * letters + blurred(4, 9)[..., None] * glow + blurred(8, 26)[..., None] * wide_glow
    across = ((np.arange(WIDTH) - WIDTH / 2) / 1500) ** 2
    down = ((np.arange(HEIGHT)[:, None] - HEIGHT / 2) / 800) ** 2
    back = np.exp(-(across + down))[..., None] * glass
    noise = random.random((HEIGHT, WIDTH, 1))               # without it, the dark parts would have steps
    return np.clip(light + back * rows[..., None] + noise - 0.5, 0, 255).astype(np.uint8)


def show_card(random: np.random.Generator, card: Card) -> Iterator[np.ndarray]:
    """A title card as on one of the old screens: it flickers on, trembles a little, and fades."""
    picture = _card_picture(random, card)
    tones = np.arange(256)
    for frame in range(card.frames):
        second = frame / PICTURES_PER_SECOND
        flicker = 1 if 0.10 < second < 0.14 or second > 0.2 else 0.45
        fade_in = min(1, second / 0.5) ** 1.5 * flicker
        fade_out = min(1, (card.frames - frame) / 40)
        tremble = 1 + 0.025 * np.sin(second * 2 * np.pi * 9.7) * np.sin(second * 2 * np.pi * 1.3)
        yield np.clip(tones * fade_in * fade_out * tremble + 0.5, 0, 255).astype(np.uint8)[picture]
