#!/usr/bin/env python3
"""Hardware check of the example applications (simple interface BFI_AIEB_HAL) on the AIEB board.

Each example is loaded into eSRAM with scripts/hw_run.py --gdb-log (the console port is not
needed), runs for a fixed time, and its console output (RAM log) is checked:

  AIEB-TC-0430  example_spi_a429:   label 310 sent by HI-3593 #1 comes back on receiver 1 with
                consecutive data and odd parity, receiver 2 receives the complement (SELFTEST).
  AIEB-TC-0431  example_pl_a429:    IP core loopback, TX1 label 201 / TX2 label 221 arrive on
                RX1 / RX2 with consecutive data and odd parity; status print present.
  AIEB-TC-0432  example_integrated: SPI -> PL gateway, sent / forwarded / arrived counters grow
                together (at most 2 words in flight).
  AIEB-TC-0433  example_rs422:      both RS-422 channels open at 115200 baud, program running.
  AIEB-TC-0434  all examples:       one start-up banner with the package version, all devices
                present, no STOPPED / ERROR line.

Wiring: none (internal loopback; the RS-422 data path itself is AIEB-TC-0413).
The FPGA is not programmed and the eNVM is not written.

Usage (package root): python tests/hardware/host/examples_check.py [--seconds 5] [--no-load]
  --no-load  check the existing logs in reports/hardware/examples/ only
Results: reports/hardware/examples.json. Exit code 0 = all PASS, 1 = FAIL, 2 = setup error.
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
ELF_DIR = ROOT / "build" / "target-sf2" / "examples"
LOG_DIR = ROOT / "reports" / "hardware" / "examples"
RESULTS = ROOT / "reports" / "hardware" / "examples.json"
EXAMPLES = ("spi_a429", "pl_a429", "integrated", "rs422")
WORD = re.compile(r"^(RX\d) W=([0-9A-F]{8}) L=([0-7]{3}) SDI=(\d) D=([0-9A-F]{5}) SSM=(\d) P=(ok|BAD)", re.M)


def words(text: str, tag: str) -> list[dict]:
    return [{"w": int(m[2], 16), "label": int(m[3], 8), "data": int(m[5], 16), "ok": m[7] == "ok"}
            for m in WORD.finditer(text) if m[1] == tag]


def consecutive(ws: list[dict]) -> int:
    """Number of breaks in the data counter sequence."""
    return sum(1 for a, b in zip(ws, ws[1:]) if b["data"] != ((a["data"] + 1) & 0x7FFFF))


def check_spi(text: str) -> tuple[bool, list[str]]:
    rx1 = [w for w in words(text, "RX1") if w["label"] == 0o310]
    rx2 = words(text, "RX2")
    pairs = list(zip(rx1, rx2))
    compl = sum(1 for a, b in pairs if b["w"] == (~a["w"] & 0xFFFFFFFF))
    bad = sum(1 for w in rx1 + rx2 if not w["ok"])
    ok = len(rx1) >= 5 and consecutive(rx1) == 0 and bad == 0 and compl == len(pairs) and len(pairs) >= 5
    return ok, [f"RX1 label 310 words {len(rx1)}, counter breaks {consecutive(rx1)}, parity errors {bad}",
                f"RX2 complement words {compl}/{len(pairs)}"]


def check_pl(text: str) -> tuple[bool, list[str]]:
    ok = True
    detail = []
    for tag, label in (("RX1", 0o201), ("RX2", 0o221)):
        ws = words(text, tag)
        own = [w for w in ws if w["label"] == label]
        bad = sum(1 for w in ws if not w["ok"])
        good = len(own) >= 10 and len(own) == len(ws) and consecutive(own) == 0 and bad == 0
        ok = ok and good
        detail.append(f"{tag}: {len(own)}/{len(ws)} words with label {label:03o}, counter breaks {consecutive(own)}, "
                      f"parity errors {bad}")
    status = all(s in text for s in ("TX PL1: sent", "TX PL2: sent", "RX PL1: received", "RX PL2: received"))
    detail.append(f"status print {'present' if status else 'MISSING'}")
    return ok and status, detail


def check_integrated(text: str) -> tuple[bool, list[str]]:
    gw = [tuple(int(x) for x in m) for m in re.findall(r"GW sent=(\d+) forwarded=(\d+) arrived=(\d+)", text)]
    if not gw:
        return False, ["no GW report line"]
    sent, fwd, arr = gw[-1]
    mono = all(b[i] >= a[i] for a, b in zip(gw, gw[1:]) for i in range(3))
    ok = sent >= 30 and fwd >= sent - 2 and arr >= sent - 2 and arr <= fwd <= sent and mono
    return ok, [f"{len(gw)} reports, last: sent {sent}, forwarded {fwd}, arrived {arr}, counters monotonic: {mono}"]


def check_rs422(text: str) -> tuple[bool, list[str]]:
    found = {ch: bool(re.search(rf"RS422_{ch}: open, 115200 baud", text)) for ch in (2, 3)}
    running = "Example rs422:" in text
    return all(found.values()) and running, [f"RS422_2 open {found[2]}, RS422_3 open {found[3]}, example running {running}"]


def check_common(logs: dict[str, str], version: str) -> tuple[bool, list[str]]:
    ok = True
    detail = []
    for ex, text in logs.items():
        banners = text.count("== AIEB board (AIEB HAL ")
        right = f"== AIEB board (AIEB HAL {version}) ==" in text
        present = len(re.findall(r"\): present, ", text))
        stopped = bool(re.search(r"^(STOPPED|ERROR)", text, re.M))
        good = banners == 1 and right and present == 4 and not stopped
        ok = ok and good
        detail.append(f"{ex}: banners {banners}, version {version} {'ok' if right else 'WRONG'}, "
                      f"devices present {present}/4, STOPPED/ERROR {stopped}")
    return ok, detail


def run_example(ex: str, seconds: float) -> int:
    elf = ELF_DIR / f"example_{ex}.elf"
    if not elf.exists():
        print(f"ERROR: {elf} not found (build the target first)")
        return 2
    cmd = [sys.executable, str(ROOT / "scripts" / "hw_run.py"), "--gdb-log", "--seconds", str(seconds),
           "--elf", str(elf), "--log", str(LOG_DIR / f"example_{ex}.log")]
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode == 2:
        print(r.stdout + r.stderr)
    return 2 if r.returncode == 2 else 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--seconds", type=float, default=5.0, help="run time of each example")
    ap.add_argument("--no-load", action="store_true", help="check the existing logs only")
    args = ap.parse_args()

    version = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    LOG_DIR.mkdir(parents=True, exist_ok=True)
    logs = {}
    for ex in EXAMPLES:
        if not args.no_load:
            print(f"Running example_{ex} for {args.seconds:g} s")
            if run_example(ex, args.seconds) == 2:
                return 2
        p = LOG_DIR / f"example_{ex}.log"
        if not p.exists():
            print(f"ERROR: {p} not found")
            return 2
        logs[ex] = p.read_text(encoding="utf-8", errors="replace")

    checks = {"AIEB-TC-0430": check_spi(logs["spi_a429"]), "AIEB-TC-0431": check_pl(logs["pl_a429"]),
              "AIEB-TC-0432": check_integrated(logs["integrated"]), "AIEB-TC-0433": check_rs422(logs["rs422"]),
              "AIEB-TC-0434": check_common(logs, version)}
    results = {tc: {"status": "PASS" if ok else "FAIL", "detail": d} for tc, (ok, d) in checks.items()}
    RESULTS.write_text(json.dumps({"date": time.strftime("%Y-%m-%d %H:%M:%S"), "version": version,
                                   "seconds": args.seconds, "results": results}, indent=1) + "\n", encoding="utf-8")
    for tc, r in results.items():
        print(f"{tc}: {r['status']}")
        for d in r["detail"]:
            print(f"    {d}")
    fails = [tc for tc, r in results.items() if r["status"] != "PASS"]
    print(f"Examples check: {'PASS' if not fails else 'FAIL ' + ', '.join(fails)} ({RESULTS.relative_to(ROOT).as_posix()})")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
