# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The idle, _idle.mp4: the loop for when nobody talks to him.

It is made in two steps from a video for which the generator got only silence, so that he just waits:

    make    finds the stretch that loops best, turns its end into its beginning, and lets his head sway a little,
            which the generator doesn't do without a voice
    mend    takes out half blinks. The generator lets him half shut his eyes now and then and open them again. Where
            that would leave him without a blink for too long, one of the idle's own whole blinks goes there instead.
            Nothing but his eyes, brows and the creases around them changes (blink_editor.py).

After that the still picture has to be made again (still_picture.py), and _late.txt (eyes.py).
"""
from __future__ import annotations

import subprocess
from collections.abc import Sequence
from pathlib import Path
from typing import NamedTuple

import numpy as np
import torch

from ..ffmpeg import run_ffmpeg
from . import folders, hands
from .bending import DEVICE, align
from .blink_editor import BlinkEditor, eye_part
from .blinks import AROUND, GREEN, Blink
from .cutting import IDLE_PREFIX, screen_filters
from .eyes import OPEN, openness, read_pictures, usual_face
from .morphing import JOIN_S, join, join_length, require_program
from .screens import HOUSE, SCREENS
from .stretches import Stretch
from .sway import Sway, idle_moves
from .video import BYTES_PER_PIXEL, FROM_YUV, IDLE_VIDEO, VIDEO_SUFFIXES, PictureWriter, probe, size_after
from .waits import OpennessMeter

BIG_SCREEN = SCREENS["lucky38"]

# ---- make: the loop ----

TRIM_S = 5.0                # so much of the video may be left out at either end, to make it loop well
TRIM_COST = 0.02            # brightness difference that a second more of video is worth


def _loop_cost(small: np.ndarray, begin: int, end: int, shared: int, fps: float) -> float:
    """How bad a loop is in which the pictures from `end` on turn into those from `begin` on."""
    apart = np.abs(small[end:end + shared:3] - small[begin:begin + shared:3]).mean()
    return apart + (len(small) - (end + shared - begin)) / fps * TRIM_COST


def find_loop(video: Stretch, filters: str) -> Stretch:
    """The part of the video that loops best: at its end he looks and moves like at its start, with his eyes open."""
    eyes = HOUSE.eyes
    pictures = video.read_grey(filters, eyes.width, eyes.height)
    shared = round(JOIN_S * video.fps)
    trim = round(min(TRIM_S, video.count / video.fps / 6) * video.fps)
    usual = usual_face(pictures)
    shut = np.zeros(video.count, bool)
    for index in (*range(trim + shared), *range(video.count - trim, video.count)):
        shut[index] = openness(pictures[index], usual, eyes) < OPEN
    small = pictures[:, ::2, ::2]
    begins = [index for index in range(trim) if not shut[index:index + shared].any()]
    last = video.count - shared
    ends = [index for index in range(video.count - trim, last + 1) if not shut[index:index + shared].any()]
    if not begins or not ends:
        raise SystemExit("there is no place to join the idle: his eyes are shut wherever it could loop")
    cost, begin, end = min((_loop_cost(small, a, b, shared, video.fps), a, b) for a in begins for b in ends)
    count = end + shared - begin
    print(f"loops from {begin / video.fps:.2f} s, {count / video.fps:.2f} s long; the ends differ by {cost:.1f}")
    return video.part(begin, count)


def write_loop(loop: Stretch, filters: str, path: Path) -> None:
    """Writes the idle: his head sways, and the end turns into the beginning.

    It is read and written picture by picture, as all of it doesn't fit into memory.
    """
    width, height = size_after(filters)
    size = width * height * BYTES_PER_PIXEL
    shared = join_length(loop.count, loop.fps)
    count = loop.count - shared
    sway = Sway(width, height, idle_moves(count, loop.fps))
    command = ["ffmpeg", "-hide_banner", "-loglevel", "error", *map(str, loop.raw_command(filters, "bgr0"))]
    reader = subprocess.Popen(command, stdout=subprocess.PIPE)
    with PictureWriter(path, width, height, loop.fps, IDLE_VIDEO) as writer:
        beginning = reader.stdout.read(shared * size)
        for _ in range(loop.count - 2 * shared):
            writer.write(sway.bend(reader.stdout.read(size), writer.count))
        ending = reader.stdout.read(shared * size)
        if reader.wait() or len(ending) != shared * size:
            raise SystemExit(f"{loop.video}: couldn't read {loop.count} pictures")
        turned = join(ending, beginning, width, height)
        for index in range(shared):
            writer.write(sway.bend(turned[index * size:(index + 1) * size], writer.count))
    print(f"{path}: {count / loop.fps:.1f} s")


def newest_silent_video() -> Path:
    """The newest generated video in which he only waits."""
    folder = folders.videos() / BIG_SCREEN.generated
    found = [path for path in folder.glob(f"{IDLE_PREFIX}*") if path.suffix.lower() in VIDEO_SUFFIXES]
    if not found:
        raise SystemExit(f"there is no video {IDLE_PREFIX}*.mp4 in {folder}")
    return max(found, key=lambda path: path.stat().st_mtime)


def make(path: Path, video: Path | None = None) -> None:
    """The step "idle": makes the idle from a video in which he only waits."""
    require_program()
    video = video or newest_silent_video()
    info = probe(video)
    count = int(info.seconds * info.fps)
    still = hands.still_body(BIG_SCREEN.portrait)
    state = hands.judge(hands.find(video, still), 0, count, info.fps)
    print(f"{video.name}: {info.seconds:.2f} s, hands: {state}")
    if state == hands.REFUSED:
        raise SystemExit("a hand reaches his head or neck: generate it again")
    whole = Stretch(video, 0, count, info.fps, still if state == hands.HIDDEN else None)
    filters = screen_filters(BIG_SCREEN)
    write_loop(find_loop(whole, filters), filters, path)


# ---- mend: the half blinks ----

MOST_PICTURES = 5000        # of an idle that is mended
WIDE_OPEN = 0.93            # openness: below this his eyes aren't quite open
WHOLE_BLINK = 0.64          # a whole blink gets below this
MOST_GAP = 3                # pictures between two parts of the same blink
LONGER = 2                  # so many pictures before and after a half blink are changed too
MARGIN = 12                 # ... and so many are read, for a whole blink to go there
MOST_WITHOUT_BLINK_S = 6.5


class Spell(NamedTuple):
    """A time in which his eyes aren't quite open: the first and the last picture, and how open they are at least."""

    first: int
    last: int
    openness: float

    @property
    def middle(self) -> float:
        """When it is, in pictures."""
        return (self.first + self.last) / 2

    @property
    def is_whole(self) -> bool:
        """Whether it is a whole blink."""
        return self.openness < WHOLE_BLINK

    def __str__(self) -> str:
        return f"{self.first}-{self.last} ({self.openness:.2f})"


def measure_openness(video: Path, meter: OpennessMeter) -> np.ndarray:
    """How open his eyes are in each picture of a video."""
    return meter.measure(torch.tensor(read_pictures(video, MOST_PICTURES, HOUSE.eyes), device=DEVICE))


def find_spells(openness_of: np.ndarray) -> list[Spell]:
    """Every time when his eyes aren't quite open."""
    spans: list[list[int]] = []
    for index in map(int, np.flatnonzero(openness_of < WIDE_OPEN)):
        if spans and index - spans[-1][1] <= MOST_GAP:
            spans[-1][1] = index
        else:
            spans.append([index, index])
    return [Spell(first, last, float(openness_of[first:last + 1].min())) for first, last in spans]


def _read_frames(video: Path, first: int, count: int) -> list[torch.Tensor]:
    """These pictures of a video, as blink_editor.py wants them."""
    info = probe(video)
    start_s = max(0.0, (first - 0.5) / info.fps)
    arguments = ["-ss", f"{start_s:.5f}", "-i", video, "-frames:v", str(count), "-vf", FROM_YUV]
    raw = run_ffmpeg([*arguments, "-f", "rawvideo", "-pix_fmt", "bgr0", "-"])
    pictures = np.frombuffer(raw, np.uint8).reshape(count, info.height, info.width, BYTES_PER_PIXEL)
    return [torch.tensor(picture.copy(), device=DEVICE).float().permute(2, 0, 1) for picture in pictures]


def _own_blink(video: Path, spell: Spell, editor: BlinkEditor) -> Blink:
    """One of the idle's own whole blinks, as one that can be put elsewhere."""
    count = spell.last - spell.first + 1 + 2 * AROUND
    pictures = torch.stack([eye_part(frame) for frame in _read_frames(video, spell.first - AROUND, count)])
    green = pictures[:, GREEN]
    around = editor.places(green[:1]).around
    return Blink(f"idle {spell.first}", pictures, align(green, green[:1], around))


def _needs_blink(spell: Spell, later: Sequence[Spell], blinks: Sequence[float], count: int, fps: float) -> bool:
    """Whether he would go without a blink for too long if his eyes just stayed open here."""
    others = sorted([*blinks, *(blink + count for blink in blinks)])        # the idle repeats
    before = max((blink for blink in others if blink < spell.middle), default=max(blinks) - count)
    after = min([other.middle for other in later] + [blink for blink in others if blink > spell.middle])
    longest = max(after - before, spell.middle - before)
    return longest / fps > MOST_WITHOUT_BLINK_S


def _write_mended(idle: Path, path: Path, changed: dict[int, bytes], count: int) -> None:
    """Writes the idle with these pictures instead of its own."""
    info = probe(idle)
    size = info.width * info.height * BYTES_PER_PIXEL
    command = ["ffmpeg", "-v", "error", "-i", str(idle), "-vf", FROM_YUV, "-f", "rawvideo", "-pix_fmt", "bgr0", "-"]
    reader = subprocess.Popen(command, stdout=subprocess.PIPE)
    with PictureWriter(path, info.width, info.height, info.fps, IDLE_VIDEO) as writer:
        for index in range(count):
            picture = reader.stdout.read(size)
            writer.write(changed.get(index, picture))
        if reader.wait():
            raise SystemExit(f"{idle}: ffmpeg failed")


def mend(idle: Path, path: Path) -> None:
    """The step "mend-idle": takes the half blinks out of an idle."""
    fps = probe(idle).fps
    meter = OpennessMeter()
    openness_of = measure_openness(idle, meter)
    count, spells = len(openness_of), find_spells(openness_of)
    whole = [spell for spell in spells if spell.is_whole]
    half = [spell for spell in spells if not spell.is_whole]
    print("whole blinks:", *whole, "| half ones:", *half)
    editor = BlinkEditor(folders.inputs() / BIG_SCREEN.tint)
    own = [_own_blink(idle, spell, editor) for spell in whole]
    blinks = [spell.middle for spell in whole]      # when he will blink in the end
    changed: dict[int, bytes] = {}
    for index, spell in enumerate(half):
        first, end = max(0, spell.first - MARGIN), min(count, spell.last + MARGIN + 1)
        frames = _read_frames(idle, first, end - first)
        editor.keep_open(frames, spell.first - LONGER - first, spell.last + LONGER - first)
        if _needs_blink(spell, half[index + 1:], blinks, count, fps):
            blink = own[(len(blinks) - len(whole)) % len(own)]
            at = round(spell.middle - len(blink) / 2) - first
            off = editor.put(frames, max(0, min(at, len(frames) - len(blink))), blink)
            blinks.append(spell.middle)
            print(f"{spell}: blink {blink.name}, off by {off:.1f}")
        else:
            print(f"{spell}: his eyes stay open")
        for offset, frame in enumerate(frames):
            pixels = frame.round().clamp(0, 255).byte().permute(1, 2, 0).cpu().numpy()
            changed[first + offset] = pixels.tobytes()
    _write_mended(idle, path, changed, count)
    left = find_spells(measure_openness(path, meter))
    print("now:", *left, "| he blinks at", *(f"{blink / fps:.1f} s" for blink in sorted(blinks)))
