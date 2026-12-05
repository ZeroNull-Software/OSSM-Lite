#!/usr/bin/env bash
#
# stage-release.sh
#
# Performs a production build of the firmware (PlatformIO, 'production' env)
# and refreshes the binary files used by the web flasher in docs/.
#
# The files copied into docs/ are the ones referenced by docs/manifest.json:
#   - firmware.bin    (offset 0x10000)
#   - partitions.bin  (offset 0x8000)
#   - bootloader.bin  (offset 0x1000)
#   - boot_app0.bin   (offset 0xE000, refreshed only if produced by the build)
#
# Usage:
#   ./scripts/stage-release.sh
#
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SOFTWARE_DIR="$REPO_ROOT/Software"
DOCS_DIR="$REPO_ROOT/docs"
BUILD_DIR="$SOFTWARE_DIR/.pio/build/production"

# Locate the PlatformIO CLI
if command -v pio >/dev/null 2>&1; then
    PIO="pio"
elif command -v platformio >/dev/null 2>&1; then
    PIO="platformio"
elif [ -x "$HOME/.platformio/penv/Scripts/pio.exe" ]; then
    PIO="$HOME/.platformio/penv/Scripts/pio.exe"
elif [ -x "$HOME/.platformio/penv/bin/pio" ]; then
    PIO="$HOME/.platformio/penv/bin/pio"
else
    echo "Error: PlatformIO CLI ('pio') not found on PATH." >&2
    echo "Install it with: pip install --upgrade platformio" >&2
    exit 1
fi

echo "==> Building production firmware (this may take a few minutes)..."
cd "$SOFTWARE_DIR"
"$PIO" run -e production

echo "==> Refreshing firmware files in docs/..."

copy_bin() {
    local name="$1"
    local src="$BUILD_DIR/$name"
    if [ ! -f "$src" ]; then
        echo "Error: expected build artifact not found: $src" >&2
        exit 1
    fi
    cp -f "$src" "$DOCS_DIR/$name"
    echo "    docs/$name ($(wc -c < "$src" | tr -d ' ') bytes)"
}

copy_bin "firmware.bin"
copy_bin "partitions.bin"
copy_bin "bootloader.bin"

# boot_app0.bin is a static bootloader selection binary shipped with the
# espressif32 platform; refresh it if the build produced a copy.
if [ -f "$BUILD_DIR/boot_app0.bin" ]; then
    cp -f "$BUILD_DIR/boot_app0.bin" "$DOCS_DIR/boot_app0.bin"
    echo "    docs/boot_app0.bin ($(wc -c < "$BUILD_DIR/boot_app0.bin" | tr -d ' ') bytes)"
fi

echo "==> Done. Staged release binaries in docs/:"
ls -l "$DOCS_DIR"/*.bin
