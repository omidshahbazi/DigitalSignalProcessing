"""The training loop."""

import torch
from torch.utils.data import DataLoader

BATCH_SIZE = 40
LEARNING_RATE = 5e-3
MAX_GRADIENT = 1.0

# The network starts from silence in every segment, so its first samples are not judged
WARMUP_LENGTH = 1000
STEP_LENGTH = 2000  # Samples between two updates of the weights

SLOWDOWN_PATIENCE = 10  # Epochs without improvement before the learning rate is halved
STOP_PATIENCE = 40  # Epochs without improvement before the training ends

PRE_EMPHASIS = 0.85
SILENCE_ENERGY = 1e-5


def train(network, training_set, validation_set, epoch_count, on_improved):
    """Calls on_improved(error) whenever the network gets better on the validation segments."""
    device = "cuda" if torch.cuda.is_available() else "cpu"
    print(f"Training on {device}, {len(training_set)} segments")

    network.to(device)
    optimizer = torch.optim.Adam(network.parameters(), lr=LEARNING_RATE)
    scheduler = torch.optim.lr_scheduler.ReduceLROnPlateau(optimizer, factor=0.5, patience=SLOWDOWN_PATIENCE)

    training_batches = DataLoader(training_set, BATCH_SIZE, shuffle=True)
    validation_batches = DataLoader(validation_set, BATCH_SIZE)

    best_error = float("inf")
    best_epoch = 0

    for epoch in range(1, epoch_count + 1):
        _train_epoch(network, training_batches, optimizer, device)

        error = _validate(network, validation_batches, device)
        scheduler.step(error)

        improved = error < best_error
        print(f"Epoch {epoch}: error {error:.4f}{' (best)' if improved else ''}")

        if improved:
            best_error = error
            best_epoch = epoch
            on_improved(error)
        elif epoch - best_epoch >= STOP_PATIENCE:
            break

    if best_epoch == 0:
        raise ValueError("the training failed, no usable model was found")

    print(f"Best error {best_error:.4f} (below 0.01 is great, above 0.1 is poor)")


def _train_epoch(network, batches, optimizer, device):
    for batch in batches:
        audio, values, target = (tensor.to(device) for tensor in batch)

        with torch.no_grad():
            _, state = network(audio[:, :WARMUP_LENGTH], values)

        for start in range(WARMUP_LENGTH, audio.shape[1], STEP_LENGTH):
            end = start + STEP_LENGTH
            output, state = network(audio[:, start:end], values, state)

            optimizer.zero_grad()
            _loss(output, target[:, start:end]).backward()
            torch.nn.utils.clip_grad_norm_(network.parameters(), MAX_GRADIENT)
            optimizer.step()

            state = network.detach_state(state)


@torch.no_grad()
def _validate(network, batches, device):
    """Returns the error to signal ratio (ESR), 0 is a perfect match."""
    error_energy = 0.0
    target_energy = 0.0

    for batch in batches:
        audio, values, target = (tensor.to(device) for tensor in batch)
        output, _ = network(audio, values)

        difference = (output - target)[:, WARMUP_LENGTH:]
        error_energy += difference.square().sum().item()
        target_energy += target[:, WARMUP_LENGTH:].square().sum().item()

    if target_energy == 0:
        raise ValueError("the end of the recordings is silent, it is needed to check the model")

    return error_energy / target_energy


def _loss(output, target):
    energy = target.square().mean() + SILENCE_ENERGY
    offset_error = (output.mean(dim=1) - target.mean(dim=1)).square().mean() / energy

    output = _emphasize_highs(output)
    target = _emphasize_highs(target)
    shape_error = (output - target).square().mean() / (target.square().mean() + SILENCE_ENERGY)

    return shape_error + offset_error


def _emphasize_highs(signal):
    # Low notes have most of the energy, without this the network would ignore the highs
    return signal[:, 1:] - PRE_EMPHASIS * signal[:, :-1]
