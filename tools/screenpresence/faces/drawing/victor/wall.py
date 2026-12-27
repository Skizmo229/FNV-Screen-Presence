# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The wall behind Victor. His picture is large enough to show the wall's own structure close to his outline, so the
part that he hides is filled from as near as possible, and not evenly as for the other faces (drawing.wall)."""
from __future__ import annotations

import numpy as np
from PIL import Image
from scipy import ndimage

from ..layer import DRAWING_SIZE, SCALE, mask_of, picture_points
from .tracing import nearest_mean

CIGARETTE = [(590, 490), (640, 488), (715, 500), (718, 545), (690, 548), (610, 530)]
RIM = 6                     # points around him that his lines have darkened
BLENDED = 10                # points over which the made-up wall goes over into the real one


def draw_wall(brightness: np.ndarray, is_near_wall: np.ndarray) -> np.ndarray:
    """The whole wall, as large as a layer. brightness: the game's picture. is_near_wall: see Outlines."""
    is_figure = ndimage.zoom(np.where(is_near_wall, 0, 1).astype(np.float32), 1 / SCALE, order=1) > 0.02
    is_figure |= picture_points(mask_of(CIGARETTE)) > 0
    free = (~ndimage.binary_dilation(is_figure, iterations=RIM)).astype(np.float32)
    wall = nearest_mean(brightness, free, (5, 12, 25, 50, 100, 200), 0.25)
    wall[np.isnan(wall)] = np.nanmean(wall)
    is_made_up = ndimage.binary_dilation(free < 0.5, iterations=BLENDED)
    wall = np.where(is_made_up, ndimage.gaussian_filter(wall, 8), wall)
    wall = Image.fromarray(ndimage.gaussian_filter(wall, 1.5))
    return np.asarray(wall.resize((DRAWING_SIZE, DRAWING_SIZE), Image.BICUBIC), np.float32)
