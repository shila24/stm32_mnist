# STM32H753ZI MNIST推論システム

STM32H753ZIT6マイコン上でMNIST手書き数字認識を実行するDocker開発環境です。

## 🚀 クイックスタート

### 前提条件

- Docker Desktop (macOS/Windows) または Docker Engine (Linux)
- Git
- st-flash (macOSで書き込みを行う場合: `brew install stlink`)
- uv (Python環境管理: `brew install uv`)

### 1. セットアップ

```bash
# リポジトリをクローン
git clone https://github.com/kklab-github/stm32-mnist.git
cd stm32-mnist

# Python環境構築（推論テスト用）
cd training && uv sync && cd ..
```

### 2. ファームウェアビルド・書き込み

```bash
# MLPモデルをビルド
docker compose run --rm dev pio run -e mnist_mlp

# STM32に書き込み (macOS)
st-flash write firmware/.pio/build/mnist_mlp/firmware.bin 0x08000000

# CNNモデルの場合
docker compose run --rm dev pio run -e mnist_cnn
st-flash write firmware/.pio/build/mnist_cnn/firmware.bin 0x08000000
```

### 3. 推論テスト実行

```bash
cd training

# 基本テスト（10サンプル）
uv run python ../scripts/test_inference.py

# JSON出力で保存
uv run python ../scripts/test_inference.py --samples 20 --json

# ポートを指定（macOSの場合）
uv run python ../scripts/test_inference.py -p /dev/tty.usbmodem103
```

### 出力例

```
Connecting to /dev/tty.usbmodem103...
Testing connection with PING...
Connected successfully!
Device info: OK:INFO:model=MNIST-MLP,input=784,hidden1=128,hidden2=64,output=10,version=1.0

Loading 5 MNIST test samples...

Running inference tests...
  [1/5] Label=4, Pred=4, Conf=0.9982, Time=206000us [OK]
  [2/5] Label=3, Pred=3, Conf=0.9821, Time=206000us [OK]
  ...

=== Results ===
Accuracy: 5/5 (100.0%)
Average inference time: 205800.0 us

Log saved to: logs/inference_log_20251226_143627.json
```

## 📁 プロジェクト構造

```
stm32h753zi-project/
├── docker/              # Dockerファイル
├── firmware/            # ファームウェアソースコード
│   ├── app/             # アプリケーション層（HAL非依存）
│   ├── bsp/             # BSP層（ボード依存）
│   ├── nn/              # NN推論コード
│   └── platformio.ini   # PlatformIO設定
├── nn/                  # NN学習環境
│   ├── models/          # 学習済みモデル
│   ├── training/        # 学習スクリプト
│   └── converter/       # TFLite変換ツール
├── sils/                # SILS（シミュレーション）
├── scripts/             # ユーティリティスクリプト
├── versions.yml         # バージョン定義（唯一の真実）
└── Makefile             # コマンドショートカット
```

## 🛠 主なコマンド

### Makefileを使用する場合

```bash
# ヘルプ表示
make help

# 初期セットアップ（初回のみ）
make init

# MLP: ビルド → 書き込み → テスト
make build-mnist        # ビルド
make flash-mnist        # 書き込み (macOS: st-flash使用)
make test-mnist         # 推論テスト

# CNN: ビルド → 書き込み → テスト
make build-mnist-cnn    # ビルド
make flash-mnist-cnn    # 書き込み
make test-mnist-cnn     # 推論テスト

# 学習から実行まで（フルワークフロー）
make train-mnist        # MLP学習
make export-mnist       # 重みエクスポート
make build-mnist        # ビルド
make flash-mnist        # 書き込み
make test-mnist         # テスト

# ネイティブテスト（PC上でCコードをテスト）
make validate-c         # MLPテスト
make validate-c-cnn     # CNNテスト
```

### Docker Composeを直接使用する場合

```bash
# MLPビルド・書き込み
docker compose run --rm dev pio run -e mnist_mlp
st-flash write firmware/.pio/build/mnist_mlp/firmware.bin 0x08000000

# CNNビルド・書き込み
docker compose run --rm dev pio run -e mnist_cnn
st-flash write firmware/.pio/build/mnist_cnn/firmware.bin 0x08000000

# ネイティブテスト
docker compose run --rm dev pio test -e native_test_mlp
docker compose run --rm dev pio test -e native_test_cnn
```

### 推論テスト

```bash
cd training
uv run python ../scripts/test_inference.py --json --samples 20
```

## ⚠️ OS別の制限事項

| OS | USB書き込み | 対応方法 |
|----|-------------|---------|
| macOS | ❌ 不可 | ホスト側の`st-flash`を使用 |
| Linux | ✅ 可能 | `make dev-linux`を使用 |
| WSL2 | ✅ 可能 | usbipd-win設定後、`make dev-linux`を使用 |
| CI | ❌ 不可 | ビルド・テストのみ |

## 🧠 MNIST推論システム

STM32H753ZI上でMNISTの手書き数字認識を行うシステムです。

### アーキテクチャ

```
Python (PyTorch)     →     C Header     →     STM32
  学習・検証         重みエクスポート        推論実行
```

### 利用可能なモデル

| モデル | 構造 | パラメータ数 | 精度 | Flash | 備考 |
|--------|------|-------------|------|-------|------|
| **MLP** | 784 → 128 → 64 → 10 | 109,386 | ~98% | 427KB | STM32実装済み |
| **CNN** | Conv(8,16) → FC(32) → 10 | 14,410 | ~98.5% | 56KB | STM32実装済み |

### フルワークフロー（学習から推論まで）

#### MLP学習・デプロイ

```bash
# 1. 学習（trainコンテナ）
docker compose --profile ml run --rm -w /workspace/training train \
    uv run python -m src.train_mnist --epochs 20

# 2. 重みエクスポート
docker compose --profile ml run --rm -w /workspace/training train \
    uv run python -m src.export models/checkpoints/mnist_mlp.pt \
    -o ../firmware/lib/nn_inference/weights_mlp.h

# 3. ビルド・書き込み
docker compose run --rm dev pio run -e mnist_mlp
st-flash write firmware/.pio/build/mnist_mlp/firmware.bin 0x08000000

# 4. 推論テスト
cd training && uv run python ../scripts/test_inference.py --json
```

#### CNN学習・デプロイ

CNNはより少ないパラメータで高い精度を達成できます。

```bash
# 1. 学習
docker compose --profile ml run --rm -w /workspace/training train \
    uv run python -m src.train_mnist_cnn --epochs 20

# 2. 重みエクスポート
docker compose --profile ml run --rm -w /workspace/training train \
    uv run python -m src.export models/checkpoints/mnist_cnn.pt \
    -o ../firmware/lib/nn_inference/weights_cnn.h --model cnn

# 3. ビルド・書き込み
docker compose run --rm dev pio run -e mnist_cnn
st-flash write firmware/.pio/build/mnist_cnn/firmware.bin 0x08000000

# 4. 推論テスト
cd training && uv run python ../scripts/test_inference.py --json
```

### Docker Compose直接操作

Makeを使わずにDocker Composeで直接操作する場合：

#### コンテナビルド

```bash
# 開発環境 (dev)
docker compose build dev

# 学習環境 (train) - profileが必要
docker compose --profile ml build train
```

#### trainコンテナ（学習・検証・エクスポート）

```bash
# 対話モードで起動
docker compose --profile ml run --rm train bash

# コンテナ内で実行
uv run python -m src.train_mnist --epochs 20
uv run python -m src.validate
uv run python -m src.export models/checkpoints/mnist_mlp.pt -o ../firmware/lib/nn_inference/weights_mlp.h
```

ワンライナーで実行する場合：

```bash
# 学習
docker compose --profile ml run --rm -w /workspace/training train \
    uv run python -m src.train_mnist --epochs 20

# 検証
docker compose --profile ml run --rm -w /workspace/training train \
    uv run python -m src.validate

# 重みエクスポート
docker compose --profile ml run --rm -w /workspace/training train \
    uv run python -m src.export models/checkpoints/mnist_model.pt \
    -o ../firmware/lib/nn_inference/weights.h
```

#### devコンテナ（ビルド・テスト）

```bash
# 対話モードで起動
docker compose run --rm dev bash

# コンテナ内で実行
pio run -e mnist_mlp           # MLPビルド
pio run -e mnist_cnn           # CNNビルド
pio test -e native_test_mlp    # MLPネイティブテスト
pio test -e native_test_cnn    # CNNネイティブテスト
pio run -e mnist_mlp -t upload # 書き込み (Linux/WSL2のみ)
```

ワンライナーで実行する場合：

```bash
# ビルド
docker compose run --rm dev pio run -e mnist_mlp      # MLP
docker compose run --rm dev pio run -e mnist_cnn      # CNN

# テスト
docker compose run --rm dev pio test -e native_test_mlp  # MLP
docker compose run --rm dev pio test -e native_test_cnn  # CNN
```

#### docker compose exec（常駐コンテナで開発）

コンテナをバックグラウンドで起動し、対話シェルで作業する方式：

```bash
# 1. コンテナをバックグラウンドで起動
docker compose --profile ml up -d

# 2. trainコンテナに入る
docker compose exec train bash

# (trainコンテナ内)
uv run python -m src.train_mnist --epochs 20
uv run python -m src.validate
uv run python -m src.export models/checkpoints/mnist_mlp.pt -o ../firmware/lib/nn_inference/weights_mlp.h
exit

# 3. devコンテナに入る
docker compose exec dev bash

# (devコンテナ内)
pio run -e mnist_mlp           # MLPビルド
pio run -e mnist_cnn           # CNNビルド
pio test -e native_test_mlp    # MLPテスト
pio test -e native_test_cnn    # CNNテスト
exit

# 4. コンテナ停止
docker compose --profile ml down
```

**run vs exec の違い:**
| 方式 | 特徴 | 用途 |
|-----|------|------|
| `run --rm` | 毎回コンテナ作成・破棄 | CI/単発実行 |
| `exec` | 起動中コンテナで実行 | 開発作業（高速・状態維持） |

### コマンドオプション

#### 学習オプション

```bash
uv run python -m src.train_mnist \
    --epochs 20 \
    --batch-size 64 \
    --lr 0.001 \
    --device cpu \
    --dropout 0.2 \
    --weight-decay 1e-4
```

#### 検証オプション

```bash
uv run python -m src.validate models/checkpoints/mnist_model.pt --single
```

- `--single`: 単一サンプルの詳細な確率分布を表示

### ファイル構成

```
training/
├── src/
│   ├── train_mnist.py    # 学習スクリプト
│   ├── validate.py       # 検証スクリプト
│   ├── export.py         # 重みエクスポート
│   └── models/
│       ├── mlp.py        # MLPモデル定義
│       └── cnn.py        # CNNモデル定義
├── models/
│   └── checkpoints/
│       ├── mnist_mlp.pt    # MLP学習済みモデル
│       └── mnist_cnn.pt    # CNN学習済みモデル
└── pyproject.toml        # Python依存関係 (uv)

firmware/
├── app/src/
│   └── main_mnist.c      # STM32メインアプリ
├── lib/nn_inference/
│   ├── nn_inference.c/h      # 推論エンジン（共通）
│   ├── nn_inference_mlp.c    # MLP推論実装
│   ├── nn_inference_cnn.c    # CNN推論実装
│   ├── nn_layers.h           # レイヤー実装
│   ├── weights_mlp.h         # MLP重み
│   └── weights_cnn.h         # CNN重み
└── test/
    └── test_nn_inference/
        └── test_nn_layers.c  # Cネイティブテスト
```

### 精度について

- **学習時の精度**: テストデータ（10,000サンプル）で評価
- **Python検証**: 保存されたモデルをテストデータで再評価
- **Cネイティブテスト**: レイヤー単位の単体テスト（13テスト）

### STM32シリアル推論テスト

STM32に書き込んだモデルに対して、シリアル通信で推論テストを実行できます。

#### 前提条件

```bash
# training/ディレクトリでuv syncを実行済みであること
cd training && uv sync
```

#### テスト実行

```bash
cd training

# 基本テスト
uv run python ../scripts/test_inference.py

# サンプル数を指定
uv run python ../scripts/test_inference.py --samples 50

# JSON形式で出力
uv run python ../scripts/test_inference.py --json

# ポートを明示的に指定
uv run python ../scripts/test_inference.py -p /dev/tty.usbmodem103
```

#### オプション

| オプション | 短縮 | デフォルト | 説明 |
|-----------|------|-----------|------|
| --port | -p | /dev/tty.usbmodem* | シリアルポート |
| --samples | -n | 10 | テストサンプル数 |
| --log | -l | logs/inference_log_*.txt/json | ログファイル |
| --json | - | false | JSON形式で出力 |
| --no-bench | - | false | ベンチマークをスキップ |

#### JSON出力例

```json
{
  "timestamp": "20251226_144045",
  "device": {
    "model": "MNIST-MLP",
    "input": "784",
    "hidden1": "128",
    "hidden2": "64",
    "output": "10",
    "version": "1.0"
  },
  "summary": {
    "total": 10,
    "correct": 10,
    "accuracy": 1.0,
    "avg_time_us": 206000.0
  }
}
```

詳細なプロトコル仕様は `docs/MNIST_Serial_Protocol_Spec.md` を参照してください。

## 📚 ドキュメント

詳細な手順は `docs/` ディレクトリを参照してください。

## 📝 ライセンス

[Your License Here]
