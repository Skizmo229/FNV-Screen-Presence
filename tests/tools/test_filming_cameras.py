# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The cameras of the filming, and the scripts that hand them to the game."""
from __future__ import annotations

import math
import unittest

import numpy as np

from screenpresence.filming import camera_ways, cameras, script_lines, stage
from screenpresence.filming.cameras import EYE_HEIGHT, Point, Screen, ScreenView, View, aim, at_screen
from screenpresence.filming.checks import CHECKS
from screenpresence.filming.film import timetable
from screenpresence.filming.game_link import script_text
from screenpresence.filming.scene import Scene
from screenpresence.filming.shots import SHOTS

HEADING = View._fields.index("heading")
PITCH = View._fields.index("pitch")


def direction(view: View) -> np.ndarray:
    """Where a view looks, as a direction of length 1: east, north, up."""
    pitch, heading = math.radians(view.pitch), math.radians(view.heading)
    return np.array([math.sin(heading) * math.cos(pitch), math.cos(heading) * math.cos(pitch), -math.sin(pitch)])


class Aiming(unittest.TestCase):
    """cameras.py."""

    def test_directions(self) -> None:
        """0 is north, 90 is east, and a positive pitch looks down."""
        eye = (0, 0, EYE_HEIGHT)
        self.assertAlmostEqual(aim(eye, (0, 10, EYE_HEIGHT), 50).heading, 0)
        self.assertAlmostEqual(aim(eye, (10, 0, EYE_HEIGHT), 50).heading, 90)
        self.assertAlmostEqual(aim(eye, (-10, 0, EYE_HEIGHT), 50).heading, 270)
        self.assertAlmostEqual(aim(eye, (0, 10, EYE_HEIGHT - 10), 50).pitch, 45)
        self.assertEqual(aim(eye, (0, 10, 0), 50)[:3], (0, 0, 0))     # the feet

    def test_a_screen_is_in_the_middle(self) -> None:
        """From every side, near and far, for a small robot and a large one."""
        for scale in (0.3, 1.0):
            screen = Screen(Point(100, -200, 50), 123, scale)
            for side in (-60, 0, 45):
                for up in (-15, 0, 10):
                    with self.subTest(scale=scale, side=side, up=up):
                        view = at_screen(screen, ScreenView(150, side, up, 50))
                        eye = np.array([view.x, view.y, view.z + EYE_HEIGHT])
                        to_screen = np.array(screen.middle()) - eye
                        distance = np.linalg.norm(to_screen)
                        self.assertAlmostEqual(distance, 150 * scale)
                        np.testing.assert_allclose(direction(view), to_screen / distance, atol=1e-9)

    def test_in_front_of_a_screen(self) -> None:
        """Without an angle, the camera is where the robot looks."""
        view = at_screen(Screen(Point(0, 0, 0), 90), ScreenView(100, 0, 0, 50))
        self.assertAlmostEqual(view.x, cameras.SCREEN_FORWARD + 100)
        self.assertAlmostEqual(view.y, 0)
        self.assertAlmostEqual(view.heading, 270)

    def test_looking_lower(self) -> None:
        """Then the camera looks down more."""
        screen = Screen(Point(0, 0, 0), 0)
        level, lower = (at_screen(screen, ScreenView(100, 0, 0, 50, below)) for below in (0, 10))
        self.assertGreater(lower.pitch, level.pitch)


class Ways(unittest.TestCase):
    """camera_ways.py."""

    def test_ramp(self) -> None:
        """From 0 to 1, slow at both ends."""
        values = camera_ways.ramp(np.array([0, 1, 1.1, 2, 2.9, 3, 9]), 1, 3)
        np.testing.assert_allclose(values[[0, 1, 3, 5, 6]], [0, 0, 0.5, 1, 1])
        self.assertLess(values[2], 0.01)
        self.assertGreater(values[4], 0.99)

    def test_smooth(self) -> None:
        """A straight line stays as it is, a step gets soft, the ends stay."""
        line = np.linspace(3, 7, 100)
        np.testing.assert_allclose(camera_ways.smooth(line, 0.2), line, atol=1e-9)
        step = np.repeat([0.0, 1.0], 50)
        soft = camera_ways.smooth(step, 0.2)
        self.assertEqual(len(soft), len(step))
        self.assertAlmostEqual(soft[0], 0)
        self.assertAlmostEqual(soft[-1], 1)
        self.assertLess(np.diff(soft).max(), 0.2)

    def test_no_way_jumps(self) -> None:
        """The largest change from one view to the next stays small, also of the heading at north."""
        for scene in (*SHOTS, *CHECKS):
            if scene.camera.way is None:
                continue
            with self.subTest(name=scene.name):
                changes = np.abs(np.diff(scene.camera.way.views, axis=0)).max(0)
                self.assertLess(changes[:3].max(), 40)          # units in a twentieth of a second
                self.assertLess(changes[[PITCH, HEADING]].max(), 10)

    def test_steps(self) -> None:
        """They follow each other, while the camera is on its way."""
        for shot in SHOTS:
            steps = shot.camera.way.step_times_s if shot.camera.way else ()
            with self.subTest(name=shot.name):
                self.assertEqual(sorted(steps), list(steps))
                if steps:
                    self.assertLess(steps[-1], camera_ways.STEP_S * len(shot.camera.way.views))

    def test_round_a_screen(self) -> None:
        """From one side to the other, through the middle."""
        def from_side(side_deg: float) -> View:
            return View(side_deg, 0, 0, 0, side_deg % 360, 50)

        views = camera_ways.round_screen(from_side, (-60, 60), 10).views
        self.assertAlmostEqual(views[0][0], -60)
        self.assertAlmostEqual(views[len(views) // 2][0], 0, places=6)
        self.assertAlmostEqual(views[-1][0], 60)
        np.testing.assert_allclose(np.diff(views[:, HEADING]), np.diff(views[:, 0]), atol=1e-9)


class Scripts(unittest.TestCase):
    """Every script of every scene is one that the game can read: script_text refuses a longer one."""

    def check(self, scene: Scene) -> None:
        """The ones that get a scene ready."""
        script_text(scene.place.travel(scene.hour))
        script_text(stage.set_up_lines(scene))
        for script in stage.way_scripts(scene.camera):
            script_text(script)

    def test_shots(self) -> None:
        """Of the trailer."""
        for shot in SHOTS:
            with self.subTest(name=shot.name):
                self.check(shot)
                for cue in timetable(shot):
                    script_text(cue.script)

    def test_checks(self) -> None:
        """And of the checks."""
        for check in CHECKS:
            with self.subTest(name=check.name):
                self.check(check)
                for script in (check.before, check.guest, check.after, *(cue.script for cue in check.cues)):
                    if script:
                        script_text(script)

    def test_a_whole_way_is_handed_over(self) -> None:
        """Every number of it, and every step."""
        camera = SHOTS[0].camera
        lines = [line for script in stage.way_scripts(camera) for line in script]
        self.assertEqual(len(lines), camera.way.views.size + len(camera.way.step_times_s))
        self.assertEqual(len(lines), len(set(lines)))

    def test_declarations_come_first(self) -> None:
        """Wherever they stand."""
        lines = [*script_lines.declare("rWho"), "rWho.Enable", *script_lines.declare("rMark"), "rMark.Disable"]
        self.assertEqual(script_text(lines), "ref rWho\nref rMark\nrWho.Enable\nrMark.Disable\n")

    def test_scripts_the_game_cannot_read(self) -> None:
        """Too long, not plain letters, or a variable twice."""
        for lines in (["x" * 600], ["Player.Say 1"] * 2000, ["caf\u00e9"], ["ref rWho", "ref rWho"]):
            with self.subTest(first=lines[0][:20]):
                with self.assertRaises(ValueError):
                    script_text(lines)


if __name__ == "__main__":
    unittest.main()
