#!/usr/bin/env python3
"""FPGA (Libero SoC) operations of the package, without the Libero GUI (batch Tcl).

  python fpga/scripts/fpga.py create     create the project from scratch (fpga/work/sf2_aieb)
  python fpga/scripts/fpga.py build      synthesis, place and route, timing, bitstream, pin report,
                                         firmware export, pin check -> CANDIDATE bitstream
  python fpga/scripts/fpga.py all        create + build
  python fpga/scripts/fpga.py info       read the design information from the board (read only)
  python fpga/scripts/fpga.py program --bitstream <dir> --yes
                                         write a bitstream to the board (explicit confirmation)

Build outputs: build/fpga/<date>-<signature>/ and fpga/bitstream/candidates/<signature>/
(bitstream, reports, metadata.json). A candidate never replaces fpga/bitstream/baseline: it is
marked "not hardware verified" until a hardware regression run on the board passed.

Requirements: Libero SoC 2025.2 (LIBERO_INSTALL_DIR or C:/Microchip/Libero_SoC_*), license in
LM_LICENSE_FILE (also read from the user environment on Windows), Microchip IP cores in the vault
(first run: `fpga.py cores`).
Exit code: 0 = success, 1 = failure, 2 = tool not available.
"""
from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
sys.path.insert(0, str(ROOT / "fpga" / "sim"))
import aieb_tools as T  # noqa: E402
from run_sim import license_env  # noqa: E402

TCL = ROOT / "fpga" / "project"
WORK = ROOT / "fpga" / "work"
PRJ = WORK / "sf2_aieb" / "sf2_aieb.prjx"
OUT = ROOT / "build" / "fpga"
CAND = ROOT / "fpga" / "bitstream" / "candidates"


def libero(tcl: str, args: list[str], name: str, timeout_min: int) -> list[str]:
    exe = T.libero()
    if not exe:
        print("NOT RUN: Libero SoC not found (set LIBERO_INSTALL_DIR)")
        raise SystemExit(2)
    env = license_env()
    if not env.get("LM_LICENSE_FILE"):
        print("NOT RUN: LM_LICENSE_FILE not set")
        raise SystemExit(2)
    logdir = OUT / "_log"
    logdir.mkdir(parents=True, exist_ok=True)
    log = logdir / f"{name}.log"
    log.unlink(missing_ok=True)
    cmd = [exe, f"SCRIPT:{(TCL / tcl).as_posix()}"]
    if args:
        cmd.append(f"SCRIPT_ARGS:{' '.join(args)}")
    cmd.append(f"LOGFILE:{log.as_posix()}")
    print(f"Libero: {tcl} {' '.join(args)} (log {log.relative_to(ROOT).as_posix()})")
    t0 = time.time()
    subprocess.run(cmd, env=env, cwd=ROOT, capture_output=True, timeout=timeout_min * 60)
    lines = log.read_text(errors="replace").splitlines() if log.exists() else []
    for ln in lines:
        if ln.startswith(("=== STEP", "ERROR", "SCRIPT_DONE")) or "Checksum" in ln or "USERCODE" in ln:
            print("  " + ln)
    print(f"  duration {time.time() - t0:.0f} s")
    if not any(ln.startswith("SCRIPT_DONE") for ln in lines):
        print(f"FAIL: Libero script {tcl} did not complete")
        raise SystemExit(1)
    return lines


def build() -> int:
    if not PRJ.exists():
        print("No project: run 'fpga.py create' first")
        return 1
    sig = f"{int(time.time()):08X}"
    out = OUT / f"{dt.datetime.now():%Y%m%d-%H%M%S}-{sig}"
    libero("build.tcl", [out.as_posix(), sig], "build", 120)
    rpt = next((out / "reports").glob("*_pinrpt_name.rpt"), None)
    if rpt is None:
        print("FAIL: pin report missing")
        return 1
    r = subprocess.run([sys.executable, str(ROOT / "fpga" / "scripts" / "check_pins.py"), "--csv",
                        str(ROOT / "fpga" / "constraints" / "aieb_sf2_pins.csv"), "--report", str(rpt)],
                       capture_output=True, text=True)
    print("  " + (r.stdout.strip().splitlines() or [""])[-1])
    if r.returncode != 0:
        print("FAIL: pin check (do not use this bitstream)")
        return 1
    stp = next((out / "bitstream").glob("*.stp"))
    meta = {
        "bitstream_version": sig, "signature_usercode": sig, "file": stp.name,
        "sha256": hashlib.sha256(stp.read_bytes()).hexdigest(),
        "target_device": "SmartFusion2 M2S090TS, 484 FBGA, -1, 1.2 V, COM",
        "libero": "Libero SoC 2025.2", "source_revision": "AIEB_Development_Package (fpga/ sources, see RELEASE_MANIFEST.json)",
        "build_configuration": "fpga/project/create_project.tcl + build.tcl (batch)",
        "generation_date": dt.datetime.now().isoformat(timespec="seconds"),
        "hardware_compatibility": "M2S090TS-EVAL-KIT + AIEB (pin map fpga/constraints/aieb_sf2_pins.csv)",
        "verification_status": "CANDIDATE - not hardware verified (baseline 6B0EDA7A remains the validated bitstream)",
        "pin_check": "PASS",
    }
    (out / "metadata.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    dst = CAND / sig
    if dst.exists():
        shutil.rmtree(dst)
    shutil.copytree(out, dst, ignore=shutil.ignore_patterns("firmware"))
    print(f"Candidate bitstream: {dst.relative_to(ROOT).as_posix()} (signature {sig})")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["cores", "create", "build", "all", "info", "program"])
    ap.add_argument("--bitstream", type=Path, help="program: folder with metadata.json and bitstream/*.stp")
    ap.add_argument("--yes", action="store_true", help="program: confirm overwriting the FPGA of the board")
    args = ap.parse_args()
    if args.command == "cores":
        libero("download_cores.tcl", [], "cores", 30)
    elif args.command in ("create", "all"):
        libero("create_project.tcl", [], "create", 60)
    if args.command in ("build", "all"):
        return build()
    if args.command == "info":
        libero("program.tcl", ["DEVICE_INFO"], "info", 10)
    if args.command == "program":
        if not args.yes or not args.bitstream:
            print("Refused: programming overwrites the FPGA design of the board. Pass --bitstream <dir> --yes.")
            return 1
        print("Programming uses the project's last exported bitstream (fpga/project/program.tcl).")
        libero("program.tcl", ["PROGRAM"], "program", 30)
    return 0


if __name__ == "__main__":
    sys.exit(main())
