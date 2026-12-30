"""Writes the model file that the Line1 app reads."""

import json


def save_model(path, network, parameters, error):
    data = {
        "model_data": {
            "unit_type": network.unit_type,
            "input_size": network.rec.input_size,
            "hidden_size": network.rec.hidden_size,
            "num_layers": 1,
            "output_size": 1,
            "skip": 1,
            "parameters": parameters,
            "error": error,
        },
        "state_dict": {name: tensor.tolist() for name, tensor in network.state_dict().items()},
    }

    path.write_text(json.dumps(data), encoding="utf-8")
