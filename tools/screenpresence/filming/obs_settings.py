# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Makes a copy of the installed OBS and writes its settings: what it records, how, and that it asks no questions.

The copy is "portable": it keeps its settings in its own folder, so the installed OBS and its settings are never
touched. The settings are written anew each time. They were made with OBS 30.1. The encoder is the one of NVIDIA's
graphics cards.
"""
from __future__ import annotations

import json
import shutil
from collections.abc import Mapping
from pathlib import Path

from .. import config
from . import PICTURES_PER_SECOND, folders, settings
from .windows import Size

PROGRAM = Path("bin") / "64bit" / "obs64.exe"
CONFIG = Path("config") / "obs-studio"
CONTROL_SCRIPT = "obs_control.lua"
NAME = "Filming"                                    # of the profile, and of the collection of scenes
VERSION = 30 << 24 | 1 << 16 | 2                    # 30.1.2, as OBS writes it: with it, no news are shown
ENCODER = "jim_nvenc"
QUALITY = 15                                        # smaller is better
SOUND_RATE = 48000
# Parts of OBS that aren't needed: they would only make the copy larger, or ask or show something.
LEFT_OUT = (
    "*.pdb", "uninstall.exe", "obs-browser*", "libcef.dll", "logi_obs*", "vlc-video*", "aja*", "decklink*",
    "chrome_*", "locales", "*.pak", "icudtl.dat", "obs-webrtc*", "obs-websocket*", "win-dshow*",
)
MATCH_PROGRAM = 2                                   # a window is found by its program's name, whatever its title
FASTEST_HOOK = 2                                    # how often OBS looks for the game's picture
FIT_INSIDE = 2                                      # how the picture is fitted into the video; 0: not at all
TOP_LEFT = 5

Sections = Mapping[str, Mapping[str, object]]


def program() -> Path:
    """The program file of the copy."""
    return folders.obs() / PROGRAM


def log_folder() -> Path:
    """Where OBS says what went wrong."""
    return folders.obs() / CONFIG / "logs"


def _write(path: Path, text: str) -> None:
    """Writes a settings file."""
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")


def _ini(sections: Sections) -> str:
    """The text of an .ini file."""
    return "\n".join(
        f"[{name}]\n" + "".join(f"{key}={value}\n" for key, value in values.items())
        for name, values in sections.items()
    )


def _copy_obs() -> None:
    """Copies the installed OBS, if that hasn't been done yet."""
    if program().exists():
        return
    installed = settings.installed_obs()
    if not (installed / PROGRAM).exists():
        raise config.NotConfigured(f"OBS is not at {installed}: set obs under [filming] in local.toml")
    shutil.copytree(installed, folders.obs(), dirs_exist_ok=True, ignore=shutil.ignore_patterns(*LEFT_OUT))


def _global_settings() -> Sections:
    """The settings of the program: it asks nothing and shows nothing."""
    return {
        "General": {
            "FirstRun": "true", "LastVersion": VERSION, "EnableAutoUpdates": "false", "ConfirmOnExit": "false",
            "Pre19Defaults": "false", "Pre21Defaults": "false", "Pre23Defaults": "false", "Pre24.1Defaults": "false",
            "BrowserHWAccel": "false",
        },
        "Basic": {"Profile": NAME, "ProfileDir": NAME, "SceneCollection": NAME, "SceneCollectionFile": NAME},
        "BasicWindow": {
            "PreviewEnabled": "false", "SysTrayEnabled": "false", "WarnBeforeStoppingRecord": "false",
            "RecordWhenStreaming": "false",
        },
        "Video": {"Renderer": "Direct3D 11"},
        "Audio": {"DisableAudioDucking": "true"},
    }


def _profile_settings(size: Size) -> Sections:
    """How it records: the size as it is, and the sound uncompressed (FLAC)."""
    return {
        "General": {"Name": NAME},
        "Output": {
            "Mode": "Advanced", "FilenameFormatting": "%CCYY%MM%DD_%hh%mm%ss", "OverwriteIfExists": "false",
        },
        "AdvOut": {
            "RecType": "Standard", "RecFilePath": folders.raw().as_posix(), "RecFormat2": "mkv", "RecEncoder": ENCODER,
            "RecAudioEncoder": "ffmpeg_flac", "RecTracks": 1, "RecRescale": "false", "TrackIndex": 1,
            "Encoder": ENCODER, "RecRB": "false",
        },
        "Video": {
            "BaseCX": size.width, "BaseCY": size.height, "OutputCX": size.width, "OutputCY": size.height, "FPSType": 0,
            "FPSCommon": PICTURES_PER_SECOND, "ColorFormat": "NV12", "ColorSpace": "709", "ColorRange": "Partial",
        },
        "Audio": {"SampleRate": SOUND_RATE, "ChannelSetup": "Stereo"},
    }


ENCODER_SETTINGS = {
    "rate_control": "CQP", "cqp": QUALITY, "preset2": "p5", "tune": "hq", "multipass": "disabled", "keyint_sec": 1,
    "profile": "high", "bf": 2,
}


def _source(kind: str, name: str, values: dict) -> dict:
    """Something that OBS records."""
    return {
        "id": kind, "versioned_id": kind, "name": name, "settings": values, "enabled": True, "volume": 1.0, "mixers": 1,
        "monitoring_type": 0,
    }


def _placed(name: str, number: int, size: Size, fit: int) -> dict:
    """A source at its place in the video."""
    return {
        "name": name, "id": number, "visible": True, "pos": {"x": 0.0, "y": 0.0}, "scale": {"x": 1.0, "y": 1.0},
        "align": TOP_LEFT, "bounds_type": fit, "bounds_align": 0,
        "bounds": {"x": float(size.width), "y": float(size.height)},
    }


def _scenes(game: str, size: Size) -> dict:
    """The one scene: the game's own drawing, so nothing in front of it is ever recorded, and only the game's sound."""
    window = f"x:x:{game}"
    picture = _source("game_capture", "picture", {
        "capture_mode": "window", "window": window, "priority": MATCH_PROGRAM, "capture_cursor": False,
        "hook_rate": FASTEST_HOOK,
    })
    sound = _source("wasapi_process_output_capture", "sound", {"window": window, "priority": MATCH_PROGRAM})
    scene = _source("scene", "Scene", {
        "id_counter": 2, "custom_size": False,
        "items": [_placed("picture", 1, size, FIT_INSIDE), _placed("sound", 2, size, 0)],
    })
    script = {"path": (folders.control() / CONTROL_SCRIPT).as_posix(), "settings": {}}
    return {
        "name": NAME, "current_scene": "Scene", "current_program_scene": "Scene", "scene_order": [{"name": "Scene"}],
        "sources": [picture, sound, scene], "groups": [], "transitions": [], "current_transition": "Cut",
        "transition_duration": 0, "modules": {"scripts-tool": [script]},
    }


def set_up(game: str, size: Size) -> None:
    """Everything OBS needs to record the window of this program."""
    _copy_obs()
    folders.control().mkdir(parents=True, exist_ok=True)
    shutil.copy2(Path(__file__).with_name(CONTROL_SCRIPT), folders.control() / CONTROL_SCRIPT)
    config_folder = folders.obs() / CONFIG
    profile = config_folder / "basic" / "profiles" / NAME
    _write(config_folder / "global.ini", _ini(_global_settings()))
    _write(profile / "basic.ini", _ini(_profile_settings(size)))
    _write(profile / "recordEncoder.json", json.dumps(ENCODER_SETTINGS))
    _write(config_folder / "basic" / "scenes" / f"{NAME}.json", json.dumps(_scenes(game, size), indent=1))
