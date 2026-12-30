"""Trains a neural model from recordings of a pedal or an amp.

    python train.py --input example.json
    python train.py --input example.json --output Models --epochs 100
"""

import argparse
from pathlib import Path

from neural.audio import load_recording
from neural.config import load_config
from neural.dataset import split_recordings
from neural.model_file import save_model
from neural.network import Network
from neural.training import train


def main():
    parser = argparse.ArgumentParser(description="Trains a neural model")
    parser.add_argument("--input", type=Path, required=True, help="JSON file that describes the model and its recordings")
    parser.add_argument("--output", type=Path, help="folder of the new model (default: Models, next to the input)")
    parser.add_argument("--epochs", type=int, default=300, help="maximum number of passes over the recordings (default: 300)")
    arguments = parser.parse_args()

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
