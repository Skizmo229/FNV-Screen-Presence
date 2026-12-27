# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""A small face for every mood, side by side in one picture: the page shows them as the buttons to pick a mood from.

The faces are drawn as `python tools/sp.py preview <face> moods` draws them. That takes some seconds for each, so the
picture is only made again when a mood or the face file has changed.
"""
from __future__ import annotations

import hashlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image

from ..faces.drawing.all_faces import FACE_CLASSES
from ..faces.preview import as_image, mood_cells
from .face_review import FaceReview
from .workspace_files import FILMS

SIZE = 192                  # of one face, in pixels: sharp enough for a phone
QUALITY = 84
THREADS = 4
MARK_LENGTH = 8


def _draw(review: FaceReview, path: Path) -> None:
    """Draws all moods into one picture."""
    face = FACE_CLASSES[review.character.name]()
    part = review.mood_part
    box = part.left, part.top, part.left + part.size, part.top + part.size
    cells = mood_cells(review.character)
    with ThreadPoolExecutor(THREADS) as pool:
        pictures = list(pool.map(lambda cell: face.picture(cell.look, with_smoke=False), cells))
    row = Image.new("RGB", (SIZE * len(cells), SIZE))
    for place, picture in enumerate(pictures):
        row.paste(as_image(picture.clip(0, 255)).crop(box).resize((SIZE, SIZE), Image.LANCZOS), (place * SIZE, 0))
    row.save(path, quality=QUALITY, method=6)


def mood_picture(review: FaceReview, drawings_digest: str) -> Path:
    """The picture with the moods of a face, in the order of its table of moods."""
    moods = repr([(name, mood) for name, mood in review.character.moods.items()])
    made_from = f"{drawings_digest} {moods} {review.mood_part} {SIZE}"
    mark = hashlib.md5(made_from.encode()).hexdigest()[:MARK_LENGTH]
    folder = FILMS / review.character.name
    path = folder / f"moods-{mark}.webp"
    if not path.exists():
        folder.mkdir(parents=True, exist_ok=True)
        for old in folder.glob("moods-*.webp"):
            old.unlink()
        _draw(review, path)
    return path
