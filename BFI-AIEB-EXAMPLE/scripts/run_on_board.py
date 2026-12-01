#!/usr/bin/env python3
"""Loads build/sf2/aieb_example.elf into eSRAM, runs it and checks its SUMMARY lines.

The program is loaded with the package script scripts/hw_run.py --gdb-log (console output read
from RAM, the console port may be in use). The FPGA is not programmed and the eNVM is not written.

Checks on the last SUMMARY block:
  HI-3593 #1..#3   sent > 0, RX1 ok = RX2 ok = sent (one word may still be in flight),
                   unexpected 0, send failures 0
  IP core CH1/CH2  sent > 0, RX ok = sent (one in flight), unexpected 0, send failures 0
  RS422_2/RS422_3  sent > 0, send failures 0; with --rs422-cable also received > 0
                   (CH2 <-> CH3 cross cable or a partner that answers)

Usage (project root): python scripts/run_on_board.py [--seconds 11] [--rs422-cable] [--no-load]
Exit code: 0 PASS, 1 FAIL, 2 setup error.
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ELF = ROOT / "build" / "sf2" / "aieb_example.elf"
LOG = ROOT / "reports" / "run_gdb.log"


def package_dir() -> Path:
    """AIEB_PACKAGE_DIR of the configured build, else ../AIEB_Development_Package."""
    cache = ROOT / "build" / "sf2" / "CMakeCache.txt"
    m = re.search(r"AIEB_PACKAGE_DIR:PATH=(.*)", cache.read_text()) if cache.exists() else None
    return Path(m.group(1).strip()) if m else ROOT.parent / "AIEB_Development_Package"


def summaries(text: str) -> dict[str, dict[str, int]]:
    """Last SUMMARY line per device/channel, e.g. "SUMMARY IP core CH1: sent 5, RX ok 5, ..."
    -> {"IP core CH1": {"sent": 5, "RX ok": 5, ...}}."""
    out = {}
    for name, rest in re.findall(r"^SUMMARY ([^:]+): (.*)$", text, re.M):
        counters = {}
        for item in rest.split(","):
            m = re.match(r"\s*([A-Za-z0-9 ]+?) (\d+)", item)
            if m:
                counters[m.group(1)] = int(m.group(2))
        out[name] = counters
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--seconds", type=float, default=11.0)
    ap.add_argument("--rs422-cable", action="store_true", help="also require received RS-422 lines")
    ap.add_argument("--no-load", action="store_true", help="check the existing reports/run_gdb.log only")
    args = ap.parse_args()

    if not args.no_load:
        if not ELF.exists():
            print(f"ERROR: {ELF} not found (cmake --preset sf2 && cmake --build --preset sf2)")
            return 2
        r = subprocess.run([sys.executable, str(package_dir() / "scripts" / "hw_run.py"), "--gdb-log", "--seconds",
                            str(args.seconds), "--elf", str(ELF), "--log", str(LOG)], cwd=ROOT)
        if r.returncode != 0:
            return 2
    text = LOG.read_text(encoding="utf-8", errors="replace")
    s = summaries(text)
    fails = []
    if len(re.findall(r"\): present, ", text)) != 4:
        fails.append("not all 4 ARINC 429 devices present")
    for name in ("HI-3593 #1", "HI-3593 #2", "HI-3593 #3", "IP core CH1", "IP core CH2", "RS422_2", "RS422_3"):
        c = s.get(name)
        if c is None:
            fails.append(f"{name}: no SUMMARY line")
            continue
        sent = c.get("sent", 0)
        if sent == 0 or c.get("send failures", 0) != 0:
            fails.append(f"{name}: sent {sent}, send failures {c.get('send failures')}")
        for key in ("RX1 ok", "RX2 ok", "RX ok"):
            if key in c and not sent - 1 <= c[key] <= sent:
                fails.append(f"{name}: {key} {c[key]} of {sent}")
        if c.get("unexpected", 0) != 0:
            fails.append(f"{name}: unexpected {c['unexpected']}")
        if args.rs422_cable and name.startswith("RS422") and c.get("received", 0) == 0:
            fails.append(f"{name}: no line received")
    for name, c in s.items():
        print(f"  {name}: " + ", ".join(f"{k} {v}" for k, v in c.items()))
    print("RESULT: " + ("PASS" if not fails else "FAIL\n  " + "\n  ".join(fails)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
