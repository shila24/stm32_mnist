#!/bin/bash
# =============================================================
# versions.yml から versions.env を自動生成
# Dockerfile / Compose で読み込んで使用
# =============================================================

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"
VERSIONS_YML="$PROJECT_ROOT/versions.yml"
VERSIONS_ENV="$PROJECT_ROOT/versions.env"

echo "=== Generating versions.env from versions.yml ==="

# yq がなければ grep/sed で代替（CI互換）
if command -v yq &> /dev/null; then
    echo "Using yq for YAML parsing..."
    PIO_VERSION=$(yq -r '.platformio.core' "$VERSIONS_YML")
    PIO_PLATFORM=$(yq -r '.platformio.platform_ststm32' "$VERSIONS_YML")
    BASE_IMAGE=$(yq -r '.docker.base_image' "$VERSIONS_YML")
    UNITY_TAG=$(yq -r '.unity_test.tag' "$VERSIONS_YML")
    RENODE_VERSION=$(yq -r '.renode.version' "$VERSIONS_YML")
    TF_VERSION=$(yq -r '.python.tensorflow' "$VERSIONS_YML")
    NUMPY_VERSION=$(yq -r '.python.numpy' "$VERSIONS_YML")
    TFLM_COMMIT=$(yq -r '.tflite_micro.commit' "$VERSIONS_YML")
    CMSIS_TAG=$(yq -r '.cmsis_nn.tag' "$VERSIONS_YML")
else
    echo "yq not found, using POSIX-compatible grep/sed..."
    # POSIX互換フォールバック
    PIO_VERSION=$(grep 'core:' "$VERSIONS_YML" | head -1 | \
                  sed -E 's/.*: *"?([0-9.]+)"?.*/\1/')
    PIO_PLATFORM=$(grep 'platform_ststm32:' "$VERSIONS_YML" | \
                   sed -E 's/.*: *"?([0-9.]+)"?.*/\1/')
    BASE_IMAGE=$(grep 'base_image:' "$VERSIONS_YML" | \
                 sed -E 's/.*: *"([^"]+)".*/\1/')
    UNITY_TAG=$(grep -A1 'unity_test:' "$VERSIONS_YML" | \
                grep 'tag:' | sed -E 's/.*: *"([^"]+)".*/\1/')
    RENODE_VERSION=$(grep -A2 'renode:' "$VERSIONS_YML" | \
                     grep 'version:' | sed -E 's/.*: *"?([^"]+)"?.*/\1/')
    TF_VERSION=$(grep 'tensorflow:' "$VERSIONS_YML" | \
                 sed -E 's/.*: *"?([0-9.]+)"?.*/\1/')
    NUMPY_VERSION=$(grep 'numpy:' "$VERSIONS_YML" | \
                    sed -E 's/.*: *"?([0-9.]+)"?.*/\1/')
    TFLM_COMMIT=$(grep 'commit:' "$VERSIONS_YML" | \
                  sed -E 's/.*: *"?([a-f0-9]+)"?.*/\1/')
    CMSIS_TAG=$(grep -A2 'cmsis_nn:' "$VERSIONS_YML" | \
                grep 'tag:' | sed -E 's/.*: *"([^"]+)".*/\1/')
fi

cat > "$VERSIONS_ENV" << EOF
# =============================================================
# Auto-generated from versions.yml - DO NOT EDIT DIRECTLY
# Regenerate with: ./scripts/export-versions.sh
# =============================================================

# Docker Base Image
BASE_IMAGE=${BASE_IMAGE}

# PlatformIO Versions
PIO_VERSION=${PIO_VERSION}
PIO_PLATFORM_VERSION=${PIO_PLATFORM}

# Test Framework
UNITY_TAG=${UNITY_TAG}

# Emulation
RENODE_VERSION=${RENODE_VERSION}

# Python ML Dependencies
TF_VERSION=${TF_VERSION}
NUMPY_VERSION=${NUMPY_VERSION}

# Submodule Versions
TFLM_COMMIT=${TFLM_COMMIT}
CMSIS_TAG=${CMSIS_TAG}
EOF

echo ""
echo "Generated: $VERSIONS_ENV"
echo "----------------------------------------"
cat "$VERSIONS_ENV"
echo "----------------------------------------"
echo "Done!"
