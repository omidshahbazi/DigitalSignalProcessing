"""Trains a neural model from recordings of a pedal or an amp.

    python train.py --input example.json
    python train.py --input example.json --output Models --epochs 100

With --create-defaults it only makes config.json, which has the limits of the device, and examples of the input,
next to this script. Files that are already there are kept.
"""

import argparse
import sys
from pathlib import Path

from neural.audio import load_recording
from neural.config import load_config
from neural.dataset import split_recordings
from neural.defaults import create_defaults
from neural.model_file import save_model
from neural.network import Network
from neural.training import train


def main():
    needed = "--create-defaults" not in sys.argv

    parser = argparse.ArgumentParser(description="Trains a neural model")
    parser.add_argument("--input", type=Path, required=needed, help="JSON file that describes the model and its recordings")
    parser.add_argument("--output", type=Path, help="folder of the new model (default: Models, next to the input)")
    parser.add_argument("--epochs", type=int, default=300, help="maximum number of passes over the recordings (default: 300)")
    parser.add_argument("--create-defaults", action="store_true", help="only make config.json and examples of the input")
    arguments = parser.parse_args()

    if arguments.create_defaults:
        create_defaults()
        return

    config = load_config(arguments.input)
    output_folder = arguments.output or arguments.input.parent / "Models"
    output_folder.mkdir(parents=True, exist_ok=True)
    output_path = output_folder / f"{config.name}.json"

    recordings = [load_recording(recording) for recording in config.recordings]
    training_set, validation_set = split_recordings(recordings)

    network = Network(config.unit_type, config.hidden_size, len(config.parameters))

    # Saving every improvement keeps the best model even if the training is stopped halfway
    train(network, training_set, validation_set, arguments.epochs,
          on_improved=lambda error: save_model(output_path, network, config.parameters, error))

    print(f"Saved {output_path}")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError) as error:
        raise SystemExit(f"Error: {error}")
    except KeyboardInterrupt:
        raise SystemExit("Stopped, the best model so far is kept")
