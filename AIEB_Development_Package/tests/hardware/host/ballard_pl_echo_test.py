#!/usr/bin/env python3
"""Hardware functional test of the PL ARINC 429 path (IP core + HI-8596 / HI-8591) through the
AIEB HAL, with a Ballard USB 429 (BTIDriver) as line partner.

Wiring (Ballard UA14x0):  CH12 TX -> HI-8591 #1 (IP RX1)   CH13 TX -> HI-8591 #2 (IP RX2)
                          HI-8596 #1 (IP TX1) -> CH00 RX   HI-8596 #2 (IP TX2) -> CH01 RX   + GND
Firmware: examples/pl_a429 built with EXAMPLE_INTERNAL_LOOPBACK=0, EXAMPLE_ECHO=1
          (build/target-sf2/examples/example_pl_a429_echo.elf), loaded into eSRAM by this script.

Test cases (100 kbit/s):
  AIEB-TC-0420  IP TX -> line: TX1 beacon (label 201) on CH00, TX2 beacon (label 221) on CH01,
                consecutive counters, odd parity, no Ballard receive errors, no cross-talk.
  AIEB-TC-0421  line -> IP RX -> IP TX: words scheduled on CH12 / CH13 come back unchanged on
                CH00 / CH01 (echo by the firmware through the HAL), only on their own path.

Usage (package root): python tests/hardware/host/ballard_pl_echo_test.py [--no-load] [--seconds 3]
Results: reports/hardware/ballard_pl_echo.json. Exit code 0 = all PASS, 1 = FAIL, 2 = setup error.
"""
from __future__ import annotations

import argparse
import json
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools" / "ballard"))
sys.path.insert(0, str(ROOT / "scripts"))

import a429  # noqa: E402

ELF = ROOT / "build" / "target-sf2" / "examples" / "example_pl_a429_echo.elf"
RESULTS = ROOT / "reports" / "hardware" / "ballard_pl_echo.json"
BEACON = {0: 0o201, 1: 0o221}                       # Ballard RX channel -> firmware beacon label
PATHS = {                                           # Ballard TX channel -> (echo RX channel, words)
    12: (0, [a429.make(0o105, 1, 0x12345, 3), a429.make(0o240, 2, 0x0F0F0, 0), a429.make(0o377, 3, 0x7FFFF, 2)]),
    13: (1, [a429.make(0o106, 2, 0x54321, 3), a429.make(0o241, 1, 0x0A0A0, 0), a429.make(0o376, 0, 0x55555, 2)]),
}


def check_beacons(recs, ch: int, other: int) -> tuple[bool, list[str]]:
    words = [r for r in recs if r.channel == ch and a429.label(r.word) == BEACON[ch]]
    wrong = [r for r in recs if r.channel == other and a429.label(r.word) == BEACON[ch]]
    errs = [r for r in recs if r.channel == ch and r.error]
    counters = [a429.data(r.word) for r in words]
    gaps = sum(1 for a, b in zip(counters, counters[1:]) if b != ((a + 1) & 0x7FFFF))
    bad_par = sum(1 for r in words if not a429.parity_ok(r.word))
    detail = [f"CH{ch:02d}: {len(words)} beacon words (label {BEACON[ch]:03o}), counter gaps {gaps}, "
              f"parity errors {bad_par}, receive errors {len(errs)}, seen on CH{other:02d}: {len(wrong)}"]
    ok = len(words) >= 10 and gaps == 0 and bad_par == 0 and not errs and not wrong
    return ok, detail


def check_echo(recs, tx: int) -> tuple[bool, list[str]]:
    rx, words = PATHS[tx]
    other = 1 - rx
    ok = True
    detail = []
    for w in words:
        n = sum(1 for r in recs if r.channel == rx and r.word == w)
        cross = sum(1 for r in recs if r.channel == other and r.word == w)
        detail.append(f"CH{tx} -> CH{rx:02d}: {a429.describe(w)} echoed {n}x, on CH{other:02d} {cross}x")
        ok &= n >= 5 and cross == 0
    return ok, detail


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--no-load", action="store_true")
    ap.add_argument("--seconds", type=float, default=3.0)
    ap.add_argument("--card", type=int, default=0)
    args = ap.parse_args()
    try:
        from ballard import Ballard
    except ImportError as e:
        print(f"NOT RUN: Ballard BTIDriver Python API not installed ({e})")
        return 2
    if not args.no_load:
        import hw_run
        if not ELF.exists():
            print(f"ERROR: {ELF} not found (build the target first)")
            return 2
        print(f"Loading {ELF.name}")
        hw_run.load_elf(ELF)
        time.sleep(1.0)                              # HAL init + receiver synchronisation
    results = {}
    with Ballard(args.card) as b:
        for ch in (0, 1):
            b.config_rx(ch, high_speed=True)
        for tx, (_, words) in PATHS.items():
            b.config_tx(tx, high_speed=True)
            b.schedule(tx, words, interval_ms=20)
        b.start()
        recs = b.capture(args.seconds)
        b.stop()
    for tc, fn in (("AIEB-TC-0420", lambda: [check_beacons(recs, 0, 1), check_beacons(recs, 1, 0)]),
                   ("AIEB-TC-0421", lambda: [check_echo(recs, 12), check_echo(recs, 13)])):
        parts = fn()
        status = "PASS" if all(p[0] for p in parts) else "FAIL"
        detail = [d for p in parts for d in p[1]]
        results[tc] = {"status": status, "detail": detail}
        print(f"{tc}: {status}")
        for d in detail:
            print("    " + d)
    RESULTS.parent.mkdir(parents=True, exist_ok=True)
    RESULTS.write_text(json.dumps({"date": time.strftime("%Y-%m-%d %H:%M:%S"), "records": len(recs),
                                   "elf": ELF.name, "results": results}, indent=2) + "\n", encoding="utf-8")
    print(f"Results: {RESULTS.relative_to(ROOT).as_posix()}")
    return 0 if all(r["status"] == "PASS" for r in results.values()) else 1


if __name__ == "__main__":
    sys.exit(main())
