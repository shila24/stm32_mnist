# =============================================================
# STM32H753ZI Makefile
# =============================================================

.PHONY: help init init-all init-env init-firmware init-nn \
        docker-build docker-build-train \
        dev dev-up dev-attach dev-down dev-restart dev-logs status \
        dev-linux build build-dbg build-cpp build-cpp-dbg build-nn \
        flash flash-host test sils train convert clean rebuild \
        train-mnist export-mnist build-mnist flash-mnist test-mnist \
        validate-python validate-c

# Docker Compose コマンド
COMPOSE := docker compose
COMPOSE_LINUX := $(COMPOSE) -f docker-compose.yml -f docker-compose.linux.yml

# デフォルトターゲット
.DEFAULT_GOAL := help

# ヘルプ表示
help:
	@echo ""
	@echo "=== STM32H753ZI Development Commands ==="
	@echo ""
	@echo "初期セットアップ:"
	@echo "  make init              - Firmwareセットアップ（推奨）"
	@echo "  make init-all          - フルセットアップ（NN含む）"
	@echo "  make init-env          - 環境変数ファイルのみ作成"
	@echo "  make init-firmware     - Firmwareサブモジュールのみ"
	@echo "  make init-nn           - NNサブモジュールのみ"
	@echo ""
	@echo "Dockerイメージビルド:"
	@echo "  make docker-build      - devコンテナをビルド"
	@echo "  make docker-build-train - trainコンテナをビルド（NN用）"
	@echo ""
	@echo "開発環境:"
	@echo "  make dev           - 開発コンテナ起動"
	@echo "  make dev-linux     - 開発コンテナ起動（Linux/WSL2 + USB）"
	@echo "  make dev-up        - バックグラウンド起動"
	@echo "  make dev-attach    - 起動中のコンテナに接続"
	@echo "  make dev-down      - コンテナを停止"
	@echo "  make status        - コンテナの状態確認"
	@echo ""
	@echo "ビルド:"
	@echo "  make build         - リリースビルド（C）"
	@echo "  make build-dbg     - デバッグビルド（C）"
	@echo "  make build-cpp     - リリースビルド（C++）"
	@echo "  make build-cpp-dbg - デバッグビルド（C++）"
	@echo "  make build-nn      - NNビルド（TFLite Micro）"
	@echo ""
	@echo "書き込み:"
	@echo "  make flash         - 書き込み（Linux/WSL2）"
	@echo "  make flash-host    - 書き込み（macOS）"
	@echo ""
	@echo "テスト:"
	@echo "  make test          - ユニットテスト"
	@echo "  make sils          - SILS実行"
	@echo "  make validate-python - Python検証（trainコンテナ）"
	@echo "  make validate-c      - Cネイティブテスト（devコンテナ）"
	@echo ""
	@echo "NN（機械学習）:"
	@echo "  make train         - NNモデル学習"
	@echo "  make convert       - TFLiteモデルをC変換"
	@echo ""
	@echo "MNIST推論:"
	@echo "  make train-mnist   - MNIST学習（trainコンテナ）"
	@echo "  make export-mnist  - 重みエクスポート（trainコンテナ）"
	@echo "  make build-mnist   - MNISTビルド（devコンテナ）"
	@echo "  make flash-mnist   - MNIST書き込み（macOS）"
	@echo "  make test-mnist    - 推論テスト・ログ記録"
	@echo ""
	@echo "メンテナンス:
	@echo "  make clean         - ビルド成果物削除"
	@echo "  make rebuild       - コンテナ再ビルド"
	@echo ""

# ===========================================
# 初期化
# ===========================================
# Firmwareセットアップ（推奨）
init: init-env init-firmware docker-build
	@echo ""
	@echo "=== Initialization Complete ==="
	@echo "Next: make dev"

# フルセットアップ（NN含む）
init-all: init-env init-firmware init-nn docker-build docker-build-train
	@echo ""
	@echo "=== Full Initialization Complete ==="

# 環境変数ファイル作成
init-env:
	@echo "=== Setting up environment files ==="
	@chmod +x scripts/*.sh
	./scripts/export-versions.sh
	@if [ ! -f .env ]; then cp .env.example .env 2>/dev/null || true; fi

# Firmwareサブモジュール（Unity）
init-firmware:
	@echo "=== Initializing Firmware submodules ==="
	@chmod +x scripts/*.sh
	./scripts/init-firmware-submodules.sh

# NNサブモジュール（TFLite, CMSIS-NN）
init-nn:
	@echo "=== Initializing NN submodules ==="
	@chmod +x scripts/*.sh
	./scripts/init-nn-submodules.sh

# ===========================================
# Dockerイメージビルド
# ===========================================
docker-build: init-env
	@echo "=== Building dev container ==="
	$(COMPOSE) build dev

docker-build-train: init-env
	@echo "=== Building train container ==="
	$(COMPOSE) --profile ml build train

# ===========================================
# 開発環境
# ===========================================
dev:
	$(COMPOSE) run --rm dev bash

dev-linux:
	$(COMPOSE_LINUX) run --rm dev bash

dev-up:
	$(COMPOSE) up -d dev
	@echo "Started. Connect: make dev-attach"

dev-attach:
	$(COMPOSE) exec dev bash

dev-down:
	$(COMPOSE) down

dev-restart:
	$(COMPOSE) restart dev

dev-logs:
	$(COMPOSE) logs -f dev

status:
	$(COMPOSE) ps

# ===========================================
# ビルド
# ===========================================
build:
	$(COMPOSE) run --rm dev pio run -e release

build-dbg:
	$(COMPOSE) run --rm dev pio run -e debug

build-cpp:
	$(COMPOSE) run --rm dev pio run -e release-cpp

build-cpp-dbg:
	$(COMPOSE) run --rm dev pio run -e debug-cpp

build-nn:
	$(COMPOSE) run --rm dev pio run -e nn

# ===========================================
# 書き込み
# ===========================================
flash:
	$(COMPOSE_LINUX) run --rm dev pio run -e release -t upload

flash-host:
	@if [ ! -f firmware/.pio/build/release/firmware.bin ]; then \
		echo "Error: firmware.bin not found. Run 'make build' first."; \
		exit 1; \
	fi
	st-flash write firmware/.pio/build/release/firmware.bin 0x08000000

flash-debug:
	$(COMPOSE_LINUX) run --rm dev pio run -e debug -t upload

# ===========================================
# テスト
# ===========================================
test:
	$(COMPOSE) run --rm dev pio test -e native_test

sils:
	$(COMPOSE) run --rm dev bash -c \
	    "cd /workspace/sils && mkdir -p build && cd build && \
	     cmake .. && make && ctest --output-on-failure"

# ===========================================
# NN（機械学習）
# ===========================================
train:
	$(COMPOSE) --profile ml run --rm train

convert:
	$(COMPOSE) --profile ml run --rm train python converter/tflite_to_c.py

# ===========================================
# MNIST推論
# ===========================================
train-mnist:
	@echo "=== Training MNIST model ==="
	$(COMPOSE) --profile ml run --rm -w /workspace/training train \
		uv run python -m src.train_mnist --epochs 20

export-mnist:
	@echo "=== Exporting MNIST weights ==="
	$(COMPOSE) --profile ml run --rm -w /workspace/training train \
		uv run python -m src.export models/checkpoints/mnist_model.pt \
		-o ../firmware/lib/nn_inference/weights.h

build-mnist:
	@echo "=== Building MNIST firmware ==="
	$(COMPOSE) run --rm dev pio run -e mnist

flash-mnist:
	@if [ ! -f firmware/.pio/build/mnist/firmware.bin ]; then \
		echo "Error: firmware.bin not found. Run 'make build-mnist' first."; \
		exit 1; \
	fi
	st-flash write firmware/.pio/build/mnist/firmware.bin 0x08000000

test-mnist:
	@echo "=== Running MNIST inference test ==="
	python scripts/test_inference.py --samples 20

validate-python:
	@echo "=== Validating MNIST model (Python) ==="
	$(COMPOSE) --profile ml run --rm -w /workspace/training train \
		uv run python -m src.validate

validate-c:
	@echo "=== Running C native tests ==="
	$(COMPOSE) run --rm dev pio test -e native_test

# ===========================================
# メンテナンス
# ===========================================
clean:
	$(COMPOSE) run --rm dev pio run -t clean || true
	rm -rf firmware/.pio sils/build

rebuild: init-env
	$(COMPOSE) build --no-cache dev

clean-all: clean
	$(COMPOSE) down -v
	docker volume rm stm32-pio-cache 2>/dev/null || true
