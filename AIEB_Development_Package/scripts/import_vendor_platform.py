#!/usr/bin/env python3
"""Import the Microchip SmartFusion2 platform firmware into third_party/microchip/platform.

The platform files (CMSIS device files, startup code, linker scripts, HAL, MSS GPIO / MMUART and
CoreUARTapb drivers, Libero-generated sys_config) are copyright Microsemi/Microchip with
redistribution terms that are not stated in the files. They are therefore NOT part of the
package: this script copies them from a local source the developer is entitled to use, and
records their SHA-256 values. third_party/microchip/ is excluded from version control and from
the release archive.

Sources (one of):
  --from-baseline DIR   validated baseline project (DIR/firmware/platform); hashes are verified
                        against docs/baseline/BASELINE_MANIFEST.json
  --from-export DIR     "Export Firmware" output of the Libero project (fpga/scripts/fpga.py
                        firmware), i.e. DIR contains CMSIS/, hal/, drivers/, drivers_config/

Exit code: 0 = imported (and verified when a manifest applies), 1 = error.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / "third_party" / "microchip" / "platform"
MANIFEST = ROOT / "docs" / "baseline" / "BASELINE_MANIFEST.json"
REQUIRED = [
    "CMSIS/m2sxxx.h", "CMSIS/system_m2sxxx.c", "CMSIS/system_m2sxxx.h",
    "CMSIS/startup_gcc/startup_m2sxxx.S", "CMSIS/startup_gcc/newlib_stubs.c",
    "CMSIS/startup_gcc/debug-in-microsemi-smartfusion2-esram.ld",
    "CMSIS/startup_gcc/debug-in-microsemi-smartfusion2-envm.ld",
    "hal/hal.h", "hal/CortexM3/GNU/hal.S", "hal/CortexM3/GNU/hw_reg_access.S",
    "drivers/mss_gpio/mss_gpio.c", "drivers/mss_uart/mss_uart.c",
    "drivers/CoreUARTapb/core_uart_apb.c", "drivers_config/sys_config/sys_config.c",
]


def sha256(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--from-baseline", type=Path)
    g.add_argument("--from-export", type=Path)
    args = ap.parse_args()

    src = (args.from_baseline / "firmware" / "platform") if args.from_baseline else args.from_export
    src = src.resolve()
    missing = [r for r in REQUIRED if not (src / r).is_file()]
    if missing:
        print(f"ERROR: {src} is not a SmartFusion2 platform folder; missing: {missing}")
        return 1

    expected = {}
    if args.from_baseline and MANIFEST.exists():
        for f in json.loads(MANIFEST.read_text(encoding="utf-8"))["files"]:
            if f["path"].startswith("firmware/platform/"):
                expected[f["path"][len("firmware/platform/"):]] = f["sha256"]

    if DEST.exists():
        shutil.rmtree(DEST)
    records = {}
    bad = 0
    for p in sorted(src.rglob("*")):
        if not p.is_file():
            continue
        rel = p.relative_to(src).as_posix()
        h = sha256(p)
        if expected and expected.get(rel) != h:
            print(f"HASH MISMATCH: {rel}")
            bad += 1
        out = DEST / rel
        out.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(p, out)
        records[rel] = h
    (DEST.parent / "IMPORTED_FILES.json").write_text(
        json.dumps({"source": str(src), "verified_against_baseline": bool(expected) and bad == 0,
                    "files": records}, indent=2) + "\n", encoding="utf-8")
    print(f"Imported {len(records)} files into {DEST.relative_to(ROOT).as_posix()}"
          + (f", baseline hashes: {'OK' if bad == 0 else f'{bad} mismatch(es)'}" if expected else ""))
    return 0 if bad == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
