#!/usr/bin/env python3
"""
MNIST Training Script

Supports both MLP and CNN models.
"""

import argparse
from pathlib import Path

import torch
import torch.nn as nn
from torch.utils.data import DataLoader
from torchvision import datasets, transforms
from tqdm import tqdm

from .models.mlp import MLP, MLPConfig
from .models.cnn import CNN, CNNConfig


def load_mnist(batch_size: int = 64, data_dir: str = "./data") -> tuple[DataLoader, DataLoader]:
    """Load MNIST dataset"""
    transform = transforms.Compose([
        transforms.ToTensor(),
        transforms.Normalize((0.1307,), (0.3081,)),
    ])

    train_dataset = datasets.MNIST(
        data_dir, train=True, download=True, transform=transform
    )
    test_dataset = datasets.MNIST(
        data_dir, train=False, download=True, transform=transform
    )

    train_loader = DataLoader(train_dataset, batch_size=batch_size, shuffle=True)
    test_loader = DataLoader(test_dataset, batch_size=batch_size, shuffle=False)

    return train_loader, test_loader


def create_model(model_type: str, dropout: float = 0.2):
    """Create model based on type"""
    if model_type == "mlp":
        config = MLPConfig(
            input_dim=784,
            hidden_dims=[128, 64],
            output_dim=10,
            activation="relu",
            dropout=dropout,
        )
        return MLP(config), config
    elif model_type == "cnn":
        config = CNNConfig(
            input_channels=1,
            input_height=28,
            input_width=28,
            conv_channels=[8, 16],
            kernel_size=3,
            fc_dims=[32],
            output_dim=10,
            dropout=dropout,
        )
        return CNN(config), config
    else:
        raise ValueError(f"Unknown model type: {model_type}")


def train_mnist(
    model_type: str = "mlp",
    epochs: int = 20,
    batch_size: int = 64,
    learning_rate: float = 0.001,
    device: str = "cpu",
    save_dir: str = "models/checkpoints",
    dropout: float = 0.2,
    weight_decay: float = 1e-4,
) -> float:
    """Train MNIST model"""
    device = torch.device(device)
    print(f"Using device: {device}")
    print(f"Model type: {model_type.upper()}")

    # Load data
    train_loader, test_loader = load_mnist(batch_size)
    print(f"Train samples: {len(train_loader.dataset)}")
    print(f"Test samples: {len(test_loader.dataset)}")

    # Create model
    model, config = create_model(model_type, dropout)
    model = model.to(device)

    # Print model info
    total_params = sum(p.numel() for p in model.parameters())
    print(f"Total parameters: {total_params:,}")

    # Loss and optimizer
    criterion = nn.CrossEntropyLoss()
    optimizer = torch.optim.Adam(model.parameters(), lr=learning_rate, weight_decay=weight_decay)

    best_accuracy = 0.0
    use_flat_input = model_type == "mlp"

    for epoch in range(epochs):
        # Training
        model.train()
        train_loss = 0.0

        for images, labels in tqdm(train_loader, desc=f"Epoch {epoch + 1}/{epochs}"):
            if use_flat_input:
                images = images.view(-1, 784).to(device)
            else:
                images = images.to(device)
            labels = labels.to(device)

            optimizer.zero_grad()
            outputs = model(images)
            loss = criterion(outputs, labels)
            loss.backward()
            optimizer.step()

            train_loss += loss.item()

        avg_train_loss = train_loss / len(train_loader)

        # Evaluation
        model.eval()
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
        print(f"Epoch {epoch + 1}: Loss={avg_train_loss:.4f}, Accuracy={accuracy:.4f}")

        # Save best model
        if accuracy > best_accuracy:
            best_accuracy = accuracy
            save_path = Path(save_dir)
            save_path.mkdir(parents=True, exist_ok=True)

            # Use model-specific filename
            filename = f"mnist_{model_type}.pt"

            torch.save(
                {
                    "model_type": model_type,
                    "model_state_dict": model.state_dict(),
                    "config": config,
                    "accuracy": accuracy,
                    "epoch": epoch + 1,
                },
                save_path / filename,
            )
            print(f"  -> Saved best model (accuracy: {accuracy:.4f})")

    print(f"\nTraining complete. Best accuracy: {best_accuracy:.4f}")
    return best_accuracy


def main():
    """Main entry point"""
    parser = argparse.ArgumentParser(description="Train MNIST model")
    parser.add_argument(
        "--model",
        type=str,
        default="mlp",
        choices=["mlp", "cnn"],
        help="Model type: mlp or cnn (default: mlp)",
    )
    parser.add_argument("--epochs", type=int, default=20, help="Number of epochs")
    parser.add_argument("--batch-size", type=int, default=64, help="Batch size")
    parser.add_argument("--lr", type=float, default=0.001, help="Learning rate")
    parser.add_argument(
        "--device",
        default="cpu",
        choices=["cpu", "cuda", "mps"],
        help="Device to use",
    )
    parser.add_argument(
        "--save-dir",
        default="models/checkpoints",
        help="Directory to save model",
    )
    parser.add_argument(
        "--dropout",
        type=float,
        default=0.2,
        help="Dropout rate (0 to disable)",
    )
    parser.add_argument(
        "--weight-decay",
        type=float,
        default=1e-4,
        help="Weight decay (L2 regularization)",
    )

    args = parser.parse_args()

    train_mnist(
        model_type=args.model,
        epochs=args.epochs,
        batch_size=args.batch_size,
        learning_rate=args.lr,
        device=args.device,
        save_dir=args.save_dir,
        dropout=args.dropout,
        weight_decay=args.weight_decay,
    )


if __name__ == "__main__":
    main()
