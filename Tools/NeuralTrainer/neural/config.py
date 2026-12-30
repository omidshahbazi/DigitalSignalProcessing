"""Reads and checks the JSON file that describes a training."""

import json
from dataclasses import dataclass
from pathlib import Path

from .network import UNIT_TYPES

_LIMITS_PATH = Path(__file__).parent.parent / "config.json"
_DEFAULT_LIMITS = {
    "max_hidden_size": 12,
    "max_parameter_count": 5,
    "max_name_length": 15,
}


def _load_limits():
    if not _LIMITS_PATH.exists():
        _LIMITS_PATH.write_text(json.dumps(_DEFAULT_LIMITS, indent="\t") + "\n", encoding="utf-8")

    return json.loads(_LIMITS_PATH.read_text(encoding="utf-8"))


# Limits of the device, keep config.json the same as Common.h
_LIMITS = _load_limits()
MAX_HIDDEN_SIZE = _LIMITS["max_hidden_size"]
MAX_PARAMETER_COUNT = _LIMITS["max_parameter_count"]
MAX_NAME_LENGTH = _LIMITS["max_name_length"]


@dataclass
class RecordingConfig:
    input_path: Path
    output_path: Path
    values: list[float]  # One per parameter, in the order of Config.parameters


@dataclass
class Config:
    name: str
    unit_type: str
    hidden_size: int
    parameters: list[str]
    recordings: list[RecordingConfig]


def load_config(path):
    data = json.loads(path.read_text(encoding="utf-8"))

    try:
        parameters = data.get("parameters", [])
        config = Config(
            name=data["name"],
            unit_type=data.get("unit_type", "LSTM"),
            hidden_size=data["hidden_size"],
            parameters=parameters,
            recordings=[_read_recording(item, parameters, path.parent) for item in data["recordings"]])
    except KeyError as error:
        raise ValueError(f"{path.name}: {error} is missing") from None

    _check(config)

    return config


def _read_recording(item, parameters, folder):
    values = item.get("values", {})

    if set(values) != set(parameters):
        raise ValueError(f"{item['output']}: values must be given for exactly these parameters: {parameters}")

    return RecordingConfig(
        input_path=folder / item["input"],
        output_path=folder / item["output"],
        values=[float(values[parameter]) for parameter in parameters])


def _check(config):
    if not 1 <= len(config.name) <= MAX_NAME_LENGTH:
        raise ValueError(f"name must have 1 to {MAX_NAME_LENGTH} characters")

    if config.unit_type not in UNIT_TYPES:
        raise ValueError(f"unit_type must be one of {list(UNIT_TYPES)}")

    if config.hidden_size not in range(4, MAX_HIDDEN_SIZE + 1, 4):
        raise ValueError(f"hidden_size must be a multiple of 4 up to {MAX_HIDDEN_SIZE}")

    if len(config.parameters) > MAX_PARAMETER_COUNT:
        raise ValueError(f"a model can have at most {MAX_PARAMETER_COUNT} parameters")

    if len(set(config.parameters)) != len(config.parameters):
        raise ValueError("parameter names must be different")

    if not config.recordings:
        raise ValueError("at least one recording is needed")

    for index, parameter in enumerate(config.parameters):
        values = {recording.values[index] for recording in config.recordings}

        if min(values) < 0 or max(values) > 1:
            raise ValueError(f"values of {parameter} must be between 0 and 1")

        if len(values) == 1:
            raise ValueError(f"{parameter} has the same value in all recordings, so it can't be learned")
