#!/bin/bash
# =============================================================
# NN Submodule 初期化スクリプト
# TFLite-Micro と CMSIS-NN のみをセットアップ
# =============================================================

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"
VERSIONS_YML="$PROJECT_ROOT/versions.yml"

echo "=== Initializing NN Submodules ==="
echo ""

cd "$PROJECT_ROOT"

# versions.yml から情報取得
if command -v yq &> /dev/null; then
    TFLM_REPO=$(yq -r '.tflite_micro.repo' "$VERSIONS_YML")
    TFLM_COMMIT=$(yq -r '.tflite_micro.commit' "$VERSIONS_YML")
    CMSIS_REPO=$(yq -r '.cmsis_nn.repo' "$VERSIONS_YML")
    CMSIS_TAG=$(yq -r '.cmsis_nn.tag' "$VERSIONS_YML")
else
    TFLM_REPO=$(grep -A1 'tflite_micro:' "$VERSIONS_YML" | grep 'repo:' | sed -E 's/.*repo: *"([^"]+)".*/\1/')
    TFLM_COMMIT=$(grep -A2 'tflite_micro:' "$VERSIONS_YML" | grep 'commit:' | sed -E 's/.*commit: *"?([a-f0-9]+)"?.*/\1/')
    CMSIS_REPO=$(grep -A2 'cmsis_nn:' "$VERSIONS_YML" | grep 'repo:' | sed -E 's/.*repo: *"([^"]+)".*/\1/')
    CMSIS_TAG=$(grep -A2 'cmsis_nn:' "$VERSIONS_YML" | grep 'tag:' | sed -E 's/.*tag: *"([^"]+)".*/\1/')
fi

echo "TFLite-Micro:"
echo "  Repo: $TFLM_REPO"
echo "  Commit: $TFLM_COMMIT"
echo ""
echo "CMSIS-NN:"
echo "  Repo: $CMSIS_REPO"
echo "  Tag: $CMSIS_TAG"
echo ""

# TFLite-Micro
TFLM_DIR="$PROJECT_ROOT/nn/tflite-micro"
if [ -d "$TFLM_DIR/.git" ]; then
    echo "TFLite-Micro already exists, checking out specified commit..."
    cd "$TFLM_DIR"
    git fetch origin
    git checkout "$TFLM_COMMIT"
else
    echo "Cloning TFLite-Micro..."
    mkdir -p "$PROJECT_ROOT/nn"
    git clone "$TFLM_REPO" "$TFLM_DIR"
    cd "$TFLM_DIR"
    git checkout "$TFLM_COMMIT"
fi
echo "TFLite-Micro: $(git rev-parse HEAD)"
echo ""

# CMSIS-NN
CMSIS_DIR="$PROJECT_ROOT/nn/CMSIS-NN"
if [ -d "$CMSIS_DIR/.git" ]; then
    echo "CMSIS-NN already exists, checking out specified tag..."
    cd "$CMSIS_DIR"
    git fetch origin --tags
    git checkout "$CMSIS_TAG"
else
    echo "Cloning CMSIS-NN..."
    mkdir -p "$PROJECT_ROOT/nn"
    git clone "$CMSIS_REPO" "$CMSIS_DIR"
    cd "$CMSIS_DIR"
    git checkout "$CMSIS_TAG"
fi
echo "CMSIS-NN: $(git describe --tags 2>/dev/null || git rev-parse HEAD)"
echo ""

echo "=== NN Submodule initialization complete ==="
