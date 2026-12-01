#!/usr/bin/env python3
"""Run the ARINC 429 IP core testbenches with QuestaSim/ModelSim (vlib, vcom -2008, vsim -c).

Testbenches (fpga/rtl/a429_ipcore/a429_ipcore/tb) and their test case identifiers:
  AIEB-TC-0500 tb_a429_tx    transmitter: bit order, timing, gap, parity, speed, disable, reset
  AIEB-TC-0501 tb_a429_rx    receiver: rate tolerance, frame errors, glitch filter, sync, low speed
  AIEB-TC-0502 tb_a429_txrx  transmitter -> receiver, random words at both speeds
  AIEB-TC-0503 tb_a429_apb   register interface: ID/CFG, FIFOs, parity, label filter, IRQ, loopback

Simulator location: $AIEB_QUESTA_BIN, or the QuestaSim_Pro / ModelSim_Pro of a Libero installation
(LIBERO_INSTALL_DIR or C:/Microchip/Libero_SoC_*). License: LM_LICENSE_FILE (on Windows also read
from the user / machine environment). Results: reports/fpga_sim/<tb>.log and results.json.
Exit code: 0 = all PASS, 1 = failure, 2 = simulator not available.
"""
from __future__ import annotations

import glob
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
IP = ROOT / "fpga" / "rtl" / "a429_ipcore" / "a429_ipcore"
OUT = ROOT / "reports" / "fpga_sim"
WORK = ROOT / "build" / "fpga_sim"
HDL = ["a429_pkg", "a429_fifo", "a429_tx", "a429_rx", "a429_apb"]
TBS = [("AIEB-TC-0500", "tb_a429_tx"), ("AIEB-TC-0501", "tb_a429_rx"),
       ("AIEB-TC-0502", "tb_a429_txrx"), ("AIEB-TC-0503", "tb_a429_apb")]


def simulator_bin() -> Path | None:
    env = os.environ.get("AIEB_QUESTA_BIN")
    cands = [Path(env)] if env else []
    roots = [os.environ.get("LIBERO_INSTALL_DIR", "")] + sorted(glob.glob(r"C:\Microchip\Libero_SoC_*\Libero_SoC"), reverse=True)
    for r in filter(None, roots):
        cands += [Path(r) / "QuestaSim_Pro" / "win64", Path(r) / "ModelSim_Pro" / "win64acoem"]
    if shutil.which("vsim"):
        cands.append(Path(shutil.which("vsim")).parent)
    for c in cands:
        if (c / ("vsim.exe" if os.name == "nt" else "vsim")).exists():
            return c
    return None


def license_env() -> dict:
    env = dict(os.environ)
    if not env.get("LM_LICENSE_FILE") and os.name == "nt":
        import winreg
        for hive, key in ((winreg.HKEY_CURRENT_USER, r"Environment"),
                          (winreg.HKEY_LOCAL_MACHINE, r"SYSTEM\CurrentControlSet\Control\Session Manager\Environment")):
            try:
                with winreg.OpenKey(hive, key) as k:
                    v, _ = winreg.QueryValueEx(k, "LM_LICENSE_FILE")
                    env["LM_LICENSE_FILE"] = ";".join(p for p in str(v).split(";") if p and "%" not in p)
                    break
            except OSError:
                continue
    return env


def run(cmd: list[str], env: dict, log: Path | None = None, timeout: int = 900) -> tuple[int, str]:
    r = subprocess.run(cmd, cwd=WORK, env=env, capture_output=True, text=True, timeout=timeout,
                       encoding="utf-8", errors="replace")
    text = r.stdout + r.stderr
    if log:
        log.write_text(text, encoding="utf-8")
    return r.returncode, text


def main() -> int:
    sim = simulator_bin()
    if sim is None:
        print("NOT RUN: QuestaSim/ModelSim not found (set AIEB_QUESTA_BIN)")
        return 2
    env = license_env()
    if not env.get("LM_LICENSE_FILE"):
        print("NOT RUN: LM_LICENSE_FILE is not set (simulator license)")
        return 2
    x = ".exe" if os.name == "nt" else ""
    vlib, vcom, vsim = (str(sim / f"{t}{x}") for t in ("vlib", "vcom", "vsim"))
    if WORK.exists():
        shutil.rmtree(WORK)
    WORK.mkdir(parents=True)
    OUT.mkdir(parents=True, exist_ok=True)
    rc, text = run([vlib, "work"], env)
    files = [str(IP / "hdl" / f"{h}.vhd") for h in HDL] + [str(IP / "tb" / f"{tb}.vhd") for _, tb in TBS]
    rc, text = run([vcom, "-2008", "-quiet", *files], env, OUT / "compile.log")
    if rc != 0:
        print(text[-2000:])
        print("FAIL: compilation")
        return 1
    results = {}
    for tc, tb in TBS:
        t0 = time.time()
        rc, text = run([vsim, "-c", "-quiet", tb, "-do", "run -all; quit -f"], env, OUT / f"{tb}.log")
        passed = re.search(rf"==== {tb}: ALL TESTS PASSED ====", text) is not None
        failed = re.search(r"\*\* (Error|Fatal)", text) is not None and not passed
        status = "PASS" if passed and not failed else "FAIL"
        oks = len(re.findall(r"ok  :", text))
        fails = len(re.findall(r"FAIL: ", text))
        results[tc] = {"testbench": tb, "status": status, "checks_ok": oks, "checks_failed": fails,
                       "seconds": round(time.time() - t0, 1), "log": f"reports/fpga_sim/{tb}.log"}
        print(f"{tc} {tb}: {status} ({oks} checks ok, {fails} failed)")
    (OUT / "results.json").write_text(json.dumps({"simulator": str(sim.name), "date": time.strftime("%Y-%m-%d %H:%M:%S"),
                                                  "results": results}, indent=2) + "\n", encoding="utf-8")
    return 0 if all(r["status"] == "PASS" for r in results.values()) else 1


if __name__ == "__main__":
    sys.exit(main())
