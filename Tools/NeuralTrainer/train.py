"""Trains a neural model from recordings of a pedal or an amp.

    python train.py example.json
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
    parser.add_argument("config", type=Path, help="JSON file that describes the model and its recordings")
    parser.add_argument("--epochs", type=int, default=300, help="maximum number of passes over the recordings")
    arguments = parser.parse_args()

    config = load_config(arguments.config)
    output_path = arguments.config.parent / "Models" / f"{config.name}.json"
    output_path.parent.mkdir(exist_ok=True)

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
