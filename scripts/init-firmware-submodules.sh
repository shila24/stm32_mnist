#!/bin/bash
# =============================================================
# Firmware Submodule 初期化スクリプト
# Unity Test Framework のみをセットアップ（NN依存なし）
# =============================================================

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"
VERSIONS_YML="$PROJECT_ROOT/versions.yml"

echo "=== Initializing Firmware Submodules ==="
echo ""

cd "$PROJECT_ROOT"

# Unity Test Framework
UNITY_DIR="$PROJECT_ROOT/firmware/lib/Unity"
if command -v yq &> /dev/null; then
    UNITY_REPO=$(yq -r '.unity_test.repo' "$VERSIONS_YML")
    UNITY_TAG=$(yq -r '.unity_test.tag' "$VERSIONS_YML")
else
    UNITY_REPO=$(grep -A2 'unity_test:' "$VERSIONS_YML" | grep 'repo:' | sed -E 's/.*repo: *"([^"]+)".*/\1/')
    UNITY_TAG=$(grep -A2 'unity_test:' "$VERSIONS_YML" | grep 'tag:' | sed -E 's/.*tag: *"([^"]+)".*/\1/')
fi

echo "Unity Test Framework:"
echo "  Repo: $UNITY_REPO"
echo "  Tag: $UNITY_TAG"
echo ""

if [ -d "$UNITY_DIR/.git" ]; then
    echo "Unity already exists, checking out specified tag..."
    cd "$UNITY_DIR"
    git fetch origin --tags
    git checkout "$UNITY_TAG"
else
    echo "Cloning Unity Test Framework..."
    mkdir -p "$PROJECT_ROOT/firmware/lib"
    git clone "$UNITY_REPO" "$UNITY_DIR"
    cd "$UNITY_DIR"
    git checkout "$UNITY_TAG"
fi
echo "Unity: $(git describe --tags 2>/dev/null || git rev-parse HEAD)"
echo ""

echo "=== Firmware Submodule initialization complete ==="
