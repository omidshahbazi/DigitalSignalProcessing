"""Cuts the recordings into short segments for training and validation."""

import numpy as np
import torch
from torch.utils.data import TensorDataset

from .audio import SAMPLE_RATE

SEGMENT_LENGTH = SAMPLE_RATE // 2
VALIDATION_RATIO = 0.1


def split_recordings(recordings):
    """The end of every recording is kept for validation, the network never trains on it."""
    training = []
    validation = []

    for recording in recordings:
        segments = _cut(recording)
        validation_count = max(1, round(len(segments) * VALIDATION_RATIO))

        if len(segments) <= validation_count:
            raise ValueError("a recording is too short, a few minutes is recommended")

        training += segments[:-validation_count]
        validation += segments[-validation_count:]

    return _to_dataset(training), _to_dataset(validation)


def _cut(recording):
    return [
        (recording.input[start:start + SEGMENT_LENGTH], recording.values, recording.output[start:start + SEGMENT_LENGTH])
        for start in range(0, len(recording.input) - SEGMENT_LENGTH + 1, SEGMENT_LENGTH)]


def _to_dataset(segments):
    inputs, values, outputs = zip(*segments)

    return TensorDataset(
        torch.from_numpy(np.stack(inputs)),
        torch.tensor(values, dtype=torch.float32),
        torch.from_numpy(np.stack(outputs)))
