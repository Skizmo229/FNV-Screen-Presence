# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Films the mod in the running game by itself, cuts a trailer, and looks at what no test can show. See docs/FILMING.md.

What is filmed:
    cameras         where the camera stands and looks: aiming at a screen
    camera_ways     cameras that walk, are thrown back by an explosion, or go round a screen
    places          the robots, where they stand, and how the player gets there
    cues            things that happen in a shot: a door, a siren, an explosion
    scene           a place, an hour and a camera: what a shot and a check have in common
    shots           the trailer's shots
    checks          things to look at that are not for the trailer

How it is filmed:
    profile         makes the Mod Organizer profile in which it is filmed
    session         starts the game and OBS, loads the save, ends both; shared_game asks others for the game
    game_link       lets the running game carry out scripts, and reads how it is
    script_lines    the lines of those scripts that are needed again and again
    recorder        records the game's window with a copy of OBS; obs_settings writes its settings
    input_lock      keeps keyboard and mouse away while it films; key_gate and input_hooks belong to it
    stage           gets a scene ready: goes there, puts everybody in place
    film            films a shot
    take_check      is the voice in the recording, does the picture stutter; takes keeps what it found
    player_cries    does the player cry out in a recording

What becomes of it:
    trailer         puts the trailer together; trailer_plan, trailer_pictures and trailer_sound are its parts

    settings, folders, exchange, lock_signals, windows, media, voices, progress: what the others share.

game_scripts/ is the helper mod that carries out the scripts in the game, way_points/ the ways that are walked.
"""
from __future__ import annotations

WIDTH, HEIGHT = 2560, 1440      # of the game's window, the recordings and the trailer
PICTURES_PER_SECOND = 60
