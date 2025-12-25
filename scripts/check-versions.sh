#!/bin/bash
# =============================================================
# バージョン整合性チェック（POSIX互換 - CI安全）
# =============================================================

set -e

echo "=== STM32H753ZI Version Check ==="
echo ""

# versions.env を読み込み
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
VERSIONS_ENV="$SCRIPT_DIR/../versions.env"

if [ ! -f "$VERSIONS_ENV" ]; then
    echo "ERROR: versions.env not found!"
    echo "Run: ./scripts/export-versions.sh first"
    exit 1
fi

source "$VERSIONS_ENV"

ERRORS=0

# PlatformIO バージョン確認
echo "Checking PlatformIO..."
if command -v pio &> /dev/null; then
    ACTUAL_PIO=$(pio --version 2>/dev/null | \
                 sed -E 's/[^0-9]*([0-9]+\.[0-9]+\.[0-9]+).*/\1/' | head -1)
    
    if [ "$ACTUAL_PIO" != "$PIO_VERSION" ]; then
        echo "  WARNING: PlatformIO version mismatch"
        echo "    Expected: $PIO_VERSION"
        echo "    Actual:   $ACTUAL_PIO"
        ERRORS=$((ERRORS + 1))
    else
        echo "  OK: PlatformIO $ACTUAL_PIO"
    fi
else
    echo "  INFO: PlatformIO not installed (will be in container)"
fi

# ARM GCC バージョン確認
echo ""
echo "Checking ARM GCC..."
if command -v arm-none-eabi-gcc &> /dev/null; then
    GCC_VERSION=$(arm-none-eabi-gcc --version 2>/dev/null | head -1)
    echo "  INFO: $GCC_VERSION"
else
    echo "  INFO: ARM GCC not installed (will be in container)"
fi

# Python バージョン確認
echo ""
echo "Checking Python..."
if command -v python3 &> /dev/null; then
    PYTHON_VERSION=$(python3 --version 2>/dev/null)
    echo "  INFO: $PYTHON_VERSION"
else
    echo "  INFO: Python not installed"
fi

# submodule コミット確認
echo ""
echo "Checking submodules..."
if [ -d "$SCRIPT_DIR/../nn/tflite-micro" ]; then
    TFLM_ACTUAL=$(cd "$SCRIPT_DIR/../nn/tflite-micro" && git rev-parse HEAD 2>/dev/null || echo "unknown")
    if [ "$TFLM_ACTUAL" != "$TFLM_COMMIT" ] && [ "$TFLM_ACTUAL" != "unknown" ]; then
        echo "  WARNING: TFLite-Micro commit mismatch"
        echo "    Expected: $TFLM_COMMIT"
        echo "    Actual:   $TFLM_ACTUAL"
        ERRORS=$((ERRORS + 1))
    else
        echo "  INFO: TFLite-Micro: ${TFLM_ACTUAL:0:12}..."
    fi
else
    echo "  INFO: TFLite-Micro submodule not initialized"
fi

if [ -d "$SCRIPT_DIR/../nn/CMSIS-NN" ]; then
    CMSIS_ACTUAL=$(cd "$SCRIPT_DIR/../nn/CMSIS-NN" && git describe --tags 2>/dev/null || echo "unknown")
    echo "  INFO: CMSIS-NN: $CMSIS_ACTUAL"
else
    echo "  INFO: CMSIS-NN submodule not initialized"
fi

echo ""
echo "========================================"
if [ $ERRORS -eq 0 ]; then
    echo "All version checks passed!"
    exit 0
else
    echo "WARNING: $ERRORS version mismatch(es) detected"
    echo "This may cause build inconsistencies"
    exit 1
fi
