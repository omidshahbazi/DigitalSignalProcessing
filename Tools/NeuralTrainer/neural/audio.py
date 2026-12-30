"""Loads the recordings and lines up each output with its input."""

from dataclasses import dataclass

import numpy as np
from scipy.io import wavfile
from scipy.signal import csd, welch

SAMPLE_RATE = 48000

MAX_LATENCY = SAMPLE_RATE // 2
LATENCY_WINDOW = 131072  # Must be more than twice MAX_LATENCY


@dataclass
class Recording:
    input: np.ndarray
    output: np.ndarray
    values: list[float]


def load_recording(config):
    input = load_wav(config.input_path)
    output = load_wav(config.output_path)

    latency = find_latency(input, output)
    if latency >= 0:
        output = output[latency:]
    else:
        input = input[-latency:]

    length = min(len(input), len(output))

    print(f"{config.output_path.name}: {length / SAMPLE_RATE:.1f} s, latency {latency} samples")

    return Recording(input[:length], output[:length], config.values)


def load_wav(path):
    sample_rate, samples = wavfile.read(path)

    if sample_rate != SAMPLE_RATE:
        raise ValueError(f"{path.name}: sample rate must be {SAMPLE_RATE}, but it is {sample_rate}")

    if samples.ndim != 1:
        raise ValueError(f"{path.name}: must be mono")

    if samples.dtype == np.uint8:
        raise ValueError(f"{path.name}: must be 16 bit or better")

    # 24 bit samples are read as the high bits of 32 bit integers
    if np.issubdtype(samples.dtype, np.integer):
        samples = samples / -float(np.iinfo(samples.dtype).min)

    samples = samples.astype(np.float32)

    if not np.any(samples):
        raise ValueError(f"{path.name}: is silent")

    if np.max(np.abs(samples)) >= 0.999:
        print(f"Warning: {path.name} reaches full scale, it may be clipped")

    return samples


def find_latency(input, output):
    """Returns how many samples the output is behind the input.

    The strongest match between the two is late for a pedal that changes the tone a lot, and the
    network can't use an input it hasn't heard yet. So this looks for the start of the response.
    """
    length = min(len(input), len(output))
    input = input[:length]
    output = output[:length]

    _, input_power = welch(input, nperseg=LATENCY_WINDOW)
    _, shared_power = csd(input, output, nperseg=LATENCY_WINDOW)

    response = np.fft.irfft(shared_power / (input_power + 1e-5 * input_power.max()))

    # Negative latencies are at the end of the response, bring them to the front
    nearby = np.abs(np.concatenate([response[-MAX_LATENCY:], response[:MAX_LATENCY + 1]]))

    return int(np.argmax(nearby >= 0.5 * nearby.max())) - MAX_LATENCY
