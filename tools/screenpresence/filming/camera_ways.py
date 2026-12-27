# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Cameras that follow a way: one view every STEP_S seconds, between which the game goes on softly (Track.gek).

    walk_to_victor      out of Doc Mitchell's door, through the gate and down the road, to Victor
    walk_to_house       from the elevator of the penthouse down the stairs, to Mr. House's screen
    thrown_back         from one view to another, until something blows up
    round_screen        round a screen, from one side to the other

The ways that are walked are in way_points/: points on the ground, from the game's own data. A walk gets going and stops
softly, the eye goes up and down with the steps, and it looks down the way first and then at whom it is walking to.
"""
from __future__ import annotations

import json
from collections.abc import Callable, Sequence
from dataclasses import dataclass
from pathlib import Path
from typing import NamedTuple

import numpy as np

from .cameras import EYE_HEIGHT, Screen, View, aim, ahead

STEP_S = 0.05                       # from one view to the next
WAY_POINTS = Path(__file__).parent / "way_points"
WIDE, NARROW = 75, 50               # field of view while walking, and in front of a screen
LOOK_DISTANCE = 100                 # how far away the point is that a direction is turned into
MEAN_OF_BOBBING = 0.64              # of |sin|: the eye goes as far up as down


class CameraWay(NamedTuple):
    """What the game gets: a row for every moment (the numbers of a View), and when a foot comes down."""

    views: np.ndarray
    step_times_s: tuple[float, ...] = ()


@dataclass(frozen=True)
class Gait:
    """How somebody walks."""

    starts_s: float
    speed: float                    # units a second
    stride: float                   # from one step to the next
    speeding_up_s: float
    slowing_down_s: float
    bobbing: float                  # how far the eye goes up and down
    softness_s: tuple[float, float, float]      # over what time corners and bumps of the way are rounded: x, y, z


class Walked(NamedTuple):
    """A walk, moment by moment."""

    times_s: np.ndarray
    distances: np.ndarray           # how far he has come
    length: float                   # of the whole way
    end_s: float                    # when he stands still again
    eyes: np.ndarray
    step_times_s: tuple[float, ...]
    points_at: Callable[[np.ndarray], np.ndarray]       # the points of the way at these distances


VICTOR_GAIT = Gait(1.9, 345.0, 118.0, 1.1, 1.5, 1.7, (0.22, 0.22, 0.16))
HOUSE_GAIT = Gait(0.3, 330.0, 112.0, 0.9, 1.5, 1.5, (0.26, 0.26, 0.18))


# ---------------------------------------------------------------- numbers over time

def moments(seconds: float) -> np.ndarray:
    """The times of the views of a way."""
    return np.arange(0, seconds + STEP_S, STEP_S)


def ramp(times: np.ndarray, start: float, end: float) -> np.ndarray:
    """From 0 at the start to 1 at the end, slow at both."""
    share = np.clip((np.asarray(times, float) - start) / (end - start), 0, 1)
    return share * share * (3 - 2 * share)


def smooth(values: np.ndarray, seconds: float) -> np.ndarray:
    """Softens values over time (a Gaussian of that width); the two ends stay where they are."""
    reach = int(4 * seconds / STEP_S)
    weights = np.exp(-0.5 * (np.arange(-reach, reach + 1) * STEP_S / seconds) ** 2)
    values = np.asarray(values, float)
    mirrored_start = 2 * values[0] - values[reach:0:-1]
    mirrored_end = 2 * values[-1] - values[-2:-reach - 2:-1]
    return np.convolve(np.concatenate([mirrored_start, values, mirrored_end]), weights / weights.sum(), "valid")


def _unit(directions: np.ndarray) -> np.ndarray:
    """Directions with a length of 1."""
    return directions / np.linalg.norm(directions, axis=1)[:, None]


def _turned(look: np.ndarray, towards: np.ndarray, share: np.ndarray) -> np.ndarray:
    """Directions that turn from one to another."""
    return _unit(look * (1 - share) + _unit(towards) * share)


def _softened(look: np.ndarray, seconds: float) -> np.ndarray:
    """Directions without jerks."""
    return _unit(np.array([smooth(column, seconds) for column in look.T]).T)


def _views(eyes: np.ndarray, targets: np.ndarray, fields_of_view: np.ndarray) -> np.ndarray:
    """The views from eyes to targets. The heading runs on past 360 instead of jumping back to 0."""
    views = np.array([aim(eye, target, field) for eye, target, field in zip(eyes, targets, fields_of_view)])
    return _without_jumps(views)


def _without_jumps(views: np.ndarray) -> np.ndarray:
    """Views whose headings never jump by a full turn."""
    heading = View._fields.index("heading")
    views[:, heading] = np.degrees(np.unwrap(np.radians(views[:, heading])))
    return views


# ---------------------------------------------------------------- walking

def _read_way(name: str) -> np.ndarray:
    """The points of a way on the ground, x, y, z."""
    return np.array(json.loads((WAY_POINTS / f"{name}.json").read_text(encoding="ascii")))


def _walk(way: np.ndarray, gait: Gait, seconds: float) -> Walked:
    """Walks along a way and then stands there, so many seconds in all."""
    along = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(way[:, :2], axis=0).T))])
    length = along[-1]
    times = moments(seconds)
    at_full_speed_s = length / gait.speed - (gait.speeding_up_s + gait.slowing_down_s) / 2
    slows_down_s = gait.starts_s + gait.speeding_up_s + at_full_speed_s
    end_s = slows_down_s + gait.slowing_down_s
    getting_going = ramp(times, gait.starts_s, gait.starts_s + gait.speeding_up_s)
    speeds = gait.speed * getting_going * (1 - ramp(times, slows_down_s, end_s))
    distances = np.concatenate([[0], np.cumsum((speeds[1:] + speeds[:-1]) / 2 * STEP_S)])
    distances *= length / distances[-1]

    def points_at(places: np.ndarray) -> np.ndarray:
        return np.array([np.interp(places, along, way[:, axis]) for axis in range(3)]).T

    feet = np.array([smooth(column, width) for column, width in zip(points_at(distances).T, gait.softness_s)]).T
    swing = np.abs(np.sin(np.pi * distances / gait.stride)) - MEAN_OF_BOBBING
    bobbing = gait.bobbing * swing * speeds / gait.speed
    eyes = feet + np.array([0, 0, EYE_HEIGHT]) + np.outer(bobbing, [0, 0, 1])
    step_distances = np.arange(1, int(length / gait.stride) + 1) * gait.stride
    step_times = tuple(round(float(time), 2) for time in np.interp(step_distances, distances, times))
    return Walked(times, distances, length, end_s, eyes, step_times, points_at)


def _down_the_way(walked: Walked, distance: float, below_eye: float, dip: float) -> np.ndarray:
    """The points he looks at while he walks: so far ahead of him.

    dip: how much of the way down the eyes follow. With less than all of it they stay on what is ahead, and not on the
    ground, where it goes downhill.
    """
    front = walked.points_at(np.minimum(walked.distances + distance, walked.length))
    front = front + np.array([0, 0, EYE_HEIGHT - below_eye])
    front[:, 2] = walked.eyes[:, 2] + (front[:, 2] - walked.eyes[:, 2]) * dip
    return front


def _narrowing(walked: Walked, before_end_s: float, after_end_s: float) -> np.ndarray:
    """The field of view gets narrower around the end of the walk."""
    return WIDE - (WIDE - NARROW) * ramp(walked.times_s, walked.end_s - before_end_s, walked.end_s + after_end_s)


def walk_to_victor(victor: Screen, seconds: float) -> CameraWay:
    """Leaves Doc Mitchell's house and walks up to Victor.

    As in the game: he stands in the door, with the light that blinds at first, and then goes through the gate, down the
    drive and along the road.
    """
    way = _read_way("goodsprings")
    way = way[way[:, 1] > victor.position.y + 30 + 104]     # to a little more than a metre before the screen
    walked = _walk(way, VICTOR_GAIT, seconds)
    eyes = walked.eyes
    town = np.array(ahead(eyes[0], 75, 600, -40))           # what the door looks out on
    front = _down_the_way(walked, 520, 26, 0.4)
    to_way = ramp(walked.times_s, VICTOR_GAIT.starts_s - 0.2, VICTOR_GAIT.starts_s + 1.6)[:, None]
    to_victor = ramp(walked.distances, walked.length * 0.42, walked.length * 0.74)[:, None]
    look = _turned(_unit(town - eyes), front - eyes, to_way)
    look = _turned(look, np.array(victor.middle()) + np.array([0, 0, -2]) - eyes, to_victor)
    look = _softened(look, 0.28)
    fields_of_view = _narrowing(walked, 2.6, 0.6)
    eyes[:, 1] -= 14 * ramp(walked.times_s, walked.end_s, seconds)      # still a little nearer while he talks
    return CameraWay(_views(eyes, eyes + look * LOOK_DISTANCE, fields_of_view), walked.step_times_s)


def walk_to_house(house: Screen, last_view: View, seconds: float) -> CameraWay:
    """Comes out of the elevator, goes down the stairs to Mr. House's screen, and slowly nearer while he speaks.

    last_view: where the camera would be 2.5 seconds after the end.
    """
    walked = _walk(_read_way("penthouse"), HOUSE_GAIT, seconds)
    eyes = walked.eyes
    front = _down_the_way(walked, 420, 14, 0.5)
    to_house = ramp(walked.distances, walked.length * 0.42, walked.length * 0.68)[:, None]
    look = _turned(_unit(front - eyes), np.array(house.middle()) - np.array([0, 0, 6]) - eyes, to_house)
    look = _softened(look, 0.30)
    views = _views(eyes, eyes + look * LOOK_DISTANCE, _narrowing(walked, 2.4, 0.8))
    # From where the walk ends to right in front of him: it comes from a little to the side.
    walk_ends = views[-1].copy()
    nearest = np.array(last_view)
    heading = View._fields.index("heading")
    nearest[heading] = walk_ends[heading] + (nearest[heading] - walk_ends[heading] + 180) % 360 - 180
    share = ramp(walked.times_s, walked.end_s - 0.3, seconds + 2.5)[:, None]
    return CameraWay(views + (nearest - walk_ends) * share, walked.step_times_s)


# ---------------------------------------------------------------- other ways

class Shake(NamedTuple):
    """How one of a view's numbers trembles."""

    strength: float
    per_second: float
    phase: float


# x, y, z, pitch, heading
EXPLOSION_SHAKES = (
    Shake(1, 7.1, 1.0), Shake(1, 8.3, 2.1), Shake(1.5, 9.2, 0.3), Shake(0.5, 8.9, 1.7), Shake(0.5, 7.7, 0.9),
)


def thrown_back(start: View, end: View, thrown_to: View, explosion_s: float, seconds: float) -> CameraWay:
    """From start to end until something blows up: then thrown back and shaken, and then still, to watch.

    The game shakes the camera more than this when it does it itself.
    """
    times = moments(seconds)
    first, second, last = (np.array(view, float) for view in (start, end, thrown_to))
    share = ramp(times, 0, explosion_s + 0.4)[:, None]
    back = (1 - np.exp(-np.maximum(times - explosion_s - 0.05, 0) / 0.30))[:, None]
    views = (first + (second - first) * share) * (1 - back) + last * back
    since_s = np.maximum(times - explosion_s, 0)
    fading = np.exp(-since_s / 0.45) * (times > explosion_s)
    for column, shake in enumerate(EXPLOSION_SHAKES):
        views[:, column] += shake.strength * fading * np.sin(2 * np.pi * shake.per_second * since_s + shake.phase)
    return CameraWay(views)


def round_screen(view_from: Callable[[float], View], sides_deg: Sequence[float], seconds: float) -> CameraWay:
    """Round a screen, from one side to the other, with a rest at each end and in the middle.

    view_from: the view for a number of degrees to the side.
    """
    first, last = sides_deg
    times = moments(seconds)
    rest_s = 0.8
    to_middle = ramp(times, rest_s, seconds * 0.5 - 0.2)
    to_other_side = ramp(times, seconds * 0.5 + 0.2, seconds - rest_s)
    sides = first + (last - first) * (0.5 * to_middle + 0.5 * to_other_side)
    return CameraWay(_without_jumps(np.array([view_from(side) for side in sides])))
