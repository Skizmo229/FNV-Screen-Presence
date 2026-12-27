# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Rows of steps, or of other moments, that have something in common."""
from __future__ import annotations

from collections.abc import Sequence

import numpy as np


def runs_of(flags: Sequence[bool] | np.ndarray) -> list[range]:
    """The places of each row of flags that are set without a gap."""
    edges = np.flatnonzero(np.diff(np.r_[False, np.asarray(flags, bool), False]))
    return [range(int(start), int(end)) for start, end in zip(edges[::2], edges[1::2])]
