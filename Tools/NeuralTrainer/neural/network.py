"""The networks, the same as LSTMNetworkFilter.h and GRUNetworkFilter.h on the device."""

import torch
from torch import nn

UNIT_TYPES = {"LSTM": nn.LSTM, "GRU": nn.GRU}


class Network(nn.Module):
    """One recurrent layer, a dense output and the input added to the result.

    The names rec and lin end up in the model file, the app looks for them.
    """

    def __init__(self, unit_type, hidden_size, parameter_count):
        super().__init__()

        self.unit_type = unit_type
        self.rec = UNIT_TYPES[unit_type](1 + parameter_count, hidden_size, batch_first=True)
        self.lin = nn.Linear(hidden_size, 1)

    def forward(self, audio, values, state=None):
        """audio is [batch, sample] and values is [batch, parameter]."""
        audio = audio.unsqueeze(-1)
        values = values.unsqueeze(1).expand(-1, audio.shape[1], -1)

        hidden, state = self.rec(torch.cat([audio, values], dim=-1), state)

        return (self.lin(hidden) + audio).squeeze(-1), state

    @staticmethod
    def detach_state(state):
        """LSTM has two tensors in its state, GRU has one."""
        if isinstance(state, tuple):
            return tuple(tensor.detach() for tensor in state)

        return state.detach()
