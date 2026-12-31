"""The files that --create-defaults makes."""

from .config import LIMITS_PATH

_LIMITS = """{
	"max_hidden_size": 12,
	"max_parameter_count": 5,
	"max_name_length": 15
}
"""

_EXAMPLE = """{
	"name": "Example",
	"unit_type": "LSTM",
	"hidden_size": 12,
	"parameters": ["Drive", "Tone"],
	"recordings": [
		{ "input": "Clean.wav", "output": "Drive0 Tone0.wav", "values": { "Drive": 0, "Tone": 0 } },
		{ "input": "Clean.wav", "output": "Drive0.5 Tone1.wav", "values": { "Drive": 0.5, "Tone": 1 } },
		{ "input": "Clean.wav", "output": "Drive1 Tone0.5.wav", "values": { "Drive": 1, "Tone": 0.5 } }
	]
}
"""

_EXAMPLE_WITHOUT_PARAMETERS = """{
	"name": "Example2",
	"unit_type": "GRU",
	"hidden_size": 8,
	"recordings": [
		{ "input": "Clean.wav", "output": "Pedal.wav" }
	]
}
"""


def create_defaults():
    folder = LIMITS_PATH.parent

    for path, text in (
            (LIMITS_PATH, _LIMITS),
            (folder / "Example.json", _EXAMPLE),
            (folder / "ExampleWithoutParameters.json", _EXAMPLE_WITHOUT_PARAMETERS)):
        if path.exists():
            print(f"Already there {path}")
            continue

        path.write_text(text, encoding="utf-8")
        print(f"Saved {path}")
