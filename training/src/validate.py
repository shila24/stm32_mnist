#!/usr/bin/env python3
"""
Python Validation Script for MNIST Model

Validates trained model accuracy on test dataset.
Run with: uv run python -m src.validate
"""

import argparse
from pathlib import Path

import torch
from torch.utils.data import DataLoader
from torchvision import datasets, transforms

from .models.mlp import MLP, MLPConfig

# Register MLPConfig as safe for torch.load (PyTorch 2.6+)
torch.serialization.add_safe_globals([MLPConfig])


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


def validate_model(model_path: str, device: str = "cpu") -> tuple[float, int, int]:
    """
    Validate trained model on test dataset.

    Returns:
        tuple: (accuracy, correct_count, total_count)
    """
    device = torch.device(device)

    # Load model
    checkpoint = torch.load(model_path, map_location=device)
    config = checkpoint["config"]

    model = MLP(config)
    model.load_state_dict(checkpoint["model_state_dict"])
    model.to(device)
    model.eval()

    print(f"Loaded model from: {model_path}")
    print(f"Training accuracy: {checkpoint.get('accuracy', 'N/A')}")
    print(f"Config: input={config.input_dim}, hidden={config.hidden_dims}, output={config.output_dim}")

    # Load test data
    test_loader = load_test_data()

    # Validate
    correct = 0
    total = 0

    with torch.no_grad():
        for images, labels in test_loader:
            images = images.view(-1, 784).to(device)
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
    checkpoint = torch.load(model_path, map_location=device)
    config = checkpoint["config"]

    model = MLP(config)
    model.load_state_dict(checkpoint["model_state_dict"])
    model.to(device)
    model.eval()

    # Load single test sample
    transform = transforms.Compose([
        transforms.ToTensor(),
        transforms.Normalize((0.1307,), (0.3081,)),
    ])
    test_dataset = datasets.MNIST("./data", train=False, download=True, transform=transform)

    import random
    idx = random.randint(0, len(test_dataset) - 1)
    image, label = test_dataset[idx]
    image_flat = image.view(1, -1).to(device)

    # Get prediction
    with torch.no_grad():
        probs = model.predict_proba(image_flat)[0]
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
        default="models/checkpoints/mnist_model.pt",
        help="Path to model checkpoint",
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

    if not Path(args.model_path).exists():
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
