"""
CNN Model Definition for MNIST

Lightweight CNN optimized for STM32 inference.
"""

import torch
import torch.nn as nn
from dataclasses import dataclass
from typing import List


@dataclass
class CNNConfig:
    """CNN configuration"""

    input_channels: int = 1
    input_height: int = 28
    input_width: int = 28
    conv_channels: List[int] = None  # [8, 16]
    kernel_size: int = 3
    fc_dims: List[int] = None  # [32]
    output_dim: int = 10
    dropout: float = 0.0

    def __post_init__(self):
        if self.conv_channels is None:
            self.conv_channels = [8, 16]
        if self.fc_dims is None:
            self.fc_dims = [32]


class CNN(nn.Module):
    """
    Lightweight CNN for MNIST

    Architecture:
    - Conv2d(1, 8, 3) + ReLU + MaxPool(2)  -> 8x13x13
    - Conv2d(8, 16, 3) + ReLU + MaxPool(2) -> 16x5x5
    - Flatten -> 400
    - Linear(400, 32) + ReLU
    - Linear(32, 10)

    Total params: ~14,410 (vs MLP's 109,386)
    """

    def __init__(self, config: CNNConfig):
        super().__init__()
        self.config = config

        # Build convolutional layers
        conv_layers = []
        in_channels = config.input_channels
        h, w = config.input_height, config.input_width

        for out_channels in config.conv_channels:
            conv_layers.append(
                nn.Conv2d(in_channels, out_channels, config.kernel_size, padding=0)
            )
            conv_layers.append(nn.ReLU())
            conv_layers.append(nn.MaxPool2d(2))
            # Update dimensions
            h = (h - config.kernel_size + 1) // 2
            w = (w - config.kernel_size + 1) // 2
            in_channels = out_channels

        self.conv = nn.Sequential(*conv_layers)
        self.flatten_dim = in_channels * h * w

        # Build fully connected layers
        fc_layers = []
        prev_dim = self.flatten_dim

        for fc_dim in config.fc_dims:
            fc_layers.append(nn.Linear(prev_dim, fc_dim))
            fc_layers.append(nn.ReLU())
            if config.dropout > 0:
                fc_layers.append(nn.Dropout(config.dropout))
            prev_dim = fc_dim

        fc_layers.append(nn.Linear(prev_dim, config.output_dim))
        self.fc = nn.Sequential(*fc_layers)

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        # x shape: (batch, 1, 28, 28) or (batch, 784)
        if x.dim() == 2:
            # Reshape flat input to image
            batch_size = x.size(0)
            x = x.view(batch_size, 1, 28, 28)

        x = self.conv(x)
        x = x.view(x.size(0), -1)  # Flatten
        x = self.fc(x)
        return x

    def predict(self, x: torch.Tensor) -> torch.Tensor:
        self.eval()
        with torch.no_grad():
            return torch.argmax(self.forward(x), dim=-1)

    def predict_proba(self, x: torch.Tensor) -> torch.Tensor:
        self.eval()
        with torch.no_grad():
            return torch.softmax(self.forward(x), dim=-1)
