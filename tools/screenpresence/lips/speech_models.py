# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The large speech recognition models (Whisper): loading them, and what they need to see of a recording.

They come from the Hugging Face hub, or from the workspace: lips/models/<name>, in Hugging Face's format. They run on
the GPU with half precision.
"""
from __future__ import annotations

import functools
from dataclasses import dataclass
from typing import TYPE_CHECKING, Any

import numpy as np

from ..faces.acting.lines import SAMPLE_RATE, Line
from . import work_files
from .packages import need
from .sound_levels import FULL_SCALE

if TYPE_CHECKING:
    import torch

WINDOW_SECONDS = 30         # the models always look at this much; shorter recordings are filled up with silence
FFT_SIZE, FFT_HOP = 400, 160
HIGHEST_HZ = SAMPLE_RATE / 2
TOKENIZER = "openai/whisper-base"


@dataclass(frozen=True)
class SpeechModel:
    """A Whisper model, and what is known about it."""

    name: str
    mel_bands: int
    # (layer, head) of the decoder's attention that follow the voice; OpenAI's whisper package lists them
    alignment_heads: tuple[tuple[int, int], ...]
    token_shift: int       # version 3 has one more language, so the tokens behind them come later

    @property
    def start_tokens(self) -> list[int]:
        """Start, English, write down (rather than translate), without times."""
        return [50258, 50259, 50359 + self.token_shift, 50363 + self.token_shift]


END_TOKEN = 50257           # this one and all above it aren't text
MEDIUM = SpeechModel("medium", 80, ((13, 15), (15, 4), (15, 15), (16, 1), (20, 0), (23, 4)), 0)
LARGE = SpeechModel("large-v3-turbo", 128, ((2, 4), (2, 11), (3, 3), (3, 6), (3, 11), (3, 14)), 1)


def load(model: SpeechModel) -> Any:
    """The whole model, ready to be used."""
    torch = need("torch")
    transformers = need("transformers")
    if not torch.cuda.is_available():
        raise RuntimeError("the large speech models need a GPU that PyTorch can use")
    own = work_files.folder() / "models" / model.name
    source = str(own) if own.is_dir() else f"openai/whisper-{model.name}"
    loaded = transformers.WhisperForConditionalGeneration.from_pretrained(
        source, torch_dtype=torch.float16, attn_implementation="eager"
    )
    return loaded.cuda().eval()


def load_tokenizer() -> Any:
    """Turns text into the numbers that the models read and write. It is the same for all of them."""
    own = work_files.folder() / "models" / "tokenizer.json"
    tokenizer = need("tokenizers").Tokenizer
    return tokenizer.from_file(str(own)) if own.exists() else tokenizer.from_pretrained(TOKENIZER)


@functools.lru_cache(None)
def _mel_filters(bands: int) -> torch.Tensor:
    """The weights that turn a spectrum into the bands a model was trained with."""
    torch = need("torch")
    audio_utils = need("transformers.audio_utils")
    filters = audio_utils.mel_filter_bank(
        1 + FFT_SIZE // 2, bands, 0.0, HIGHEST_HZ, SAMPLE_RATE, norm="slaney", mel_scale="slaney"
    )
    return torch.tensor(filters.T, dtype=torch.float32, device="cuda")


def mel_spectrum(line: Line, model: SpeechModel, speed: float = 1) -> torch.Tensor:
    """A recording as the model wants to see it. speed: below 1 it is played slower, and so lower."""
    torch = need("torch")
    samples = line.samples / FULL_SCALE
    if speed != 1:
        samples = np.interp(np.arange(0, len(samples), speed), np.arange(len(samples)), samples)
    length = WINDOW_SECONDS * SAMPLE_RATE
    if len(samples) > length:
        raise ValueError(f"line {line.id} is longer than {WINDOW_SECONDS} seconds")
    sound = torch.tensor(samples, dtype=torch.float32, device="cuda")
    sound = torch.nn.functional.pad(sound, (0, length - len(sound)))
    window = torch.hann_window(FFT_SIZE).cuda()
    energy = torch.stft(sound, FFT_SIZE, FFT_HOP, window=window, return_complex=True)[..., :-1].abs() ** 2
    mel = torch.clamp(_mel_filters(model.mel_bands) @ energy, min=1e-10).log10()
    mel = torch.maximum(mel, mel.max() - 8)
    return ((mel + 4) / 4)[None].half()
