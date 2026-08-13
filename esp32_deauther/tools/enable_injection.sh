#!/usr/bin/env bash
#
# ESP32 Deauther (Education Build) - one-time Arduino IDE setup
#
# Adds one linker flag to the ESP32 platform so the firmware will link.
#
# Why: raw80211.cpp defines its own ieee80211_raw_frame_sanity_check() to
# replace the one in the SDK's libnet80211.a, which rejects deauth frames.
# Two definitions of one symbol makes the linker stop with
#
#     multiple definition of `ieee80211_raw_frame_sanity_check'
#
# -Wl,-zmuldefs tells it to take the first definition instead of erroring.
# Our object files are linked before the SDK archives, so ours is the one
# that wins - verify with the nm command printed at the end.
#
# PlatformIO users do not need this; platformio.ini already sets the flag.
#
# Usage:  ./enable_injection.sh          apply
#         ./enable_injection.sh --undo   remove

set -euo pipefail

case "$(uname -s)" in
    Darwin) BASE="$HOME/Library/Arduino15" ;;
    Linux)  BASE="${ARDUINO_DIRECTORIES_DATA:-$HOME/.arduino15}" ;;
    *)      echo "Unknown OS. On Windows use enable_injection.bat"; exit 1 ;;
esac

PLATFORM_ROOT="$BASE/packages/esp32/hardware/esp32"

if [ ! -d "$PLATFORM_ROOT" ]; then
    echo "ESP32 board support not found at:"
    echo "  $PLATFORM_ROOT"
    echo
    echo "Install it first: Arduino IDE -> Boards Manager -> 'esp32 by Espressif'"
    exit 1
fi

FLAG_LINE='compiler.c.elf.extra_flags=-Wl,-zmuldefs'
applied=0

for dir in "$PLATFORM_ROOT"/*/; do
    [ -f "$dir/platform.txt" ] || continue
    target="$dir/platform.local.txt"
    version=$(basename "$dir")

    if [ "${1:-}" = "--undo" ]; then
        if [ -f "$target" ]; then
            rm "$target"
            echo "removed  $version/platform.local.txt"
            applied=1
        fi
        continue
    fi

    if [ -f "$target" ] && grep -q -- '-zmuldefs' "$target"; then
        echo "already set  $version"
        applied=1
        continue
    fi

    echo "# Added by esp32_deauther/tools/enable_injection.sh"  > "$target"
    echo "# Allows raw80211.cpp to override the SDK's frame sanity check." >> "$target"
    echo "$FLAG_LINE" >> "$target"
    echo "patched  $version"
    applied=1
done

if [ "$applied" -eq 0 ]; then
    echo "No ESP32 platform versions found under $PLATFORM_ROOT"
    exit 1
fi

echo
if [ "${1:-}" = "--undo" ]; then
    echo "Done. The sketch will no longer link until you re-apply this."
else
    echo "Done. Restart the Arduino IDE, then compile the sketch."
    echo
    echo "To confirm the override actually won the link, after a build run:"
    echo "  xtensa-esp32-elf-nm <build>/esp32_deauther.ino.elf | grep sanity_check"
    echo "and disassemble it - ours is 7 bytes and returns 0."
fi
