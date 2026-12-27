# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Bends a picture of his eyes until it lies on another one.

A bend is a picture of shifts: at x, the bent picture shows what the original has at x + bend(x). It is described by a
few numbers: a shift, a stretch in each direction, and three curves that a nod or a turn of the head needs; where a face
has to fit exactly, also by the knots of a net laid over the picture.

Everything here works on one part of a picture of 1728 x 1080, the one around his eyes (EYE_PART), on the graphics card
if there is one. Tensors of pictures have the shape pictures x colours x height x width.
"""
from __future__ import annotations

import functools
from typing import NamedTuple

import torch
import torch.nn.functional as functional

DEVICE = "cuda" if torch.cuda.is_available() else "cpu"

TERMS = 6                   # numbers of a whole bend, for each direction: shift, across, down, three curves
STRAIGHT_TERMS = 3          # without the curves
Net = tuple[int, int]       # rows and columns of knots


class Part(NamedTuple):
    """A part of a picture."""

    top: int
    left: int
    height: int
    width: int


EYE_PART = Part(330, 540, 360, 610)


class Grid(NamedTuple):
    """The coordinates of every pixel of the part."""

    x: torch.Tensor
    y: torch.Tensor


@functools.cache
def grid() -> Grid:
    """The coordinates, made once."""
    rows = torch.arange(EYE_PART.height, device=DEVICE).float()
    columns = torch.arange(EYE_PART.width, device=DEVICE).float()
    y, x = torch.meshgrid(rows, columns, indexing="ij")
    return Grid(x, y)


def blur(pictures: torch.Tensor, sigma: float) -> torch.Tensor:
    """A Gaussian blur; the pixels at the border go on outside."""
    reach = int(sigma * 3)
    weights = torch.exp(-(torch.arange(-reach, reach + 1, device=DEVICE) / sigma) ** 2 / 2)
    weights = (weights / weights.sum())[None, None]
    colours = pictures.shape[1]
    padded = functional.pad(pictures, (reach, reach, 0, 0), mode="replicate")
    pictures = functional.conv2d(padded, weights[:, :, None].expand(colours, 1, 1, -1), groups=colours)
    padded = functional.pad(pictures, (0, 0, reach, reach), mode="replicate")
    return functional.conv2d(padded, weights[:, :, :, None].expand(colours, 1, -1, 1), groups=colours)


def bent(pictures: torch.Tensor, bends: torch.Tensor, mode: str = "bilinear") -> torch.Tensor:
    """The pictures, bent. One picture can be given many bends, and many pictures one."""
    places = torch.stack([grid().x, grid().y])[None] + bends
    x = (places[:, 0] + 0.5) * 2 / EYE_PART.width - 1
    y = (places[:, 1] + 0.5) * 2 / EYE_PART.height - 1
    spots = torch.stack([x, y], -1)
    count = max(len(pictures), len(spots))
    return functional.grid_sample(
        pictures.expand(count, -1, -1, -1),
        spots.expand(count, -1, -1, -1),
        mode=mode,
        padding_mode="border",
        align_corners=False,
    )


def combined(first: torch.Tensor, second: torch.Tensor) -> torch.Tensor:
    """The bend that does the same as bending with the second one, and the result with the first one."""
    return first + bent(second.expand(len(first), -1, -1, -1), first)


def bends_from_numbers(numbers: torch.Tensor) -> torch.Tensor:
    """The bends without a net that these numbers describe: bends x 2 x up to TERMS -> bends x 2 x height x width."""
    u, v = (grid().x - EYE_PART.width / 2) / 200, (grid().y - 150) / 120
    curves = torch.stack([torch.ones_like(u), u, v, u * v, u * u, v * v])
    return torch.einsum("nkt,thw->nkhw", numbers, curves[:numbers.shape[2]])


class Ways(NamedTuple):
    """All the ways in which a bend can go, and what they cost."""

    full: torch.Tensor          # ways x height x width: the shift for each number
    sparse: torch.Tensor        # the same at every n-th pixel, as ways x pixels
    stiffness: torch.Tensor     # ways x ways: what it costs to go them


@functools.cache
def _ways(terms: int, net: Net | None, every: int) -> Ways:
    """The ways of a bend with so many terms, and with a net also those of each of its knots."""
    straight = torch.eye(terms, device=DEVICE)[:, None].expand(-1, 2, -1)
    full = bends_from_numbers(straight)[:, 0]
    knots = net[0] * net[1] if net else 0
    everything = torch.eye(terms + knots, device=DEVICE)
    stiffness = everything * 1e-6
    if net:
        each_knot = torch.eye(knots, device=DEVICE).view(-1, 1, *net)
        size = (EYE_PART.height, EYE_PART.width)
        shapes = functional.interpolate(each_knot, size, mode="bicubic", align_corners=True)[:, 0]
        full = torch.cat([full, shapes])
        # Neighbours should go the same way
        laid_out = everything[terms:].view(*net, -1)
        apart = torch.cat([laid_out.diff(dim=0).flatten(0, 1), laid_out.diff(dim=1).flatten(0, 1)])
        small = torch.diag(torch.tensor([0.0] * terms + [2e-4] * knots, device=DEVICE))
        stiffness = stiffness + apart.T @ apart / len(apart) + small
    return Ways(full, full[:, ::every, ::every].flatten(1), stiffness)


def _rough_shift(pictures: torch.Tensor, target: torch.Tensor, weights: torch.Tensor) -> torch.Tensor:
    """Roughly how far each picture has to be shifted, from small copies: pictures x (across, down)."""
    small, small_target, small_weights = (
        functional.avg_pool2d(blur(each, 3), 6) for each in (pictures, target, weights)
    )
    middle = (..., slice(10, -10), slice(14, -14))
    size = small_target[middle].shape
    spots = small[:, 0].unfold(1, size[2], 1).unfold(2, size[3], 1)
    errors = (spots - small_target[middle][:, :, None]).abs() * small_weights[middle][:, :, None]
    best = errors.mean((3, 4)).flatten(1).argmin(1)
    return torch.stack([(best % spots.shape[2] - 14) * 6.0, (best // spots.shape[2] - 10) * 6.0], 1)


class _Level(NamedTuple):
    """The pictures at one degree of sharpness, with what _improve() needs. The last three are pictures x pixels."""

    ways: Ways
    stiffness: torch.Tensor
    every: int                  # only every n-th pixel in each direction is compared
    pictures: torch.Tensor
    target: torch.Tensor
    weights: torch.Tensor


def _level(
    pictures: torch.Tensor, target: torch.Tensor, weights: torch.Tensor, ways: Ways, softness: float, sigma: float,
    every: int,
) -> _Level:
    """Blurs the pictures and picks the pixels to compare."""
    shares = weights[..., ::every, ::every].flatten(1)
    return _Level(
        ways=ways,
        stiffness=torch.block_diag(ways.stiffness, ways.stiffness) * softness,
        every=every,
        pictures=blur(pictures, sigma),
        target=blur(target, sigma)[..., ::every, ::every].flatten(1),
        weights=shares / shares.sum(1, keepdim=True),
    )


def _improve(numbers: torch.Tensor, base: torch.Tensor, level: _Level) -> torch.Tensor:
    """One step of the Gauss-Newton method: better numbers for the bends. A large difference counts only once."""
    ways, every = level.ways, level.every
    per_direction = len(ways.full)
    bends = base + torch.einsum("nkt,thw->nkhw", numbers.view(-1, 2, per_direction), ways.full)
    now = bent(level.pictures, bends)
    slope_x = functional.pad((now[..., 2:] - now[..., :-2]) / 2, (1, 1))
    slope_y = functional.pad((now[..., 2:, :] - now[..., :-2, :]) / 2, (0, 0, 1, 1))
    now, slope_x, slope_y = (each[..., ::every, ::every].flatten(1) for each in (now, slope_x, slope_y))
    error = now - level.target
    changes = torch.cat([slope_x[:, None] * ways.sparse, slope_y[:, None] * ways.sparse], 1)
    weighted = changes * (level.weights * 3 / torch.sqrt(error * error + 9))[:, None]
    gradient = (weighted @ error[..., None])[..., 0] + numbers @ level.stiffness
    ridge = torch.eye(2 * per_direction, device=DEVICE) * 1e-4
    curvature = weighted @ changes.transpose(1, 2) + level.stiffness + ridge
    return numbers - torch.linalg.solve(curvature, gradient[..., None])[..., 0]


class _Solution(NamedTuple):
    """Numbers (bends x 2 x ways), the shape that each number stands for, and the bends they are added to."""

    numbers: torch.Tensor
    shapes: torch.Tensor
    base: torch.Tensor


def _solve(
    pictures: torch.Tensor,
    target: torch.Tensor,
    weights: torch.Tensor,
    terms: int,
    net: Net | None,
    start: torch.Tensor | None,
) -> _Solution:
    """Finds the bends for align() and align_numbers()."""
    count = len(pictures)
    pictures, target = (each - blur(each, 25) for each in (pictures, target))       # the light may differ
    target, weights = target.expand(count, -1, -1, -1), weights.expand(count, -1, -1, -1)
    per_direction = terms + (net[0] * net[1] if net else 0)
    if start is None:
        shift = _rough_shift(pictures, target, weights)[:, :, None]
        numbers = torch.cat([shift, torch.zeros(count, 2, per_direction - 1, device=DEVICE)], 2).flatten(1)
        base = torch.zeros(1, 2, EYE_PART.height, EYE_PART.width, device=DEVICE)
    else:
        numbers, base = torch.zeros(count, 2 * per_direction, device=DEVICE), start
    softness = 60.0 if net else 0.06
    for steps, sigma, every in ((10, 7, 4), (8, 3.5, 4), (6, 1.7, 3)):              # from blurred to sharp
        ways = _ways(terms, net, every)
        level = _level(pictures, target, weights, ways, softness, sigma, every)
        for _ in range(steps):
            numbers = _improve(numbers, base, level)
    return _Solution(numbers.view(count, 2, per_direction), ways.full, base)


def align(
    pictures: torch.Tensor,
    target: torch.Tensor,
    weights: torch.Tensor,
    *,
    terms: int = TERMS,
    net: Net | None = None,
    start: torch.Tensor | None = None,
) -> torch.Tensor:
    """The bends that lay each of the pictures on the target; both have one colour.

    weights: what matters, seen in the target. start: bends to begin with; without them it finds out by itself roughly
    where the pictures belong.
    """
    found = _solve(pictures, target, weights, terms, net, start)
    return found.base + torch.einsum("nkt,thw->nkhw", found.numbers, found.shapes)


def align_numbers(pictures: torch.Tensor, target: torch.Tensor, weights: torch.Tensor) -> torch.Tensor:
    """The same as numbers for bends_from_numbers(), to keep them in a file."""
    return _solve(pictures, target, weights, TERMS, None, None).numbers


def difference(pictures: torch.Tensor, target: torch.Tensor, weights: torch.Tensor) -> list[float]:
    """How much each of the pictures differs from the target where it matters, in steps of brightness (0 to 255)."""
    apart = (blur(pictures, 1.2) - blur(target, 1.2)).abs()
    return ((apart * weights).sum((1, 2, 3)) / weights.sum((1, 2, 3))).tolist()
