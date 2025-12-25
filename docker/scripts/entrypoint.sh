#!/bin/bash
# =============================================================
# Docker Container Entrypoint
# STM32H753ZI Development Environment
# =============================================================

set -e

# カラー出力
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

echo -e "${BLUE}========================================${NC}"
echo -e "${BLUE} STM32H753ZI Development Environment${NC}"
echo -e "${BLUE}========================================${NC}"
echo ""

# PlatformIO ディレクトリの権限設定
if [ -n "$PLATFORMIO_CORE_DIR" ]; then
    mkdir -p "$PLATFORMIO_CORE_DIR"
fi

# USB デバイス確認（Linux/WSL2のみ）
if [ -d "/dev/bus/usb" ]; then
    echo -e "${GREEN}USB access:${NC} Available"
    if lsusb 2>/dev/null | grep -q "STMicroelectronics"; then
        echo -e "${GREEN}ST-Link:${NC} Detected"
    else
        echo -e "${YELLOW}ST-Link:${NC} Not detected (connect device or check udev rules)"
    fi
else
    echo -e "${YELLOW}USB access:${NC} Not available (macOS/CI mode)"
    echo -e "${YELLOW}Note:${NC} Use host-side st-flash for programming"
fi
echo ""

# ツールバージョン表示
echo -e "${BLUE}Installed Tools:${NC}"
echo -n "  PlatformIO: "
pio --version 2>/dev/null | head -1 || echo "not found"

echo -n "  ARM GCC: "
arm-none-eabi-gcc --version 2>/dev/null | head -1 | sed 's/arm-none-eabi-gcc //' || echo "not found"

echo -n "  OpenOCD: "
openocd --version 2>&1 | head -1 | sed 's/Open On-Chip Debugger //' || echo "not found"

echo -n "  GDB: "
gdb-multiarch --version 2>/dev/null | head -1 | sed 's/GNU gdb ([^)]*) //' || echo "not found"

echo ""
echo -e "${BLUE}Working Directory:${NC} $(pwd)"
echo -e "${BLUE}Available Commands:${NC}"
echo "  pio run -e debug     : Build debug firmware"
echo "  pio run -e release   : Build release firmware"
echo "  pio test             : Run unit tests"
echo "  pio run -t upload    : Flash to device (Linux/WSL2 only)"
echo ""
echo -e "${BLUE}========================================${NC}"
echo ""

# コマンド実行
exec "$@"
