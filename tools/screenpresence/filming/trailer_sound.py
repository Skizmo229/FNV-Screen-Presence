# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The sound of the trailer: every shot's voice equally loud, soft static between the shots, music if there is any.

The last steps make the whole of it as loud as other videos. The loud moments of the voices are held back first, so that
the rest can be raised without distortion.
"""
from __future__ import annotations

import re
import subprocess
from collections.abc import Sequence
from pathlib import Path
from typing import NamedTuple

import numpy as np
from scipy.signal import butter, sosfilt

from ..ffmpeg import run_ffmpeg
from . import PICTURES_PER_SECOND, media
from .takes import HeardVoice
from .trailer_plan import DARKNESS, GOING_OUT, TEAR, PlannedShot, Span

RATE = 48000
LEAD_S = 0.06                               # a shot's sound begins and ends a little outside its picture
STATIC_BAND = butter(2, (250, 1900), "bandpass", fs=RATE, output="sos")     # dull: it is heard often, and must not hurt

VOICE_LEVEL = 0.11                          # how loud the voices are made, as the root of the mean square
LEAST_GAIN, MOST_GAIN = 0.5, 5
PAUSE = 0.1                                 # below this share of the loudest moment nobody speaks

LUFS_BEFORE_EVENING = -17                   # every trailer has the same loudness when its voices are evened out
LUFS = -12.5                                # of the trailer
EVENING = "acompressor=threshold=0.09:ratio=2.6:attack=6:release=140:knee=5"
ROUNDED_FROM, ROUNDED_OVER = 0.7, 0.18      # single peaks above that are rounded, not cut off


class Sound(NamedTuple):
    """A piece of sound, and when it begins in the trailer."""

    begin_s: float
    samples: np.ndarray                     # samples x 2


class Loudness(NamedTuple):
    """How loud something is."""

    lufs: float
    peak_db: float


def loudness(file: Path) -> Loudness:
    """Measures a file as television stations do (EBU R 128)."""
    command = ["ffmpeg", "-hide_banner", "-nostats", "-i", str(file), "-af", "ebur128=peak=true", "-f", "null", "-"]
    said = subprocess.run(command, capture_output=True, text=True, check=True).stderr
    summary = said[said.rindex("Summary:"):]
    lufs = re.search(r"I:\s+(-?[\d.]+) LUFS", summary)
    peak = re.search(r"Peak:\s+(-?[\d.]+) dBFS", summary)
    return Loudness(float(lufs[1]), float(peak[1]))


def write_wav(file: Path, samples: np.ndarray) -> None:
    """Writes a sound without rounding its numbers."""
    options: list[str | Path] = ["-f", "f32le", "-ar", str(RATE), "-ac", "2", "-i", "-", "-c:a", "pcm_f32le", file]
    run_ffmpeg(options, samples.astype(np.float32).tobytes())


def _gain(decibels: float) -> float:
    """What decibels are as a factor."""
    return 10 ** (decibels / 20)


# ---------------------------------------------------------------- pieces of sound

def static_noise(random: np.random.Generator, seconds: float, level: float) -> np.ndarray:
    """A moment of static that swells and fades."""
    noise = sosfilt(STATIC_BAND, random.normal(0, 1, (int(seconds * RATE), 2)), axis=0)
    swelling = np.sin(np.linspace(0, np.pi, len(noise))) ** 2
    return noise / np.sqrt((noise ** 2).mean()) * swelling[:, None] * level


def with_fades(samples: np.ndarray, in_s: float, out_s: float) -> np.ndarray:
    """A sound that begins and ends softly."""
    fade_in, fade_out = (min(int(seconds * RATE), len(samples)) for seconds in (in_s, out_s))
    samples = samples.copy()
    samples[:fade_in] *= np.linspace(0, 1, fade_in)[:, None]
    if fade_out:
        samples[-fade_out:] *= np.linspace(1, 0, fade_out)[:, None]
    return samples


def _at_voice_level(samples: np.ndarray, begin_s: float, voices: Sequence[HeardVoice]) -> np.ndarray:
    """A shot's sound with its voices as loud as in every other shot.

    A robot that is far away, or in a room without echo, is up to 10 dB quieter than the next. begin_s: where the sound
    begins in the take.
    """
    def place(second: float) -> int:
        return max(0, int((second - begin_s) * RATE))

    speech = np.vstack([samples[place(voice.at_s):place(voice.at_s + voice.seconds)] for voice in voices])
    loud = speech[np.abs(speech).max(1) > PAUSE * np.abs(speech).max()]
    return samples * float(np.clip(VOICE_LEVEL / np.sqrt((loud ** 2).mean()), LEAST_GAIN, MOST_GAIN))


def shot_sound(planned: PlannedShot) -> Sound:
    """The sound of a shot in the trailer."""
    cut, voices = planned.shot.cut, planned.take.voices
    lead_s = min(planned.begin_s, LEAD_S)
    begin_s = planned.begin_s - lead_s
    samples = media.stereo(planned.take.file, RATE, begin_s, planned.seconds + lead_s + LEAD_S)
    samples = _at_voice_level(samples, begin_s, voices)
    times = np.arange(len(samples)) / RATE
    if cut.quieter:
        since_s = times - (voices[-1].at_s + cut.quieter.after_s - planned.begin_s + lead_s)
        samples = samples * (1 - (1 - cut.quieter.volume) * np.clip(since_s / 0.05, 0, 1))[:, None]
    if cut.volume_before_speech is not None:
        until_s = voices[0].at_s - 0.35 - planned.begin_s + lead_s - times
        samples = samples * (1 + (cut.volume_before_speech - 1) * np.clip(until_s / 0.6, 0, 1))[:, None]
    return Sound(planned.starts_s - lead_s, with_fades(samples, 0.3 if planned.is_first else 0.05, 0.08))


def all_sounds(planned: Sequence[PlannedShot], random: np.random.Generator) -> list[Sound]:
    """The shots, the static between them, the picture going out, and the title coming on."""
    sounds = []
    for shot in planned:
        if not shot.is_first:
            tears_s = (shot.first_frame - TEAR) / PICTURES_PER_SECOND
            sounds.append(Sound(tears_s - 0.08, static_noise(random, TEAR / PICTURES_PER_SECOND + 0.16, 0.011)))
        sounds.append(shot_sound(shot))
    end = planned[-1].first_frame + planned[-1].frames
    title = end + GOING_OUT + DARKNESS
    sounds.append(Sound(end / PICTURES_PER_SECOND - 0.04, static_noise(random, 0.32, 0.014)))
    sounds.append(Sound(title / PICTURES_PER_SECOND, static_noise(random, 0.4, 0.008)))
    return sounds


# ---------------------------------------------------------------- all of it together

def mix(sounds: Sequence[Sound], seconds: float) -> np.ndarray:
    """All sounds at their times."""
    mixed = np.zeros((int(seconds * RATE) + RATE, 2))
    for sound in sounds:
        start = int(sound.begin_s * RATE)
        samples = sound.samples[max(0, -start):]
        start = max(0, start)
        mixed[start:start + len(samples)] += samples[:len(mixed) - start]
    return mixed[:int(seconds * RATE)]


def with_music(mixed: np.ndarray, music_file: Path, speech: Sequence[Span]) -> np.ndarray:
    """Music under the rest; it gets out of the way of the voices."""
    music = media.stereo(music_file, RATE, 0, len(mixed) / RATE)[:len(mixed)]
    if len(music) < len(mixed):
        music = np.vstack([music, np.zeros((len(mixed) - len(music), 2))])
    times = np.arange(len(mixed)) / RATE
    talking = np.zeros(len(mixed))
    for span in speech:
        around = np.minimum((times - span.begin_s + 0.35) / 0.35, (span.end_s + 0.6 - times) / 0.6)
        talking = np.maximum(talking, np.clip(around, 0, 1))
    sounding = mixed[np.any(np.abs(mixed) > 1e-4, 1)]
    level = np.sqrt((sounding ** 2).mean()) / max(1e-6, np.sqrt((music ** 2).mean()))
    return mixed + with_fades(music, 0.8, 3.0) * level * (0.55 - 0.40 * talking)[:, None]


def as_loud_as_it_should_be(mixed: np.ndarray, wav: Path) -> np.ndarray:
    """The same sound with its voices evened out and its loudness right. wav: a file that is written meanwhile."""
    write_wav(wav, mixed)
    write_wav(wav, mixed * _gain(LUFS_BEFORE_EVENING - loudness(wav).lufs))
    evened_file = wav.with_suffix(".even.wav")
    run_ffmpeg(["-i", wav, "-af", EVENING, "-c:a", "pcm_f32le", evened_file])
    evened = media.stereo(evened_file, RATE)[:len(mixed)]
    evened_file.unlink()
    write_wav(wav, evened)
    return evened * _gain(LUFS - loudness(wav).lufs)


def with_teaser(mixed: np.ndarray, teaser: Sound, seconds: float) -> np.ndarray:
    """The teaser's own sound behind it."""
    whole = np.zeros((round(seconds * RATE), 2))
    whole[:len(mixed)] = mixed
    start = round(teaser.begin_s * RATE)
    whole[start:start + len(teaser.samples)] = teaser.samples[:len(whole) - start]
    return whole


def with_rounded_peaks(samples: np.ndarray) -> np.ndarray:
    """Single peaks are rounded."""
    height = np.abs(samples)
    rounded = ROUNDED_FROM + ROUNDED_OVER * np.tanh((height - ROUNDED_FROM) / ROUNDED_OVER)
    return np.where(height > ROUNDED_FROM, np.sign(samples) * rounded, samples)
