# MNIST推論システム構築手順書

## PC学習 → STM32推論 → シリアルログ記録

| 項目 | 内容 |
|------|------|
| 文書バージョン | 1.0 |
| 作成日 | 2025年12月 |
| 対象MCU | STM32H753ZIT6 (NUCLEO-H753ZI) |
| 学習環境 | Python 3.11 + PyTorch (trainコンテナ) |
| 推論環境 | C言語 + Eigen (devコンテナ) |

---

## 目次

1. [システム概要](#1-システム概要)
2. [環境構築](#2-環境構築)
3. [Step 1: MNIST学習（Python）](#3-step-1-mnist学習python)
4. [Step 2: 重みエクスポート](#4-step-2-重みエクスポート)
5. [Step 3: ファームウェア実装（C）](#5-step-3-ファームウェア実装c)
6. [Step 4: ビルド・書き込み](#6-step-4-ビルド書き込み)
7. [Step 5: テスト・ログ記録](#7-step-5-テストログ記録)
8. [コンテナ切り替えガイド](#8-コンテナ切り替えガイド)
9. [トラブルシューティング](#9-トラブルシューティング)
10. [付録](#10-付録)

---

## 1. システム概要

### 1.1 全体アーキテクチャ

```
┌─────────────────────────────────────────────────────────────────┐
│                    Development Host (Mac/Linux)                  │
│                                                                   │
│  ┌─────────────────────┐      ┌─────────────────────┐           │
│  │   trainコンテナ      │      │    devコンテナ       │           │
│  │  ┌───────────────┐  │      │  ┌───────────────┐  │           │
│  │  │ Python 3.11   │  │      │  │ PlatformIO    │  │           │
│  │  │ PyTorch       │  │      │  │ ARM Toolchain │  │           │
│  │  │ MNIST学習     │  │      │  │ Eigen         │  │           │
│  │  └───────┬───────┘  │      │  └───────┬───────┘  │           │
│  └──────────│──────────┘      └──────────│──────────┘           │
│             │                            │                       │
│             v                            v                       │
│  ┌─────────────────────────────────────────────────┐            │
│  │              Shared Volume                       │            │
│  │  weights.h  ←───── export.py                    │            │
│  │  firmware.bin ←─── pio build                    │            │
│  └─────────────────────────────────────────────────┘            │
│                            │                                     │
│                    st-flash (Host)                               │
│                            │ USB                                 │
│                            v                                     │
│  ┌─────────────────────────────────────────────────┐            │
│  │           NUCLEO-H753ZI (STM32H753)              │            │
│  │  ┌─────────────┐    ┌──────────────────┐        │            │
│  │  │ NN Inference │    │ Serial (UART2)   │        │            │
│  │  │ (C + Eigen)  │    │ 結果送信          │        │            │
│  │  └─────────────┘    └────────┬─────────┘        │            │
│  └──────────────────────────────│──────────────────┘            │
│                                 │ USB-Serial                     │
│                                 v                                │
│  ┌─────────────────────────────────────────────────┐            │
│  │           Host: ログ記録スクリプト                │            │
│  │           (Python pyserial)                      │            │
│  └─────────────────────────────────────────────────┘            │
└─────────────────────────────────────────────────────────────────┘
```

### 1.2 処理フロー

```
[Phase 1: 学習]
trainコンテナ起動 → MNIST学習 → モデル保存(.pt)

[Phase 2: エクスポート]
trainコンテナ内 → weights.h生成 → firmwareディレクトリへ配置

[Phase 3: ビルド]
devコンテナ起動 → PlatformIOビルド → firmware.bin生成

[Phase 4: 書き込み]
ホスト側 → st-flash → STM32へ書き込み

[Phase 5: テスト・ログ]
シリアル接続 → 推論テスト → ログファイル保存
```

### 1.3 MNISTモデル仕様

| 項目 | 値 | 備考 |
|------|-----|------|
| 入力次元 | 784 (28×28) | 0.0〜1.0正規化 |
| 隠れ層 | 128 → 64 | 2層MLP |
| 出力 | 10クラス | 数字0〜9 |
| パラメータ数 | 約109,000 | 784×128 + 128×64 + 64×10 |
| Flashサイズ | 約430KB | パラメータ × 4byte |
| 期待精度 | 97〜98% | MLP標準性能 |
| 推論時間 | 1〜5ms | STM32H7 @ 480MHz |

---

## 2. 環境構築

### 2.1 前提条件

以下が完了していること：
- `make init` による基本環境初期化
- Docker Desktop（macOS）またはDocker Engine（Linux）が起動中
- NUCLEO-H753ZIボードが接続可能

### 2.2 ディレクトリ構成

```bash
project-root/
├── docker/
│   ├── Dockerfile.dev          # 開発用（ビルド・書き込み）
│   └── Dockerfile.train        # 学習用（Python/PyTorch）
├── firmware/
│   ├── app/
│   │   ├── src/
│   │   │   ├── main.c          # 既存メイン（変更不要）
│   │   │   └── main_mnist.c    # MNIST用メイン（新規）
│   │   └── include/
│   ├── lib/
│   │   ├── eigen/              # Eigenライブラリ
│   │   └── nn_inference/       # NN推論ライブラリ（新規）
│   │       ├── nn_types.h
│   │       ├── nn_layers.h
│   │       ├── nn_inference.h
│   │       ├── nn_inference.c
│   │       └── weights.h       # 自動生成
│   ├── test/
│   └── platformio.ini
├── training/                    # Python学習環境（新規）
│   ├── requirements.txt
│   ├── src/
│   │   ├── models/
│   │   │   └── mlp.py
│   │   ├── train_mnist.py
│   │   └── export.py
│   ├── models/
│   │   └── checkpoints/
│   └── data/                    # MNISTデータ（自動DL）
├── logs/                        # 推論ログ保存先（新規）
├── scripts/
│   └── test_inference.py       # テスト・ログ記録スクリプト（新規）
├── docker-compose.yml
└── Makefile
```

### 2.3 trainコンテナの確認

trainコンテナが利用可能か確認：

```bash
# trainコンテナのビルド
make docker-build-train

# または直接
docker compose --profile ml build train
```

### 2.4 Eigenライブラリの追加（未導入の場合）

```bash
# devコンテナ起動
make dev-up
make dev-attach

# コンテナ内でEigen追加
cd /workspace/firmware/lib
git clone --depth 1 --branch 3.4.0 https://gitlab.com/libeigen/eigen.git eigen

# コンテナから抜ける
exit
```

### 2.5 必要ディレクトリの作成

```bash
# ホスト側で実行
mkdir -p training/src/models
mkdir -p training/models/checkpoints
mkdir -p training/data
mkdir -p logs
mkdir -p firmware/lib/nn_inference
```

---

## 3. Step 1: MNIST学習（Python）

### 3.1 trainコンテナへの切り替え

```bash
# trainコンテナを起動
docker compose --profile ml run --rm train bash

# コンテナ内で作業ディレクトリ確認
pwd  # /workspace/nn
```

### 3.2 requirements.txt作成

`training/requirements.txt`:

```txt
torch>=2.0.0
torchvision>=0.15.0
numpy>=1.24.0
tqdm>=4.65.0
pyserial>=3.5
```

### 3.3 MLPモデル定義

`training/src/models/mlp.py`:

```python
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

    def forward(self, x):
        return self.network(x)

    def predict(self, x):
        with torch.no_grad():
            return torch.argmax(self.forward(x), dim=-1)

    def predict_proba(self, x):
        with torch.no_grad():
            return torch.softmax(self.forward(x), dim=-1)
```

### 3.4 学習スクリプト

`training/src/train_mnist.py`:

```python
#!/usr/bin/env python3
"""
MNIST Training Script
"""
import argparse
import torch
import torch.nn as nn
from pathlib import Path
from tqdm import tqdm
from torchvision import datasets, transforms
from torch.utils.data import DataLoader

# Add parent directory to path for imports
import sys
sys.path.insert(0, str(Path(__file__).parent))
from models.mlp import MLP, MLPConfig


def load_mnist(batch_size: int = 64, data_dir: str = "./data"):
    """Load MNIST dataset"""
    transform = transforms.Compose([
        transforms.ToTensor(),
        transforms.Normalize((0.1307,), (0.3081,))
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


def train_mnist(
    epochs: int = 20,
    batch_size: int = 64,
    learning_rate: float = 0.001,
    device: str = "cpu",
    save_dir: str = "models/checkpoints"
):
    """Train MNIST model"""
    device = torch.device(device)
    print(f"Using device: {device}")

    # Load data
    train_loader, test_loader = load_mnist(batch_size)
    print(f"Train samples: {len(train_loader.dataset)}")
    print(f"Test samples: {len(test_loader.dataset)}")

    # Create model
    config = MLPConfig(
        input_dim=784,
        hidden_dims=[128, 64],
        output_dim=10,
        activation="relu"
    )
    model = MLP(config).to(device)

    # Print model info
    total_params = sum(p.numel() for p in model.parameters())
    print(f"Total parameters: {total_params:,}")

    # Loss and optimizer
    criterion = nn.CrossEntropyLoss()
    optimizer = torch.optim.Adam(model.parameters(), lr=learning_rate)

    best_accuracy = 0.0

    for epoch in range(epochs):
        # Training
        model.train()
        train_loss = 0.0

        for images, labels in tqdm(train_loader, desc=f"Epoch {epoch+1}/{epochs}"):
            images = images.view(-1, 784).to(device)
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
                images = images.view(-1, 784).to(device)
                labels = labels.to(device)
                predictions = model.predict(images)
                correct += (predictions == labels).sum().item()
                total += labels.size(0)

        accuracy = correct / total
        print(f"Epoch {epoch+1}: Loss={avg_train_loss:.4f}, Accuracy={accuracy:.4f}")

        # Save best model
        if accuracy > best_accuracy:
            best_accuracy = accuracy
            save_path = Path(save_dir)
            save_path.mkdir(parents=True, exist_ok=True)

            torch.save({
                "model_state_dict": model.state_dict(),
                "config": config,
                "accuracy": accuracy,
                "epoch": epoch + 1
            }, save_path / "mnist_model.pt")
            print(f"  -> Saved best model (accuracy: {accuracy:.4f})")

    print(f"\nTraining complete. Best accuracy: {best_accuracy:.4f}")
    return best_accuracy


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Train MNIST model")
    parser.add_argument("--epochs", type=int, default=20, help="Number of epochs")
    parser.add_argument("--batch-size", type=int, default=64, help="Batch size")
    parser.add_argument("--lr", type=float, default=0.001, help="Learning rate")
    parser.add_argument("--device", default="cpu", choices=["cpu", "cuda", "mps"],
                        help="Device to use")
    parser.add_argument("--save-dir", default="models/checkpoints",
                        help="Directory to save model")

    args = parser.parse_args()

    train_mnist(
        epochs=args.epochs,
        batch_size=args.batch_size,
        learning_rate=args.lr,
        device=args.device,
        save_dir=args.save_dir
    )
```

### 3.5 学習の実行

```bash
# trainコンテナ内で実行
cd /workspace/nn/training

# 依存関係インストール
pip install -r requirements.txt

# 学習実行
python src/train_mnist.py --epochs 20 --device cpu

# GPU使用可能な場合
python src/train_mnist.py --epochs 20 --device cuda
```

**期待される出力:**
```
Using device: cpu
Train samples: 60000
Test samples: 10000
Total parameters: 109,386
Epoch 1/20: 100%|██████████| 938/938 [00:15<00:00, 60.12it/s]
Epoch 1: Loss=0.3521, Accuracy=0.9423
  -> Saved best model (accuracy: 0.9423)
...
Epoch 20: Loss=0.0312, Accuracy=0.9798
  -> Saved best model (accuracy: 0.9798)

Training complete. Best accuracy: 0.9798
```

---

## 4. Step 2: 重みエクスポート

### 4.1 エクスポートスクリプト

`training/src/export.py`:

```python
#!/usr/bin/env python3
"""
Export PyTorch model weights to C header file
"""
import argparse
import torch
import numpy as np
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).parent))
from models.mlp import MLP


def format_array_1d(arr: np.ndarray, name: str) -> str:
    """Format 1D array as C array"""
    arr = arr.astype(np.float32)
    size = arr.shape[0]
    values = ", ".join(f"{v:.8f}f" for v in arr)
    return f"static const float {name}[{size}] = {{\n    {values}\n}};"


def format_array_2d(arr: np.ndarray, name: str) -> str:
    """Format 2D array as C array"""
    arr = arr.astype(np.float32)
    rows, cols = arr.shape

    lines = [f"static const float {name}[{rows}][{cols}] = {{"]
    for i, row in enumerate(arr):
        values = ", ".join(f"{v:.8f}f" for v in row)
        comma = "," if i < rows - 1 else ""
        lines.append(f"    {{{values}}}{comma}")
    lines.append("};")

    return "\n".join(lines)


def export_model(model_path: str, output_path: str, prefix: str = "mnist_"):
    """Export model weights to C header"""
    # Load checkpoint
    checkpoint = torch.load(model_path, map_location="cpu")
    config = checkpoint["config"]
    accuracy = checkpoint.get("accuracy", 0.0)

    # Reconstruct model
    model = MLP(config)
    model.load_state_dict(checkpoint["model_state_dict"])
    model.eval()

    # Extract layer info
    layers_info = []
    layer_idx = 0

    for name, param in model.named_parameters():
        arr = param.detach().cpu().numpy()
        if "weight" in name:
            layers_info.append({
                "idx": layer_idx,
                "weight_shape": arr.shape,
                "weight": arr
            })
        elif "bias" in name:
            layers_info[layer_idx]["bias_shape"] = arr.shape
            layers_info[layer_idx]["bias"] = arr
            layer_idx += 1

    # Generate header file
    lines = [
        "/**",
        " * @file weights.h",
        " * @brief Auto-generated MNIST model weights",
        f" * @note Accuracy: {accuracy:.4f}",
        f" * @note Input: {config.input_dim}, Hidden: {config.hidden_dims}, Output: {config.output_dim}",
        " * ",
        " * DO NOT EDIT - Generated by export.py",
        " */",
        "",
        "#ifndef NN_WEIGHTS_H",
        "#define NN_WEIGHTS_H",
        "",
        "#include <stdint.h>",
        "",
        "/* Model configuration */",
        f"#define NN_INPUT_DIM  {config.input_dim}",
        f"#define NN_HIDDEN1_DIM {config.hidden_dims[0]}",
        f"#define NN_HIDDEN2_DIM {config.hidden_dims[1]}",
        f"#define NN_OUTPUT_DIM {config.output_dim}",
        f"#define NN_NUM_LAYERS {len(layers_info)}",
        "",
    ]

    # Add weights and biases
    for layer in layers_info:
        idx = layer["idx"] + 1

        lines.append(f"/* Layer {idx} */")
        lines.append(format_array_2d(layer["weight"], f"{prefix}layer{idx}_weights"))
        lines.append("")
        lines.append(format_array_1d(layer["bias"], f"{prefix}layer{idx}_bias"))
        lines.append("")

    lines.extend([
        "#endif /* NN_WEIGHTS_H */",
        ""
    ])

    # Write file
    output = Path(output_path)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text("\n".join(lines))

    print(f"Exported to: {output_path}")
    print(f"  Input dim: {config.input_dim}")
    print(f"  Hidden dims: {config.hidden_dims}")
    print(f"  Output dim: {config.output_dim}")
    print(f"  Accuracy: {accuracy:.4f}")

    # Calculate size
    total_params = sum(
        layer["weight"].size + layer["bias"].size for layer in layers_info
    )
    print(f"  Total parameters: {total_params:,}")
    print(f"  Estimated Flash: {total_params * 4 / 1024:.1f} KB")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Export model to C header")
    parser.add_argument("model", type=str, help="Path to .pt model file")
    parser.add_argument("-o", "--output", type=str,
                        default="../firmware/lib/nn_inference/weights.h",
                        help="Output header file path")
    parser.add_argument("--prefix", type=str, default="mnist_",
                        help="Prefix for variable names")

    args = parser.parse_args()
    export_model(args.model, args.output, args.prefix)
```

### 4.2 エクスポートの実行

```bash
# trainコンテナ内で実行
cd /workspace/nn/training

python src/export.py models/checkpoints/mnist_model.pt \
    -o ../firmware/lib/nn_inference/weights.h \
    --prefix mnist_

# コンテナから抜ける
exit
```

**期待される出力:**
```
Exported to: ../firmware/lib/nn_inference/weights.h
  Input dim: 784
  Hidden dims: [128, 64]
  Output dim: 10
  Accuracy: 0.9798
  Total parameters: 109,386
  Estimated Flash: 426.5 KB
```

---

## 5. Step 3: ファームウェア実装（C）

### 5.1 NN型定義

`firmware/lib/nn_inference/nn_types.h`:

```c
/**
 * @file nn_types.h
 * @brief Neural Network type definitions
 */

#ifndef NN_TYPES_H
#define NN_TYPES_H

#include <stdint.h>
#include <stdbool.h>

/* Basic types */
typedef float float32_t;
typedef int32_t index_t;
typedef uint8_t action_t;

/* Inference result */
typedef struct {
    action_t action;        /* Predicted class (0-9) */
    float32_t confidence;   /* Confidence score (0.0-1.0) */
    uint32_t inference_us;  /* Inference time in microseconds */
} nn_result_t;

/* Error codes */
typedef enum {
    NN_OK = 0,
    NN_ERR_INVALID_INPUT,
    NN_ERR_DIMENSION_MISMATCH,
    NN_ERR_NULL_POINTER,
    NN_ERR_UNKNOWN
} nn_error_t;

#endif /* NN_TYPES_H */
```

### 5.2 NN層実装

`firmware/lib/nn_inference/nn_layers.h`:

```c
/**
 * @file nn_layers.h
 * @brief Neural Network layer operations
 */

#ifndef NN_LAYERS_H
#define NN_LAYERS_H

#include "nn_types.h"
#include <math.h>
#include <string.h>

/**
 * @brief ReLU activation function
 */
static inline void nn_relu(float32_t* data, index_t size) {
    for (index_t i = 0; i < size; i++) {
        if (data[i] < 0.0f) {
            data[i] = 0.0f;
        }
    }
}

/**
 * @brief Softmax activation function
 */
static inline void nn_softmax(float32_t* data, index_t size) {
    /* Find max for numerical stability */
    float32_t max_val = data[0];
    for (index_t i = 1; i < size; i++) {
        if (data[i] > max_val) {
            max_val = data[i];
        }
    }

    /* Compute exp and sum */
    float32_t sum = 0.0f;
    for (index_t i = 0; i < size; i++) {
        data[i] = expf(data[i] - max_val);
        sum += data[i];
    }

    /* Normalize */
    for (index_t i = 0; i < size; i++) {
        data[i] /= sum;
    }
}

/**
 * @brief Dense layer forward pass
 * @param input Input vector [in_dim]
 * @param weights Weight matrix [out_dim][in_dim]
 * @param bias Bias vector [out_dim]
 * @param output Output vector [out_dim]
 * @param in_dim Input dimension
 * @param out_dim Output dimension
 */
static inline void nn_dense_forward(
    const float32_t* input,
    const float32_t* weights,
    const float32_t* bias,
    float32_t* output,
    index_t in_dim,
    index_t out_dim
) {
    for (index_t i = 0; i < out_dim; i++) {
        float32_t sum = bias[i];
        const float32_t* w_row = weights + i * in_dim;
        for (index_t j = 0; j < in_dim; j++) {
            sum += w_row[j] * input[j];
        }
        output[i] = sum;
    }
}

/**
 * @brief Find argmax of vector
 */
static inline action_t nn_argmax(const float32_t* data, index_t size) {
    action_t max_idx = 0;
    float32_t max_val = data[0];

    for (index_t i = 1; i < size; i++) {
        if (data[i] > max_val) {
            max_val = data[i];
            max_idx = (action_t)i;
        }
    }

    return max_idx;
}

#endif /* NN_LAYERS_H */
```

### 5.3 NN推論インターフェース

`firmware/lib/nn_inference/nn_inference.h`:

```c
/**
 * @file nn_inference.h
 * @brief Neural Network inference interface for MNIST
 */

#ifndef NN_INFERENCE_H
#define NN_INFERENCE_H

#include "nn_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize NN inference engine
 * @return NN_OK on success
 */
nn_error_t nn_init(void);

/**
 * @brief Run inference on input data
 * @param input Input vector (784 elements, normalized 0.0-1.0)
 * @param result Output result structure
 * @return NN_OK on success
 */
nn_error_t nn_infer(const float32_t* input, nn_result_t* result);

/**
 * @brief Get model information string
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @return Pointer to buffer
 */
const char* nn_get_info(char* buffer, size_t buffer_size);

/**
 * @brief Run benchmark
 * @param iterations Number of iterations
 * @param avg_us Output average time in microseconds
 * @return NN_OK on success
 */
nn_error_t nn_benchmark(uint32_t iterations, uint32_t* avg_us);

#ifdef __cplusplus
}
#endif

#endif /* NN_INFERENCE_H */
```

### 5.4 NN推論実装

`firmware/lib/nn_inference/nn_inference.c`:

```c
/**
 * @file nn_inference.c
 * @brief Neural Network inference implementation
 */

#include "nn_inference.h"
#include "nn_layers.h"
#include "weights.h"
#include <stdio.h>
#include <string.h>

#ifndef UNIT_TEST
#include "stm32h7xx_hal.h"
#else
/* Mock for unit tests */
static uint32_t mock_tick = 0;
static inline uint32_t HAL_GetTick(void) { return mock_tick++; }
#endif

/* Intermediate buffers (static allocation) */
static float32_t layer1_output[NN_HIDDEN1_DIM];
static float32_t layer2_output[NN_HIDDEN2_DIM];
static float32_t layer3_output[NN_OUTPUT_DIM];

/* Timing */
static uint32_t get_time_us(void) {
#ifndef UNIT_TEST
    /* Use DWT cycle counter if available, otherwise HAL_GetTick */
    return HAL_GetTick() * 1000;  /* Convert ms to us (approximate) */
#else
    return mock_tick * 1000;
#endif
}

nn_error_t nn_init(void) {
    /* Nothing to initialize for static weights */
    return NN_OK;
}

nn_error_t nn_infer(const float32_t* input, nn_result_t* result) {
    if (input == NULL || result == NULL) {
        return NN_ERR_NULL_POINTER;
    }

    uint32_t start_time = get_time_us();

    /* Layer 1: Input(784) -> Hidden1(128) + ReLU */
    nn_dense_forward(
        input,
        (const float32_t*)mnist_layer1_weights,
        mnist_layer1_bias,
        layer1_output,
        NN_INPUT_DIM,
        NN_HIDDEN1_DIM
    );
    nn_relu(layer1_output, NN_HIDDEN1_DIM);

    /* Layer 2: Hidden1(128) -> Hidden2(64) + ReLU */
    nn_dense_forward(
        layer1_output,
        (const float32_t*)mnist_layer2_weights,
        mnist_layer2_bias,
        layer2_output,
        NN_HIDDEN1_DIM,
        NN_HIDDEN2_DIM
    );
    nn_relu(layer2_output, NN_HIDDEN2_DIM);

    /* Layer 3: Hidden2(64) -> Output(10) + Softmax */
    nn_dense_forward(
        layer2_output,
        (const float32_t*)mnist_layer3_weights,
        mnist_layer3_bias,
        layer3_output,
        NN_HIDDEN2_DIM,
        NN_OUTPUT_DIM
    );
    nn_softmax(layer3_output, NN_OUTPUT_DIM);

    /* Get prediction */
    result->action = nn_argmax(layer3_output, NN_OUTPUT_DIM);
    result->confidence = layer3_output[result->action];
    result->inference_us = get_time_us() - start_time;

    return NN_OK;
}

const char* nn_get_info(char* buffer, size_t buffer_size) {
    snprintf(buffer, buffer_size,
        "model=MNIST-MLP,input=%d,hidden1=%d,hidden2=%d,output=%d,version=1.0",
        NN_INPUT_DIM, NN_HIDDEN1_DIM, NN_HIDDEN2_DIM, NN_OUTPUT_DIM);
    return buffer;
}

nn_error_t nn_benchmark(uint32_t iterations, uint32_t* avg_us) {
    if (avg_us == NULL || iterations == 0) {
        return NN_ERR_INVALID_INPUT;
    }

    /* Dummy input */
    static float32_t dummy_input[NN_INPUT_DIM];
    memset(dummy_input, 0, sizeof(dummy_input));

    nn_result_t result;
    uint32_t total_us = 0;

    for (uint32_t i = 0; i < iterations; i++) {
        nn_infer(dummy_input, &result);
        total_us += result.inference_us;
    }

    *avg_us = total_us / iterations;
    return NN_OK;
}
```

### 5.5 MNIST用メインファイル（既存main.cと共存）

`firmware/app/src/main_mnist.c`:

```c
/**
 * @file main_mnist.c
 * @brief MNIST inference main application
 *
 * Build with: pio run -e mnist
 */

#include "stm32h7xx_hal.h"
#include "nn_inference.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* UART handle (USART3 on Nucleo-H753ZI) */
UART_HandleTypeDef huart3;

/* Command buffer */
#define CMD_BUFFER_SIZE 8192
static char cmd_buffer[CMD_BUFFER_SIZE];
static uint16_t cmd_index = 0;

/* Function prototypes */
static void SystemClock_Config(void);
static void UART3_Init(void);
static void Error_Handler(void);
static void process_command(const char* cmd);
static void uart_send(const char* str);

int main(void) {
    /* Initialize HAL */
    HAL_Init();
    SystemClock_Config();
    UART3_Init();

    /* Initialize NN */
    nn_init();

    /* Send ready message */
    uart_send("READY:STM32H753ZI MNIST Inference\r\n");

    uint8_t rx_byte;

    while (1) {
        /* Receive character */
        if (HAL_UART_Receive(&huart3, &rx_byte, 1, 10) == HAL_OK) {
            if (rx_byte == '\n' || rx_byte == '\r') {
                if (cmd_index > 0) {
                    cmd_buffer[cmd_index] = '\0';
                    process_command(cmd_buffer);
                    cmd_index = 0;
                }
            } else if (cmd_index < CMD_BUFFER_SIZE - 1) {
                cmd_buffer[cmd_index++] = (char)rx_byte;
            }
        }
    }
}

static void process_command(const char* cmd) {
    char response[256];

    if (strcmp(cmd, "PING") == 0) {
        uart_send("PONG\r\n");
    }
    else if (strcmp(cmd, "INFO") == 0) {
        char info[128];
        nn_get_info(info, sizeof(info));
        snprintf(response, sizeof(response), "OK:INFO:%s\r\n", info);
        uart_send(response);
    }
    else if (strncmp(cmd, "INFER ", 6) == 0) {
        /* Parse input data */
        static float input[NN_INPUT_DIM];
        const char* data_str = cmd + 6;
        char* token;
        char* data_copy = strdup(data_str);
        int idx = 0;

        token = strtok(data_copy, ",");
        while (token != NULL && idx < NN_INPUT_DIM) {
            input[idx++] = (float)atof(token);
            token = strtok(NULL, ",");
        }
        free(data_copy);

        if (idx != NN_INPUT_DIM) {
            snprintf(response, sizeof(response),
                "ERR:E002:Invalid input dimension (got %d, expected %d)\r\n",
                idx, NN_INPUT_DIM);
            uart_send(response);
            return;
        }

        /* Run inference */
        nn_result_t result;
        nn_error_t err = nn_infer(input, &result);

        if (err == NN_OK) {
            snprintf(response, sizeof(response),
                "OK:INFER:action=%d,conf=%.4f,time_us=%lu\r\n",
                result.action, result.confidence, result.inference_us);
        } else {
            snprintf(response, sizeof(response), "ERR:E003:Inference failed\r\n");
        }
        uart_send(response);
    }
    else if (strncmp(cmd, "BENCH ", 6) == 0) {
        uint32_t iterations = (uint32_t)atoi(cmd + 6);
        if (iterations == 0) iterations = 100;

        uint32_t avg_us;
        nn_benchmark(iterations, &avg_us);

        snprintf(response, sizeof(response),
            "OK:BENCH:iterations=%lu,avg_us=%lu\r\n",
            iterations, avg_us);
        uart_send(response);
    }
    else {
        uart_send("ERR:E001:Unknown command\r\n");
    }
}

static void uart_send(const char* str) {
    HAL_UART_Transmit(&huart3, (uint8_t*)str, strlen(str), HAL_MAX_DELAY);
}

static void UART3_Init(void) {
    __HAL_RCC_USART3_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    huart3.Instance = USART3;
    huart3.Init.BaudRate = 115200;
    huart3.Init.WordLength = UART_WORDLENGTH_8B;
    huart3.Init.StopBits = UART_STOPBITS_1;
    huart3.Init.Parity = UART_PARITY_NONE;
    huart3.Init.Mode = UART_MODE_TX_RX;
    huart3.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart3.Init.OverSampling = UART_OVERSAMPLING_16;

    if (HAL_UART_Init(&huart3) != HAL_OK) {
        Error_Handler();
    }
}

static void SystemClock_Config(void) {
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    while(!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_BYPASS;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 1;
    RCC_OscInitStruct.PLL.PLLN = 120;
    RCC_OscInitStruct.PLL.PLLP = 2;
    RCC_OscInitStruct.PLL.PLLQ = 2;
    RCC_OscInitStruct.PLL.PLLR = 2;
    RCC_OscInitStruct.PLL.PLLRGE = RCC_PLL1VCIRANGE_3;
    RCC_OscInitStruct.PLL.PLLVCOSEL = RCC_PLL1VCOWIDE;
    RCC_OscInitStruct.PLL.PLLFRACN = 0;

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2
                                | RCC_CLOCKTYPE_D3PCLK1 | RCC_CLOCKTYPE_D1PCLK1;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV2;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV2;
    RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV2;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK) {
        Error_Handler();
    }
}

static void Error_Handler(void) {
    __disable_irq();
    while (1) {}
}
```

### 5.6 platformio.ini への環境追加

既存の`platformio.ini`に以下を追加（既存設定は維持）：

```ini
; =============================================================
; MNIST推論環境（既存環境に追加）
; =============================================================
[env:mnist]
extends = common
build_type = release
build_flags =
    ${common.build_flags}
    -O2
    -DUSE_MNIST_MODEL
    -I ../lib/nn_inference
    -I ../lib/eigen

; MNIST用のソースファイルを使用
src_filter =
    +<../app/src/main_mnist.c>
    -<../app/src/main.c>
    +<../bsp/src/>

; NN推論ライブラリを追加
lib_deps =
    ${common.lib_deps}

upload_protocol = stlink

; =============================================================
; MNIST デバッグ環境
; =============================================================
[env:mnist-debug]
extends = env:mnist
build_type = debug
build_flags =
    ${env:mnist.build_flags}
    -O0
    -g3
    -DDEBUG

debug_tool = stlink
```

---

## 6. Step 4: ビルド・書き込み

### 6.1 devコンテナへの切り替え

```bash
# devコンテナを起動
make dev-up

# コンテナに接続
make dev-attach

# 作業ディレクトリ確認
pwd  # /workspace/firmware
```

### 6.2 ビルドの実行

```bash
# コンテナ内で実行

# MNIST環境でビルド
pio run -e mnist

# ビルド成功時の出力例
# RAM:   [=         ]   7.2% (used 37892 bytes from 524288 bytes)
# Flash: [====      ]  43.1% (used 451328 bytes from 1048576 bytes)
```

### 6.3 書き込み

```bash
# コンテナから抜ける
exit

# macOS: ホスト側で書き込み
make flash-host

# または直接
st-flash write firmware/.pio/build/mnist/firmware.bin 0x08000000

# Linux/WSL2: コンテナ内から書き込み可能
make dev-linux
# コンテナ内で
pio run -e mnist -t upload
```

---

## 7. Step 5: テスト・ログ記録

### 7.1 テスト・ログ記録スクリプト

`scripts/test_inference.py`:

```python
#!/usr/bin/env python3
"""
STM32 MNIST Inference Test and Logging Script
"""
import argparse
import serial
import time
import sys
import os
from datetime import datetime
from pathlib import Path

# Add training directory for MNIST loading
sys.path.insert(0, str(Path(__file__).parent.parent / "training" / "src"))

import numpy as np


def load_mnist_samples(n_samples: int = 10, data_dir: str = "training/data"):
    """Load random MNIST test samples"""
    try:
        from torchvision import datasets, transforms
        import torch
    except ImportError:
        print("Error: PyTorch not installed. Install with: pip install torch torchvision")
        sys.exit(1)

    transform = transforms.Compose([
        transforms.ToTensor(),
        transforms.Normalize((0.1307,), (0.3081,))
    ])

    test_dataset = datasets.MNIST(
        data_dir, train=False, download=True, transform=transform
    )

    indices = np.random.choice(len(test_dataset), n_samples, replace=False)
    samples = []

    for idx in indices:
        image, label = test_dataset[idx]
        flat_image = image.view(-1).numpy()
        samples.append((flat_image, label))

    return samples


def connect_device(port: str, baudrate: int = 115200, timeout: float = 2.0):
    """Connect to STM32 device"""
    print(f"Connecting to {port}...")
    ser = serial.Serial(port, baudrate, timeout=timeout)
    time.sleep(2)  # Wait for device ready

    # Flush buffers
    ser.reset_input_buffer()
    ser.reset_output_buffer()

    # Test connection
    ser.write(b"PING\n")
    response = ser.readline().decode().strip()

    if response != "PONG":
        print(f"Connection failed. Expected 'PONG', got '{response}'")
        ser.close()
        return None

    print("Connected successfully!")
    return ser


def get_device_info(ser: serial.Serial) -> str:
    """Get device information"""
    ser.write(b"INFO\n")
    response = ser.readline().decode().strip()
    return response


def run_inference(ser: serial.Serial, input_data: np.ndarray) -> dict:
    """Run inference on device"""
    # Format input as comma-separated values
    data_str = ",".join(f"{v:.6f}" for v in input_data)
    cmd = f"INFER {data_str}\n"

    ser.write(cmd.encode())
    response = ser.readline().decode().strip()

    if response.startswith("OK:INFER:"):
        # Parse response: OK:INFER:action=X,conf=Y,time_us=Z
        parts = response.split(":")[2]
        result = {}
        for item in parts.split(","):
            key, value = item.split("=")
            if key == "action":
                result[key] = int(value)
            elif key == "conf":
                result[key] = float(value)
            elif key == "time_us":
                result[key] = int(value)
        return result
    else:
        return {"error": response}


def run_benchmark(ser: serial.Serial, iterations: int = 100) -> dict:
    """Run benchmark on device"""
    cmd = f"BENCH {iterations}\n"
    ser.write(cmd.encode())
    response = ser.readline().decode().strip()

    if response.startswith("OK:BENCH:"):
        parts = response.split(":")[2]
        result = {}
        for item in parts.split(","):
            key, value = item.split("=")
            result[key] = int(value)
        return result
    else:
        return {"error": response}


def run_test(
    port: str,
    n_samples: int = 10,
    log_file: str = None,
    run_bench: bool = True
):
    """Run inference test and log results"""
    # Connect to device
    ser = connect_device(port)
    if ser is None:
        return False

    # Prepare log
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    if log_file is None:
        log_file = f"logs/inference_log_{timestamp}.txt"

    Path(log_file).parent.mkdir(parents=True, exist_ok=True)

    results = []

    try:
        # Get device info
        info = get_device_info(ser)
        print(f"Device info: {info}")

        # Load test samples
        print(f"\nLoading {n_samples} MNIST test samples...")
        samples = load_mnist_samples(n_samples)

        # Run inference tests
        print("\nRunning inference tests...")
        correct = 0
        total_time = 0

        for i, (image, label) in enumerate(samples):
            result = run_inference(ser, image)

            if "error" in result:
                print(f"  [{i+1}/{n_samples}] Error: {result['error']}")
                continue

            pred = result["action"]
            conf = result["conf"]
            time_us = result["time_us"]

            is_correct = pred == label
            if is_correct:
                correct += 1
            total_time += time_us

            status = "OK" if is_correct else "NG"
            print(f"  [{i+1}/{n_samples}] Label={label}, Pred={pred}, "
                  f"Conf={conf:.4f}, Time={time_us}us [{status}]")

            results.append({
                "index": i,
                "label": int(label),
                "prediction": pred,
                "confidence": conf,
                "time_us": time_us,
                "correct": is_correct
            })

        accuracy = correct / len(samples) if samples else 0
        avg_time = total_time / len(samples) if samples else 0

        print(f"\n=== Results ===")
        print(f"Accuracy: {correct}/{len(samples)} ({accuracy*100:.1f}%)")
        print(f"Average inference time: {avg_time:.1f} us")

        # Run benchmark
        bench_result = None
        if run_bench:
            print(f"\nRunning benchmark (100 iterations)...")
            bench_result = run_benchmark(ser, 100)
            if "error" not in bench_result:
                print(f"Benchmark: {bench_result['iterations']} iterations, "
                      f"avg {bench_result['avg_us']} us")

        # Write log file
        with open(log_file, "w") as f:
            f.write(f"MNIST Inference Test Log\n")
            f.write(f"========================\n\n")
            f.write(f"Timestamp: {timestamp}\n")
            f.write(f"Device: {info}\n")
            f.write(f"Samples: {n_samples}\n\n")

            f.write(f"Results:\n")
            f.write(f"-" * 60 + "\n")
            for r in results:
                status = "OK" if r["correct"] else "NG"
                f.write(f"[{r['index']+1:3d}] Label={r['label']}, "
                       f"Pred={r['prediction']}, "
                       f"Conf={r['confidence']:.4f}, "
                       f"Time={r['time_us']}us [{status}]\n")

            f.write(f"-" * 60 + "\n\n")
            f.write(f"Summary:\n")
            f.write(f"  Accuracy: {correct}/{len(samples)} ({accuracy*100:.1f}%)\n")
            f.write(f"  Average time: {avg_time:.1f} us\n")

            if bench_result and "error" not in bench_result:
                f.write(f"\nBenchmark:\n")
                f.write(f"  Iterations: {bench_result['iterations']}\n")
                f.write(f"  Average time: {bench_result['avg_us']} us\n")

        print(f"\nLog saved to: {log_file}")
        return True

    except Exception as e:
        print(f"Error: {e}")
        return False

    finally:
        ser.close()


def main():
    parser = argparse.ArgumentParser(
        description="STM32 MNIST Inference Test and Logging"
    )
    parser.add_argument(
        "--port", "-p",
        default="/dev/tty.usbmodem*",
        help="Serial port (default: /dev/tty.usbmodem* for macOS)"
    )
    parser.add_argument(
        "--samples", "-n",
        type=int,
        default=10,
        help="Number of test samples (default: 10)"
    )
    parser.add_argument(
        "--log", "-l",
        type=str,
        default=None,
        help="Log file path (default: logs/inference_log_TIMESTAMP.txt)"
    )
    parser.add_argument(
        "--no-bench",
        action="store_true",
        help="Skip benchmark"
    )

    args = parser.parse_args()

    # Handle glob pattern for port
    port = args.port
    if "*" in port:
        import glob
        ports = glob.glob(port)
        if not ports:
            print(f"No serial port found matching: {port}")
            print("Available ports:")
            if sys.platform == "darwin":
                os.system("ls /dev/tty.usb*")
            else:
                os.system("ls /dev/ttyACM* /dev/ttyUSB* 2>/dev/null")
            sys.exit(1)
        port = ports[0]
        print(f"Using port: {port}")

    success = run_test(
        port=port,
        n_samples=args.samples,
        log_file=args.log,
        run_bench=not args.no_bench
    )

    sys.exit(0 if success else 1)


if __name__ == "__main__":
    main()
```

### 7.2 テストの実行

```bash
# ホスト側で実行（Pythonが必要）

# 依存関係インストール
pip install pyserial torch torchvision

# テスト実行（10サンプル）
python scripts/test_inference.py --port /dev/tty.usbmodem* --samples 10

# 20サンプルでテスト、ログファイル指定
python scripts/test_inference.py -n 20 -l logs/my_test.txt

# ベンチマークをスキップ
python scripts/test_inference.py --no-bench
```

**期待される出力:**
```
Using port: /dev/tty.usbmodem14203
Connecting to /dev/tty.usbmodem14203...
Connected successfully!
Device info: OK:INFO:model=MNIST-MLP,input=784,hidden1=128,hidden2=64,output=10,version=1.0

Loading 10 MNIST test samples...

Running inference tests...
  [1/10] Label=7, Pred=7, Conf=0.9823, Time=2341us [OK]
  [2/10] Label=2, Pred=2, Conf=0.9156, Time=2298us [OK]
  [3/10] Label=1, Pred=1, Conf=0.9912, Time=2312us [OK]
  ...

=== Results ===
Accuracy: 10/10 (100.0%)
Average inference time: 2315.4 us

Running benchmark (100 iterations)...
Benchmark: 100 iterations, avg 2287 us

Log saved to: logs/inference_log_20251225_143052.txt
```

### 7.3 ログファイル形式

```
MNIST Inference Test Log
========================

Timestamp: 20251225_143052
Device: OK:INFO:model=MNIST-MLP,input=784,hidden1=128,hidden2=64,output=10,version=1.0
Samples: 10

Results:
------------------------------------------------------------
[  1] Label=7, Pred=7, Conf=0.9823, Time=2341us [OK]
[  2] Label=2, Pred=2, Conf=0.9156, Time=2298us [OK]
[  3] Label=1, Pred=1, Conf=0.9912, Time=2312us [OK]
...
------------------------------------------------------------

Summary:
  Accuracy: 10/10 (100.0%)
  Average time: 2315.4 us

Benchmark:
  Iterations: 100
  Average time: 2287 us
```

---

## 8. コンテナ切り替えガイド

### 8.1 コンテナの役割

| コンテナ | 用途 | 含まれるもの |
|----------|------|--------------|
| **train** | NN学習・エクスポート | Python 3.11, PyTorch, NumPy |
| **dev** | ビルド・書き込み・デバッグ | PlatformIO, ARM Toolchain, Eigen |

### 8.2 切り替えフロー図

```
[学習フェーズ]
    │
    v
┌─────────────────────────────────────────┐
│ trainコンテナ                            │
│   docker compose --profile ml run train │
│                                          │
│   1. pip install -r requirements.txt    │
│   2. python train_mnist.py              │
│   3. python export.py → weights.h       │
│                                          │
│   exit                                   │
└─────────────────────────────────────────┘
    │
    │ weights.h (共有ボリューム経由)
    v
[ビルドフェーズ]
    │
    v
┌─────────────────────────────────────────┐
│ devコンテナ                              │
│   make dev-up && make dev-attach        │
│                                          │
│   1. cd /workspace/firmware             │
│   2. pio run -e mnist                   │
│                                          │
│   exit                                   │
└─────────────────────────────────────────┘
    │
    │ firmware.bin (共有ボリューム経由)
    v
[書き込みフェーズ]
    │
    v
┌─────────────────────────────────────────┐
│ ホスト側                                 │
│                                          │
│   make flash-host                        │
│   または st-flash write ...             │
└─────────────────────────────────────────┘
```

### 8.3 コマンド早見表

```bash
# === trainコンテナ（学習用） ===

# 起動（ワンショット）
docker compose --profile ml run --rm train bash

# 学習実行
python src/train_mnist.py --epochs 20

# 重みエクスポート
python src/export.py models/checkpoints/mnist_model.pt \
    -o ../firmware/lib/nn_inference/weights.h

# コンテナ終了
exit


# === devコンテナ（ビルド用） ===

# バックグラウンド起動
make dev-up

# 接続
make dev-attach

# ビルド
pio run -e mnist

# コンテナから抜ける（コンテナは継続）
exit

# コンテナ停止
make dev-down


# === ホスト側 ===

# 書き込み（macOS）
make flash-host

# テスト実行
python scripts/test_inference.py --port /dev/tty.usbmodem* --samples 20
```

### 8.4 Makefile拡張（オプション）

`Makefile`に以下のターゲットを追加すると便利：

```makefile
# === MNIST NN開発用ターゲット ===

# trainコンテナで学習
train-mnist:
	docker compose --profile ml run --rm train bash -c \
		"cd training && pip install -r requirements.txt && \
		 python src/train_mnist.py --epochs 20"

# trainコンテナでエクスポート
export-mnist:
	docker compose --profile ml run --rm train bash -c \
		"cd training && python src/export.py \
		 models/checkpoints/mnist_model.pt \
		 -o ../firmware/lib/nn_inference/weights.h"

# MNIST環境でビルド
build-mnist:
	$(COMPOSE) run --rm dev pio run -e mnist

# MNIST環境でビルド＆書き込み（Linux/WSL2）
flash-mnist:
	$(COMPOSE_LINUX) run --rm dev pio run -e mnist -t upload

# MNISTパイプライン全体（学習→エクスポート→ビルド→書き込み）
pipeline-mnist: train-mnist export-mnist build-mnist flash-host

# テスト実行
test-mnist:
	python scripts/test_inference.py --port /dev/tty.usbmodem* --samples 20
```

---

## 9. トラブルシューティング

### 9.1 学習関連

| 問題 | 原因 | 解決策 |
|------|------|--------|
| `ModuleNotFoundError: torch` | PyTorch未インストール | `pip install torch torchvision` |
| メモリエラー | バッチサイズが大きい | `--batch-size 32` に変更 |
| 学習が遅い | CPUで実行中 | `--device cuda` (GPU) または `--device mps` (Apple Silicon) |
| `CUDA out of memory` | GPUメモリ不足 | バッチサイズ削減、または `--device cpu` |

### 9.2 ビルド関連

| 問題 | 原因 | 解決策 |
|------|------|--------|
| `weights.h not found` | エクスポート未実行 | trainコンテナでexport.py実行 |
| `Eigen/Dense: No such file` | Eigen未導入 | Eigenをlib/に追加 |
| Flash容量超過 | モデルサイズ過大 | 隠れ層サイズ削減 |
| リンクエラー | ソースファイル不足 | platformio.iniのsrc_filter確認 |

### 9.3 書き込み関連

| 問題 | 原因 | 解決策 |
|------|------|--------|
| `st-flash: command not found` | stlink未インストール | `brew install stlink` (macOS) |
| `USB device not found` | デバイス未接続/認識不良 | USB再接続、ケーブル確認 |
| 書き込み失敗 | 権限不足 | udevルール設定 (Linux) |

### 9.4 シリアル通信関連

| 問題 | 原因 | 解決策 |
|------|------|--------|
| ポートが見つからない | デバイス未接続 | `ls /dev/tty.usb*` で確認 |
| 応答がない | ボーレート不一致 | 115200確認 |
| 文字化け | 改行コード問題 | LF (\n) 使用 |
| `PONG`が返らない | ファームウェア問題 | 再書き込み |

### 9.5 推論関連

| 問題 | 原因 | 解決策 |
|------|------|--------|
| 精度が低い | 正規化パラメータ不一致 | mean=0.1307, std=0.3081確認 |
| 推論時間が長い | 最適化オフ | `-O2`フラグ確認 |
| 入力次元エラー | データフォーマット不一致 | 784要素確認 |

---

## 10. 付録

### 10.1 コマンドリファレンス

#### コンテナ操作

```bash
# trainコンテナ
docker compose --profile ml run --rm train bash     # 起動
docker compose --profile ml build train              # ビルド

# devコンテナ
make dev-up          # バックグラウンド起動
make dev-attach      # 接続
make dev-down        # 停止
make dev             # ワンショット起動
make status          # 状態確認
```

#### ビルド

```bash
# devコンテナ内
pio run -e mnist             # MNISTビルド
pio run -e mnist-debug       # デバッグビルド
pio run -e debug             # 既存環境ビルド（main.c使用）
pio run -t clean             # クリーン
```

#### 書き込み

```bash
# macOS（ホスト側）
make flash-host
st-flash write firmware/.pio/build/mnist/firmware.bin 0x08000000

# Linux/WSL2（devコンテナ内）
pio run -e mnist -t upload
```

#### シリアル通信

```bash
# シリアルモニタ
screen /dev/tty.usbmodem* 115200    # macOS
screen /dev/ttyACM0 115200          # Linux

# コマンド
PING                    # → PONG
INFO                    # → モデル情報
INFER 0.1,0.2,...       # → 推論結果
BENCH 100               # → ベンチマーク結果
```

### 10.2 ファイル一覧

| パス | 説明 |
|------|------|
| `training/src/models/mlp.py` | MLPモデル定義 |
| `training/src/train_mnist.py` | 学習スクリプト |
| `training/src/export.py` | 重みエクスポート |
| `training/models/checkpoints/mnist_model.pt` | 学習済みモデル |
| `firmware/lib/nn_inference/nn_types.h` | 型定義 |
| `firmware/lib/nn_inference/nn_layers.h` | 層実装 |
| `firmware/lib/nn_inference/nn_inference.h` | 推論インターフェース |
| `firmware/lib/nn_inference/nn_inference.c` | 推論実装 |
| `firmware/lib/nn_inference/weights.h` | 重み（自動生成） |
| `firmware/app/src/main_mnist.c` | MNIST用メイン |
| `scripts/test_inference.py` | テスト・ログスクリプト |
| `logs/` | 推論ログ保存先 |

### 10.3 シリアルプロトコル仕様

| コマンド | 説明 | レスポンス |
|----------|------|------------|
| `PING` | 疎通確認 | `PONG` |
| `INFO` | モデル情報取得 | `OK:INFO:model=...,input=...,output=...` |
| `INFER <data>` | 推論実行 | `OK:INFER:action=X,conf=Y,time_us=Z` |
| `BENCH <n>` | ベンチマーク | `OK:BENCH:iterations=N,avg_us=M` |

エラーレスポンス:
- `ERR:E001:Unknown command`
- `ERR:E002:Invalid input dimension`
- `ERR:E003:Inference failed`

---

## 変更履歴

| 版 | 日付 | 変更内容 |
|----|------|----------|
| 1.0 | 2025-12-25 | 初版作成 |
