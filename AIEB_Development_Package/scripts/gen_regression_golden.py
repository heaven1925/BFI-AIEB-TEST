#!/usr/bin/env python3
"""Record the regression golden traces from the hardware-validated baseline sources.

Steps:
  1. copy the baseline driver sources (firmware/lib of the baseline project) into
     build/regression_baseline and verify them against docs/baseline/BASELINE_MANIFEST.json;
  2. instrument the two register accessors of the baseline a429ip.c (rd/wr) so that register
     accesses reach the IP core model (no other change);
  3. build tests/regression/regression_scenarios.c + tools/golden_main.c with
     AIEB_REGRESSION_BASELINE against these sources and the device models;
  4. run it: writes tests/regression/golden/<scenario>.trace.

The golden traces are committed; the regression test (CTest aieb_regression_tests) compares the
package code with them. Re-run this script only to re-baseline deliberately.

Usage (package root):  python scripts/gen_regression_golden.py --baseline ../BFI-AIEB-SF2-TEST
Exit code: 0 = generated, 1 = error.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT / "build" / "regression_baseline"
GOLDEN = ROOT / "tests" / "regression" / "golden"
MANIFEST = ROOT / "docs" / "baseline" / "BASELINE_MANIFEST.json"
LIB_FILES = [
    "a429/a429_word.c", "a429/a429_word.h", "a429ip/a429ip.c", "a429ip/a429ip.h",
    "a429ip/a429ip_rxq.c", "a429ip/a429ip_rxq.h", "hi3593/hi3593.c", "hi3593/hi3593.h",
    "hi3593/hi3593_regs.h", "hi3593/hi3593_rxq.c", "hi3593/hi3593_rxq.h", "ringbuf/ringbuf.c",
    "ringbuf/ringbuf.h", "io/io_spi.c", "io/io_spi.h", "io/io_serial.c", "io/io_serial.h",
    "io/io_pin.h", "io/io_status.h", "io/io_time.h", "a429link/a429_tx.c", "a429link/a429_tx.h",
]
RD_OLD = "static inline uint32_t rd(const a429ip_t *d, uint32_t r) { return d->regs[r]; }"
WR_OLD = "static inline void wr(const a429ip_t *d, uint32_t r, uint32_t v) { d->regs[r] = v; }"
HOOKS = ("uint32_t aieb_test_reg_read32(const volatile uint32_t *addr);\n"
         "void aieb_test_reg_write32(volatile uint32_t *addr, uint32_t value);\n"
         "static inline uint32_t rd(const a429ip_t *d, uint32_t r) { return aieb_test_reg_read32(&d->regs[r]); }\n"
         "static inline void wr(const a429ip_t *d, uint32_t r, uint32_t v) { aieb_test_reg_write32(&d->regs[r], v); }")


def sha256(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def find_gcc(explicit: str | None) -> str:
    for cand in (explicit, os.environ.get("AIEB_HOST_CC"), shutil.which("gcc")):
        if cand and (shutil.which(cand) or Path(cand).exists()):
            return cand
    raise SystemExit("ERROR: host gcc not found (pass --cc or set AIEB_HOST_CC)")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--baseline", required=True, type=Path, help="baseline project root")
    ap.add_argument("--cc", help="host C compiler (default: gcc on PATH or AIEB_HOST_CC)")
    args = ap.parse_args()
    cc = find_gcc(args.cc)

    expected = {f["path"]: f["sha256"] for f in json.loads(MANIFEST.read_text(encoding="utf-8"))["files"]}
    lib_src = args.baseline.resolve() / "firmware" / "lib"
    if WORK.exists():
        shutil.rmtree(WORK)
    for rel in LIB_FILES:
        src = lib_src / rel
        key = f"firmware/lib/{rel}"
        if not src.exists() or expected.get(key) != sha256(src):
            print(f"ERROR: baseline file missing or not identical to the manifest: {key}")
            return 1
        dst = WORK / "lib" / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
    ip = WORK / "lib" / "a429ip" / "a429ip.c"
    text = ip.read_text(encoding="utf-8")
    if text.count(RD_OLD) != 1 or text.count(WR_OLD) != 1:
        print("ERROR: baseline a429ip.c accessors not found; instrumentation aborted")
        return 1
    ip.write_text(text.replace(RD_OLD + "\n" + WR_OLD, HOOKS), encoding="utf-8")
    if HOOKS not in ip.read_text(encoding="utf-8"):
        print("ERROR: accessor lines are not adjacent in the baseline a429ip.c")
        return 1

    srcs = [WORK / "lib" / r for r in LIB_FILES if r.endswith(".c")]
    srcs += [ROOT / "tests" / "mocks" / n for n in ("fake_a429ip.c", "fake_hi3593.c", "mock_pin.c")]
    srcs += [ROOT / "tests" / "stubs" / "stub_time.c",
             ROOT / "tests" / "regression" / "regression_scenarios.c",
             ROOT / "tests" / "regression" / "tools" / "golden_main.c"]
    exe = WORK / ("golden_generator.exe" if os.name == "nt" else "golden_generator")
    cmd = [cc, "-std=c11", "-O0", "-g", "-DAIEB_REGRESSION_BASELINE",
           f"-I{WORK / 'lib'}", f"-I{ROOT / 'tests' / 'mocks'}", f"-I{ROOT / 'tests' / 'stubs'}",
           f"-I{ROOT / 'tests' / 'regression'}", f"-I{ROOT / 'config' / 'generated'}",
           *map(str, srcs), "-o", str(exe)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stdout + r.stderr)
        print("ERROR: golden generator build failed")
        return 1
    GOLDEN.mkdir(parents=True, exist_ok=True)
    r = subprocess.run([str(exe), str(GOLDEN)], capture_output=True, text=True)
    print(r.stdout.strip())
    if r.returncode != 0:
        print(r.stderr)
        return 1
    (GOLDEN / "GOLDEN_SOURCE.json").write_text(json.dumps({
        "baseline_files": {f"firmware/lib/{r}": expected[f"firmware/lib/{r}"] for r in LIB_FILES},
        "instrumentation": "a429ip.c rd()/wr() routed to aieb_test_reg_read32/write32 (no other change)",
        "traces": {p.name: sha256(p) for p in sorted(GOLDEN.glob("*.trace"))},
    }, indent=2) + "\n", encoding="utf-8")
    print(f"Golden traces written to {GOLDEN.relative_to(ROOT).as_posix()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
