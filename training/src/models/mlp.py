"""
MLP Model Definition for MNIST
"""

import torch
import torch.nn as nn
from dataclasses import dataclass
from typing import List


@dataclass
class MLPConfig:
    """MLP configuration"""

    input_dim: int
    hidden_dims: List[int]
    output_dim: int
    activation: str = "relu"


class MLP(nn.Module):
    """Multi-Layer Perceptron"""

    def __init__(self, config: MLPConfig):
        super().__init__()
        self.config = config

        layers = []
        prev_dim = config.input_dim

        for hidden_dim in config.hidden_dims:
            layers.append(nn.Linear(prev_dim, hidden_dim))
            if config.activation == "relu":
                layers.append(nn.ReLU())
            else:
                layers.append(nn.Tanh())
            prev_dim = hidden_dim

        layers.append(nn.Linear(prev_dim, config.output_dim))
        self.network = nn.Sequential(*layers)

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        return self.network(x)

    def predict(self, x: torch.Tensor) -> torch.Tensor:
        with torch.no_grad():
            return torch.argmax(self.forward(x), dim=-1)

    def predict_proba(self, x: torch.Tensor) -> torch.Tensor:
        with torch.no_grad():
            return torch.softmax(self.forward(x), dim=-1)
