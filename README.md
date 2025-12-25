# STM32H753ZI Docker開発環境

STM32H753ZIT6マイコン向けのDocker開発環境です。

## 🚀 クイックスタート

### 前提条件

- Docker Desktop (macOS/Windows) または Docker Engine (Linux)
- Git
- st-flash (macOSで書き込みを行う場合)

### セットアップ

```bash
# リポジトリをクローン
git clone --recursive https://github.com/your-org/stm32h753zi-project.git
cd stm32h753zi-project

# 初期化（最初に1回だけ実行）
make init
```

### 開発を始める

```bash
# macOS / CI環境
make dev

# Linux / WSL2（USB書き込み対応）
make dev-linux
```

### ビルドと書き込み

```bash
# ビルド
make build          # リリースビルド
make build-dbg      # デバッグビルド

# 書き込み
make flash          # Linux/WSL2
make flash-host     # macOS（ホスト側のst-flashを使用）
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

| コマンド | 説明 |
|---------|------|
| `make help` | ヘルプ表示 |
| `make init` | 初期セットアップ |
| `make dev` | 開発コンテナ起動（macOS/CI） |
| `make dev-linux` | 開発コンテナ起動（Linux/WSL2） |
| `make build` | リリースビルド |
| `make flash` | 書き込み（Linux/WSL2） |
| `make test` | ユニットテスト |
| `make sils` | SILS実行 |
| `make train` | NN学習 |
| `make convert` | TFLiteモデル変換 |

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

### クイックスタート (Makeを使用)

```bash
# 1. Docker環境構築
make docker-build        # devコンテナ
make docker-build-train  # trainコンテナ

# 2. MLP学習 → 検証 → ビルド → テスト
make train-mnist         # MLP学習 (20エポック)
make validate-python     # Python検証
make export-mnist        # 重みエクスポート
make build-mnist         # Cビルド
make validate-c          # Cネイティブテスト

# 3. STM32に書き込み（マイコン接続後）
make flash-mnist         # Linux/WSL2
make flash-mnist-host    # macOS
```

### CNN版

CNNはより少ないパラメータで高い精度を達成できます。

```bash
# CNN学習 → 検証 → ビルド → テスト
make train-mnist-cnn     # CNN学習 (20エポック)
make validate-python-cnn # Python検証
make export-mnist-cnn    # 重みエクスポート (weights_cnn.h)
make build-mnist-cnn     # Cビルド
make validate-c-cnn      # Cネイティブテスト

# STM32に書き込み
make flash-mnist-cnn     # Linux/WSL2
make flash-mnist-cnn-host # macOS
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
# ホストPCにpyserialをインストール
pip install pyserial torch torchvision
```

#### テスト実行

```bash
# STM32をUSB接続後
make test-mnist                    # 20サンプルでテスト

# または直接実行
python scripts/test_inference.py --port /dev/tty.usbmodem* --samples 50
```

#### オプション

| オプション | 短縮 | デフォルト | 説明 |
|-----------|------|-----------|------|
| --port | -p | /dev/tty.usbmodem* | シリアルポート |
| --samples | -n | 10 | テストサンプル数 |
| --log | -l | logs/inference_log_*.txt | ログファイル |
| --no-bench | - | false | ベンチマークをスキップ |

#### ログ出力例

```
[  1] Label=7, Pred=7, Conf=0.9823, Time=1245us [OK]
[  2] Label=2, Pred=2, Conf=0.9567, Time=1198us [OK]
...
Accuracy: 10/10 (100.0%)
Average inference time: 1215.3 us
```

詳細なプロトコル仕様は `docs/MNIST_Serial_Protocol_Spec.md` を参照してください。

## 📚 ドキュメント

詳細な手順は `docs/` ディレクトリを参照してください。

## 📝 ライセンス

[Your License Here]
