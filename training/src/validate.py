#!/usr/bin/env python3
"""
Python Validation Script for MNIST Model

Validates trained model accuracy on test dataset.
Supports both MLP and CNN models.
Run with: uv run python -m src.validate
"""

import argparse
from pathlib import Path

import torch
from torch.utils.data import DataLoader
from torchvision import datasets, transforms

from .models.mlp import MLP, MLPConfig
from .models.cnn import CNN, CNNConfig

# Register config classes as safe for torch.load (PyTorch 2.6+)
torch.serialization.add_safe_globals([MLPConfig, CNNConfig])


def load_test_data(batch_size: int = 64, data_dir: str = "./data") -> DataLoader:
    """Load MNIST test dataset"""
    transform = transforms.Compose([
        transforms.ToTensor(),
        transforms.Normalize((0.1307,), (0.3081,)),
    ])

    test_dataset = datasets.MNIST(
        data_dir, train=False, download=True, transform=transform
    )

    return DataLoader(test_dataset, batch_size=batch_size, shuffle=False)


def load_model(model_path: str, device: torch.device):
    """Load model from checkpoint"""
    checkpoint = torch.load(model_path, map_location=device)
    config = checkpoint["config"]
    model_type = checkpoint.get("model_type", "mlp")  # Default to mlp for backward compat

    if model_type == "mlp" or isinstance(config, MLPConfig):
        model = MLP(config)
        model_type = "mlp"
    elif model_type == "cnn" or isinstance(config, CNNConfig):
        model = CNN(config)
        model_type = "cnn"
    else:
        raise ValueError(f"Unknown model type or config: {type(config)}")

    model.load_state_dict(checkpoint["model_state_dict"])
    model.to(device)
    model.eval()

    return model, config, model_type, checkpoint.get("accuracy", "N/A")


def validate_model(model_path: str, device: str = "cpu") -> tuple[float, int, int]:
    """
    Validate trained model on test dataset.

    Returns:
        tuple: (accuracy, correct_count, total_count)
    """
    device = torch.device(device)

    # Load model
    model, config, model_type, training_accuracy = load_model(model_path, device)

    print(f"Loaded model from: {model_path}")
    print(f"Model type: {model_type.upper()}")
    print(f"Training accuracy: {training_accuracy}")

    if model_type == "mlp":
        print(f"Config: input={config.input_dim}, hidden={config.hidden_dims}, output={config.output_dim}")
    else:
        print(f"Config: conv={config.conv_channels}, fc={config.fc_dims}, output={config.output_dim}")

    # Load test data
    test_loader = load_test_data()
    use_flat_input = model_type == "mlp"

    # Validate
    correct = 0
    total = 0

    with torch.no_grad():
        for images, labels in test_loader:
            if use_flat_input:
                images = images.view(-1, 784).to(device)
            else:
                images = images.to(device)
            labels = labels.to(device)
            predictions = model.predict(images)
            correct += (predictions == labels).sum().item()
            total += labels.size(0)

    accuracy = correct / total

    print(f"\n=== Validation Results ===")
    print(f"Test samples: {total}")
    print(f"Correct: {correct}")
    print(f"Accuracy: {accuracy:.4f} ({accuracy * 100:.2f}%)")

    return accuracy, correct, total


def validate_single_sample(model_path: str, device: str = "cpu") -> None:
    """Validate with a single sample and show probabilities"""
    device = torch.device(device)

    # Load model
    model, config, model_type, _ = load_model(model_path, device)
    use_flat_input = model_type == "mlp"

    # Load single test sample
    transform = transforms.Compose([
        transforms.ToTensor(),
        transforms.Normalize((0.1307,), (0.3081,)),
    ])
    test_dataset = datasets.MNIST("./data", train=False, download=True, transform=transform)

    import random
    idx = random.randint(0, len(test_dataset) - 1)
    image, label = test_dataset[idx]

    if use_flat_input:
        image_input = image.view(1, -1).to(device)
    else:
        image_input = image.unsqueeze(0).to(device)

    # Get prediction
    with torch.no_grad():
        probs = model.predict_proba(image_input)[0]
        pred = torch.argmax(probs).item()

    print(f"\n=== Single Sample Validation ===")
    print(f"Sample index: {idx}")
    print(f"True label: {label}")
    print(f"Predicted: {pred}")
    print(f"Confidence: {probs[pred]:.4f}")
    print(f"Status: {'CORRECT' if pred == label else 'WRONG'}")
    print(f"\nClass probabilities:")
    for i, p in enumerate(probs):
        marker = " <--" if i == label else ""
        print(f"  {i}: {p:.4f}{marker}")


def main():
    """Main entry point"""
    parser = argparse.ArgumentParser(description="Validate MNIST model")
    parser.add_argument(
        "model_path",
        nargs="?",
        default=None,
        help="Path to model checkpoint (auto-detect if not specified)",
    )
    parser.add_argument(
        "--model",
        type=str,
        default="mlp",
        choices=["mlp", "cnn"],
        help="Model type (used when model_path not specified)",
    )
    parser.add_argument(
        "--device",
        default="cpu",
        choices=["cpu", "cuda", "mps"],
        help="Device to use",
    )
    parser.add_argument(
        "--single",
        action="store_true",
        help="Show single sample prediction with probabilities",
    )

    args = parser.parse_args()

    # Determine model path
    if args.model_path is None:
        args.model_path = f"models/checkpoints/mnist_{args.model}.pt"

    if not Path(args.model_path).exists():
        # Try legacy path for backward compatibility
        legacy_path = "models/checkpoints/mnist_model.pt"
        if Path(legacy_path).exists():
            args.model_path = legacy_path
        else:
            print(f"Error: Model not found at {args.model_path}")
            print("Train a model first with: uv run python -m src.train_mnist")
            return 1

    accuracy, correct, total = validate_model(args.model_path, args.device)

    if args.single:
        validate_single_sample(args.model_path, args.device)

    # Exit with error if accuracy is too low
    if accuracy < 0.95:
        print(f"\nWARNING: Accuracy {accuracy:.4f} is below 95% threshold")
        return 1

    return 0


if __name__ == "__main__":
    import sys
    sys.exit(main() or 0)
