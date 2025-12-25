#!/bin/bash
# =============================================================
# Git Submodule 初期化スクリプト（全て）
# Firmware + NN の両方をセットアップ
# =============================================================

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

echo "=== Initializing All Submodules ==="
echo ""

# Firmware submodules (Unity)
"$SCRIPT_DIR/init-firmware-submodules.sh"
echo ""

# NN submodules (TFLite-Micro, CMSIS-NN)
"$SCRIPT_DIR/init-nn-submodules.sh"

echo ""
echo "=== All Submodule initialization complete ==="
