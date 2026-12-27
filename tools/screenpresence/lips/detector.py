# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""A detector that tells which sound is spoken in a moment, from what the speech model hears.

It is a small neural network. It learns from the teachers: faces whose sounds are known (sounds.json), with voices of
their own. That works for a new voice because the speech model already hears past the differences between voices.
"""
from __future__ import annotations

from collections.abc import Sequence
from typing import Any, NamedTuple

import numpy as np

from ..faces.acting.character import Character
from ..faces.acting.script import Sound, read_script
from ..faces.characters import CHARACTERS, SPEAKING
from .hearing import Features, read_heard
from .lexicon import all_sounds
from .packages import need
from .sound_levels import MOMENT_SECONDS

HIDDEN_SIZE = 512
BATCH = 4096                    # moments that it learns from at once
LEARNING_RATE, WEIGHT_DECAY = 1e-3, 0.05
FORGET_INPUT, FORGET_HIDDEN = 0.3, 0.4      # shares that are left out by chance, so that nothing is learned by heart
LABEL_SMOOTHING = 0.05
UNKNOWN = -1                    # the label of a moment with a noise


class Examples(NamedTuple):
    """Moments to learn from, on the GPU: what was heard, which sound it was, and how often each is chosen."""

    heard: Any      # torch tensor [moment, number]
    sounds: Any     # torch tensor [moment]
    weights: Any    # torch tensor [moment], all together 1


def labels_of(sounds: Sequence[Sound], count: int) -> np.ndarray:
    """Which sound each of `count` moments has, as a place in all_sounds()."""
    names = all_sounds()
    labels = np.zeros(count, np.int64)
    for sound in sounds:
        label = names.index(sound.name) if sound.name in names else UNKNOWN
        labels[round(sound.start / MOMENT_SECONDS):round(sound.end / MOMENT_SECONDS)] = label
    return labels


def teachers_of(character: Character) -> list[Character]:
    """The faces that this one learns from: all that are done and speak other recordings."""
    return [
        other
        for other in (CHARACTERS[name] for name in SPEAKING)
        if other is not character
        and other is not character.shares_script_of
        and other.shares_script_of is None
        and read_script(other).sounds
    ]


def examples_of(teachers: Sequence[Character], numbers: slice) -> tuple[Examples, np.ndarray]:
    """What the teachers' voices teach, and the logarithm of how common each sound is among them.

    numbers: which of the numbers that the speech model hears are used. A voice with many lines counts more, but not in
    proportion: with the square root of its moments.
    """
    torch = need("torch")
    heard, sounds, weights = [], [], []
    for teacher in teachers:
        known = read_script(teacher).sounds
        features = read_heard(teacher)
        labels = np.concatenate([labels_of(known[line_id], len(seen)) for line_id, seen in features.items()])
        useful = np.flatnonzero(labels >= 0)
        heard.append(np.concatenate(list(features.values()))[:, numbers][useful])
        sounds.append(labels[useful])
        weights.append(np.full(len(useful), 1 / len(useful) ** 0.5))
    every_sound = np.concatenate(sounds)
    every_weight = np.concatenate(weights)
    prior = np.log(np.bincount(every_sound, minlength=len(all_sounds())) + 50.0)
    prior -= np.log(np.exp(prior).sum())
    examples = Examples(
        torch.tensor(np.concatenate(heard), device="cuda"),
        torch.tensor(every_sound, device="cuda"),
        torch.tensor(every_weight / every_weight.sum(), device="cuda", dtype=torch.float32),
    )
    return examples, prior


def join(first: Examples, second: Examples, second_share: float) -> Examples:
    """Two sets of examples together; the second one gets this share of the attention."""
    torch = need("torch")
    return Examples(
        torch.cat([first.heard, second.heard]),
        torch.cat([first.sounds, second.sounds]),
        torch.cat([first.weights * (1 - second_share), second.weights * second_share]),
    )


class Detector:
    """Tells how likely each sound is in a moment."""

    def __init__(self, examples: Examples, seed: int, rounds: int) -> None:
        torch = need("torch")
        torch.manual_seed(seed)
        layers = torch.nn
        self._network = layers.Sequential(
            layers.Dropout(FORGET_INPUT),
            layers.Linear(examples.heard.shape[1], HIDDEN_SIZE),
            layers.GELU(),
            layers.Dropout(FORGET_HIDDEN),
            layers.Linear(HIDDEN_SIZE, len(all_sounds())),
        ).cuda()
        self._learn(examples, rounds)
        self._network.eval()

    def _learn(self, examples: Examples, rounds: int) -> None:
        """Looks at moments chosen by their weights, and gets better at naming their sounds."""
        torch = need("torch")
        optimizer = torch.optim.AdamW(self._network.parameters(), lr=LEARNING_RATE, weight_decay=WEIGHT_DECAY)
        up_to_here = torch.cumsum(examples.weights, 0)
        for _ in range(rounds):
            chosen = torch.searchsorted(up_to_here, torch.rand(BATCH, device="cuda"))
            chosen = chosen.clamp(max=len(up_to_here) - 1)
            loss = torch.nn.functional.cross_entropy(
                self._network(examples.heard[chosen].float()), examples.sounds[chosen], label_smoothing=LABEL_SMOOTHING
            )
            optimizer.zero_grad()
            loss.backward()
            optimizer.step()

    def log_likely(self, heard: np.ndarray) -> np.ndarray:
        """The logarithm of the probabilities: [moment, sound]."""
        torch = need("torch")
        with torch.no_grad():
            answer = self._network(torch.tensor(heard, device="cuda").float())
            return torch.log_softmax(answer, 1).cpu().numpy()


def average(detectors: Sequence[Detector], views: Sequence[Features], line_id: str, numbers: slice) -> np.ndarray:
    """What several detectors say about a line on average, for every way in which it was heard."""
    return np.mean([
        np.mean([detector.log_likely(view[line_id][:, numbers]) for detector in detectors], 0) for view in views
    ], 0)
