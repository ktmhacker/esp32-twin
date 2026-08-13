#!/usr/bin/env python3
"""
ESP32 Deauther (Education Build) - end-to-end self test

Proves each subsystem actually works rather than merely reporting that it
started. Where possible the proof is independent: the laptop's own WiFi is
used to confirm that frames the ESP32 claims to be sending are really on
the air.

  usage:
      ./selftest.py                     everything that touches nobody else
      ./selftest.py --deauth-ap 0       also run a real deauth at AP #0
      ./selftest.py --port /dev/ttyUSB0

The deauth test is opt-in on purpose. Beacon, probe and the evil twin can
all be proven using invented network names that belong to no one. A deauth
has to be aimed at a real access point, so you have to name the target
yourself - and it must be one you own or are authorised to test.
"""

import argparse
import re
import subprocess
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("pyserial missing:  pip install pyserial")

TEST_SSIDS = ["ESP32TESTA", "ESP32TESTB", "ESP32TESTC"]
TWIN_SSID  = "ESP32TWINTEST"

results = []


def record(name, ok, detail=""):
    results.append((name, ok, detail))
    mark = "PASS" if ok else "FAIL"
    print(f"\n    [{mark}] {name}" + (f"  -- {detail}" if detail else ""), flush=True)


class Board:
    def __init__(self, port, reset=True):
        s = serial.Serial()
        s.port = port
        s.baudrate = 115200
        s.timeout = 0.3
        s.dtr = False
        s.rts = False
        s.open()
        self.s = s
        if reset:
            # Pulse EN low with IO0 high -> reboot into run mode.
            s.setDTR(False)
            s.setRTS(True); time.sleep(0.15)
            s.setRTS(False)
        time.sleep(0.4)
        s.reset_input_buffer()

    def send(self, cmd, wait=2.0, echo=True):
        self.s.write((cmd + "\r\n").encode())
        self.s.flush()
        return self.read(wait, echo)

    def read(self, wait, echo=True):
        end = time.time() + wait
        buf = b""
        while time.time() < end:
            d = self.s.read(4096)
            if d:
                buf += d
                if echo:
                    sys.stdout.write(d.decode("utf-8", "replace"))
                    sys.stdout.flush()
        return buf.decode("utf-8", "replace")

    def close(self):
        self.s.close()


def wifi_scan():
    """SSIDs the laptop can currently see. Independent of anything the
    ESP32 claims about itself."""
    try:
        subprocess.run(["nmcli", "dev", "wifi", "rescan"],
                       capture_output=True, timeout=25)
    except Exception:
        pass
    time.sleep(4)
    try:
        out = subprocess.run(["nmcli", "-t", "-f", "SSID,CHAN,SIGNAL",
                              "dev", "wifi", "list"],
                             capture_output=True, text=True, timeout=25).stdout
    except Exception as e:
        print(f"    (laptop wifi scan failed: {e})")
        return []
    return [ln.split(":")[0] for ln in out.splitlines() if ln.strip()]


def pps(status_text, label):
    """Pull a frames/second figure out of the 'attacks' status line."""
    m = re.search(label + r"\s+(ON|off)\s+(\d+)/s", status_text)
    if not m:
        return None, None
    return m.group(1) == "ON", int(m.group(2))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="/dev/ttyUSB0")
    ap.add_argument("--deauth-ap", type=int, default=None,
                    help="AP index to deauth. Only use one you own.")
    args = ap.parse_args()

    print("=" * 62)
    print("  ESP32 Deauther self test")
    print("=" * 62)

    b = Board(args.port)

    # ---------- 1. boot ----------
    print("\n--- 1. boot ---")
    boot = b.read(6)

    m = re.search(r"last reset:\s*(.+)", boot)
    reason = m.group(1).strip() if m else "not reported"
    healthy = not any(k in reason for k in ("WATCHDOG", "BROWNOUT", "PANIC"))
    record("board boots cleanly", "ready. type 'help'" in boot or "> " in boot,
           f"last reset: {reason}")
    if not healthy:
        record("previous run was stable", False, f"last reset: {reason}")

    b.send("", 0.5, echo=False)

    # ---------- 2. injection ----------
    print("\n--- 2. injection self-test (is the deauth TX path open?) ---")
    st = b.send("status", 3)
    record("raw injection available", "injection available" in st,
           "driver accepts forged deauth frames" if "injection available" in st
           else "driver is rejecting deauth frames - see README")

    # ---------- 3. scan ----------
    print("\n--- 3. AP scan ---")
    b.send("scan aps", 9)
    aps = b.send("aps", 4)
    n_aps = len(re.findall(r"^\s+\d+\s", aps, re.M))
    record("AP scan finds networks", n_aps > 0, f"{n_aps} access points")

    # ---------- 4. beacon ----------
    print("\n--- 4. beacon flood (invented names, targets nobody) ---")
    b.send("ssid clear", 1)
    for name in TEST_SSIDS:
        b.send(f"ssid add {name}", 1)
    b.send("beacon", 3)
    st = b.send("status", 3)
    active, rate = pps(st, "beacon")
    record("beacon transmitting", bool(active) and (rate or 0) > 0,
           f"{rate} frames/s")

    print("\n    confirming over the air with the laptop's own WiFi...")
    seen = wifi_scan()
    found = [n for n in TEST_SSIDS if n in seen]
    record("fake networks visible to another device", len(found) > 0,
           f"saw {found}" if found else "laptop saw none of the test SSIDs")
    b.send("beacon stop", 2)

    # ---------- 5. probe ----------
    print("\n--- 5. probe flood ---")
    b.send("probe", 3)
    st = b.send("status", 3)
    active, rate = pps(st, "probe")
    record("probe transmitting", bool(active) and (rate or 0) > 0,
           f"{rate} frames/s")
    b.send("probe stop", 2)

    # ---------- 6. evil twin ----------
    print("\n--- 6. evil twin (invented SSID, clones nobody) ---")
    b.send(f'twin manual "{TWIN_SSID}" 1', 4)
    st = b.send("status", 3)
    running = "evil twin RUNNING" in st
    record("evil twin AP starts", running)

    print("\n    confirming the rogue AP is on the air...")
    seen = wifi_scan()
    record("rogue AP visible to another device", TWIN_SSID in seen,
           "found it" if TWIN_SSID in seen else "laptop could not see it")
    b.send("twin stop", 4)

    # ---------- 7. deauth ----------
    print("\n--- 7. deauth ---")
    if args.deauth_ap is None:
        print("    SKIPPED - needs a target you own. Re-run with --deauth-ap N")
        print("    (the injection test in step 2 already proves the TX path)")
    else:
        b.send(f"select ap {args.deauth_ap}", 2)
        b.send("deauth", 3)
        st = b.send("status", 3)
        active, rate = pps(st, "deauth")
        record("deauth transmitting", bool(active) and (rate or 0) > 0,
               f"{rate} frames/s at AP #{args.deauth_ap}")
        b.send("deauth stop", 2)

    # ---------- 8. survival ----------
    print("\n--- 8. did anything reboot the board? ---")
    st = b.send("status", 3)
    m = re.search(r"uptime\s+(\d+)s", st)
    uptime = int(m.group(1)) if m else -1
    record("board survived every test", uptime > 40,
           f"uptime {uptime}s (a reboot would have reset this to near 0)")

    b.close()

    # ---------- summary ----------
    print("\n" + "=" * 62)
    print("  SUMMARY")
    print("=" * 62)
    width = max(len(n) for n, _, _ in results)
    for name, ok, detail in results:
        print(f"  {'PASS' if ok else 'FAIL'}  {name.ljust(width)}  {detail}")
    failed = [n for n, ok, _ in results if not ok]
    print("=" * 62)
    if failed:
        print(f"  {len(failed)} check(s) failed: {', '.join(failed)}")
        return 1
    print("  everything passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
