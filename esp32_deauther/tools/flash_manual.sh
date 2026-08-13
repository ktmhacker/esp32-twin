#!/usr/bin/env bash
#
# ESP32 Deauther - flash a board whose auto-reset circuit does not work.
#
# Normal flashing relies on the USB-serial adapter pulsing EN and IO0 to drop
# the chip into its ROM download mode. On some boards (worn connector, a
# missing/failed reset transistor pair, a marginal cable) that never happens
# and esptool gives up with:
#
#     A fatal error occurred: Failed to connect to ESP32: No serial data received.
#
# The way round it is to enter download mode by hand and tell esptool not to
# try resetting at all (--before no-reset).
#
# USE:
#   1. On the board:  hold BOOT (IO0)
#   2. still holding: tap EN (RST)
#   3. release BOOT
#      -> the chip is now sitting in the ROM bootloader, waiting
#   4. run this script within ~10 seconds
#
#   ./flash_manual.sh [/dev/ttyUSB0]
#
# Slow baud (115200) on purpose: this path is for boards that are already
# marginal, and speed is not the problem.

set -euo pipefail

PORT="${1:-/dev/ttyUSB0}"
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="$DIR/build"

ESPTOOL=$(find "$HOME/.arduino15/packages/esp32/tools/esptool_py" -maxdepth 2 -name esptool -type f 2>/dev/null | head -1)
[ -z "$ESPTOOL" ] && ESPTOOL=$(command -v esptool.py || true)
[ -z "$ESPTOOL" ] && { echo "esptool not found - run ./flash.sh once first"; exit 1; }

if [ ! -f "$BUILD/esp32_deauther.ino.bin" ]; then
    echo "==> no build found, compiling first"
    "$DIR/tools/flash.sh" --build-only >/dev/null 2>&1 || true
    ACLI="$DIR/tools/.bin/arduino-cli"
    [ -x "$ACLI" ] || ACLI=arduino-cli
    "$ACLI" compile --fqbn esp32:esp32:esp32 \
        --build-property "compiler.c.elf.extra_flags=-Wl,-zmuldefs" \
        --output-dir "$BUILD" "$DIR"
fi

echo "==> port    : $PORT"
echo "==> esptool : $(basename "$(dirname "$ESPTOOL")")"
echo
echo "The board must ALREADY be in download mode:"
echo "   hold BOOT  ->  tap EN  ->  release BOOT"
echo

"$ESPTOOL" --chip esp32 --port "$PORT" --baud 115200 \
    --before no-reset --after hard-reset \
    write-flash -z \
    0x1000  "$BUILD/esp32_deauther.ino.bootloader.bin" \
    0x8000  "$BUILD/esp32_deauther.ino.partitions.bin" \
    0xe000  "$HOME/.arduino15/packages/esp32/hardware/esp32/3.3.11/tools/partitions/boot_app0.bin" \
    0x10000 "$BUILD/esp32_deauther.ino.bin"

echo
echo "==> done. Tap EN to start the new firmware."
echo "    console:  python3 $DIR/tools/console.py"
