#!/usr/bin/env python3
"""
ESP32 Deauther - serial console.

Exists because `arduino-cli monitor` drives DTR and RTS even when told not
to, and on the ESP32 those lines are wired to IO0 and EN. Asserting them at
open resets the chip into ROM download mode, where it chatters at a baud
derived from the crystal - which is the wall of garbage you get instead of
your firmware's output.

This opens the port with both lines held low BEFORE opening, so the board
is never reset and just talks normally.

  ./console.py                 /dev/ttyUSB0 at 115200
  ./console.py /dev/ttyUSB1
  ./console.py --reset         pulse EN first, to catch the boot banner

Type commands and press Enter. Ctrl-C to quit.
"""

import argparse
import selectors
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("pyserial missing:  pip install pyserial")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port", nargs="?", default="/dev/ttyUSB0")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--reset", action="store_true",
                    help="pulse EN on connect so you see the boot banner")
    args = ap.parse_args()

    s = serial.Serial()
    s.port = args.port
    s.baudrate = args.baud
    s.timeout = 0
    # Set BEFORE open: on most adapters opening asserts whatever is configured,
    # and asserting these is exactly what breaks the ESP32.
    s.dtr = False
    s.rts = False

    try:
        s.open()
    except Exception as e:
        sys.exit(f"cannot open {args.port}: {e}")

    if args.reset:
        # RTS drives EN. Pulse it low->high with DTR (IO0) high, so the chip
        # restarts into the application rather than the bootloader.
        s.rts = True
        time.sleep(0.15)
        s.rts = False
        time.sleep(0.05)

    s.reset_input_buffer()

    print(f"connected {args.port} @ {args.baud} (DTR/RTS held low)   Ctrl-C to quit")
    print("-" * 62)

    sel = selectors.DefaultSelector()
    sel.register(s.fileno(), selectors.EVENT_READ, "serial")
    sel.register(sys.stdin, selectors.EVENT_READ, "stdin")

    try:
        while True:
            for key, _ in sel.select(timeout=0.2):
                if key.data == "serial":
                    data = s.read(4096)
                    if data:
                        sys.stdout.write(data.decode("utf-8", "replace"))
                        sys.stdout.flush()
                else:
                    line = sys.stdin.readline()
                    if not line:
                        return
                    s.write(line.rstrip("\n").encode() + b"\r\n")
                    s.flush()
    except KeyboardInterrupt:
        print("\nbye")
    finally:
        s.close()


if __name__ == "__main__":
    main()
