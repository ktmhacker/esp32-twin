#!/usr/bin/env bash
#
# ESP32 Deauther (Education Build) - one-command build + flash (Linux/macOS)
#
# Does everything a fresh machine needs:
#   1. installs arduino-cli locally if it is not on PATH
#   2. installs the ESP32 core and the two Adafruit libraries
#   3. applies the -Wl,-zmuldefs linker flag (see enable_injection.sh)
#   4. compiles and uploads
#
# Usage:
#   ./flash.sh                  auto-detect the board's serial port
#   ./flash.sh /dev/ttyUSB0     use a specific port
#   ./flash.sh --build-only     compile without flashing
#   ./flash.sh --monitor        flash, then open the serial console
#
# First run downloads ~2.5 GB of toolchain and takes a while. Later runs
# are fast. Everything lands in the standard Arduino location, so the
# Arduino IDE picks it all up too.

set -euo pipefail

SKETCH_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLS_DIR="$SKETCH_DIR/tools"
FQBN="esp32:esp32:esp32"
CORE_VERSION="esp32:esp32@2.0.14"
BOARD_URL="https://espressif.github.io/arduino-esp32/package_esp32_index.json"

PORT=""
BUILD_ONLY=0
MONITOR=0

for arg in "$@"; do
    case "$arg" in
        --build-only) BUILD_ONLY=1 ;;
        --monitor)    MONITOR=1 ;;
        -*)           echo "unknown option: $arg"; exit 1 ;;
        *)            PORT="$arg" ;;
    esac
done

# ---------- 1. arduino-cli ----------
if command -v arduino-cli >/dev/null 2>&1; then
    ACLI=arduino-cli
elif [ -x "$TOOLS_DIR/.bin/arduino-cli" ]; then
    ACLI="$TOOLS_DIR/.bin/arduino-cli"
else
    echo "==> arduino-cli not found, installing it into tools/.bin"
    mkdir -p "$TOOLS_DIR/.bin"
    case "$(uname -s)-$(uname -m)" in
        Linux-x86_64)   PKG=Linux_64bit ;;
        Linux-aarch64)  PKG=Linux_ARM64 ;;
        Darwin-x86_64)  PKG=macOS_64bit ;;
        Darwin-arm64)   PKG=macOS_ARM64 ;;
        *) echo "unsupported platform: $(uname -s)-$(uname -m)"; exit 1 ;;
    esac
    curl -fsSL "https://downloads.arduino.cc/arduino-cli/arduino-cli_latest_${PKG}.tar.gz" \
        | tar xz -C "$TOOLS_DIR/.bin" arduino-cli
    ACLI="$TOOLS_DIR/.bin/arduino-cli"
fi

echo "==> using $($ACLI version)"

# ---------- 2. core + libraries ----------
# Both Arduino core 2.x and 3.x are supported, so an existing install is
# used as-is rather than forced to a particular version. The version is
# printed because it decides which SDK APIs the sketch compiles against.
CORE_LINE=$($ACLI core list 2>/dev/null | grep "^esp32:esp32" || true)

if [ -z "$CORE_LINE" ]; then
    echo "==> installing the ESP32 core (large download, be patient)"
    $ACLI core update-index --additional-urls "$BOARD_URL"
    $ACLI core install "$CORE_VERSION" --additional-urls "$BOARD_URL"
    CORE_LINE=$($ACLI core list 2>/dev/null | grep "^esp32:esp32" || true)
fi

echo "==> ESP32 core: $(echo "$CORE_LINE" | awk '{print $2}')"

for lib in "Adafruit SSD1306" "Adafruit GFX Library"; do
    if ! $ACLI lib list 2>/dev/null | grep -qi "^${lib}"; then
        echo "==> installing library: $lib"
        $ACLI lib install "$lib"
    fi
done

# ---------- 3. linker flag ----------
echo "==> applying the injection linker flag"
"$TOOLS_DIR/enable_injection.sh" >/dev/null

# ---------- 4. build ----------
echo "==> compiling"
$ACLI compile --fqbn "$FQBN" "$SKETCH_DIR"

if [ "$BUILD_ONLY" -eq 1 ]; then
    echo "==> build only, not flashing"
    exit 0
fi

# ---------- 5. flash ----------
if [ -z "$PORT" ]; then
    PORT=$($ACLI board list 2>/dev/null | awk '/tty|cu\./ {print $1; exit}')
fi

if [ -z "$PORT" ]; then
    echo
    echo "No board detected. Plug the ESP32 in over USB and try again."
    echo
    echo "If it is plugged in and still not showing up:"
    echo "  - you may be missing the USB-serial driver (CP2102 or CH340)"
    echo "  - on Linux your user may not be in the 'dialout' group:"
    echo "        sudo usermod -aG dialout \$USER     # then log out and back in"
    echo "  - check with: ls /dev/ttyUSB* /dev/ttyACM*"
    exit 1
fi

echo "==> flashing $PORT"
if ! $ACLI upload -p "$PORT" --fqbn "$FQBN" "$SKETCH_DIR"; then
    echo
    echo "Upload failed. Most common cause: the board is not in download mode."
    echo "Hold the BOOT button, tap EN/RST, release BOOT, then run this again."
    exit 1
fi

echo "==> done"

if [ "$MONITOR" -eq 1 ]; then
    echo "==> opening serial console (Ctrl-C to exit)"
    $ACLI monitor -p "$PORT" --config baudrate=115200
else
    echo "    serial console:  $ACLI monitor -p $PORT --config baudrate=115200"
fi
