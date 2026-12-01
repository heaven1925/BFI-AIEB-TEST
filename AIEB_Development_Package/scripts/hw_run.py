#!/usr/bin/env python3
"""Load an ELF into the SmartFusion2 eSRAM through FlashPro5 (OpenOCD + GDB), run it and capture
the console (MMUART_1, FlashPro5 channel D) until a pattern or a timeout.

eNVM is never written: after a reset the board runs its eNVM application again.

Usage (package root):
  python scripts/hw_run.py --elf build/target-sf2/tests/hardware/aieb_hw_test.elf \
      --log reports/hardware/aieb_hw_test.log --results reports/hardware/aieb_hw_test.json
  python scripts/hw_run.py --elf build/target-sf2/examples/example_pl_a429.elf --seconds 5

Requirements: SoftConsole (OpenOCD, arm-none-eabi-gdb; SC_INSTALL_DIR or the default
location), pyserial. Only one program may use the FlashPro5 at a time (close debug sessions).
Exit code: 0 = run completed (and, with --results, no FAIL), 1 = test failures, 2 = setup error.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SC = Path(os.environ.get("SC_INSTALL_DIR", r"C:\Microchip\SoftConsole-v2021.1"))
EXE = ".exe" if os.name == "nt" else ""
OPENOCD = SC / "openocd" / "bin" / f"openocd{EXE}"
GDB = SC / "arm-none-eabi-gcc" / "bin" / f"arm-none-eabi-gdb{EXE}"
GDB_SCRIPT = ROOT / "scripts" / "gdb" / "run-esram.gdb"


def console_port() -> str:
    from serial.tools import list_ports
    for p in list_ports.comports():
        if p.vid == 0x1514 and p.pid == 0x2008 and (p.serial_number or "").endswith("D"):
            return p.device
    raise SystemExit("ERROR: FlashPro5 console port (channel D) not found; pass --port")


def start_openocd(logdir: Path) -> subprocess.Popen:
    err = logdir / "openocd.log"
    proc = subprocess.Popen([str(OPENOCD), "-c", "set DEVICE M2S090", "-f", "board/microsemi-cortex-m3.cfg"],
                            stdout=subprocess.DEVNULL, stderr=err.open("w"))
    deadline = time.time() + 30
    while time.time() < deadline:
        if proc.poll() is not None:
            break
        if err.exists() and re.search(r"Listening on port \d+ for gdb", err.read_text(errors="replace")):
            return proc
        time.sleep(0.2)
    if proc.poll() is None:
        proc.kill()
    print(err.read_text(errors="replace")[-1500:])
    raise SystemExit("ERROR: OpenOCD could not connect (board powered? FlashPro5 used by another program?)")


def load(elf: Path, logdir: Path) -> None:
    r = subprocess.run([str(GDB), "-batch", "-nx", "-x", str(GDB_SCRIPT), elf.as_posix()],
                       capture_output=True, text=True, timeout=300)
    (logdir / "gdb.log").write_text(r.stdout + r.stderr)
    if "loaded:" not in r.stdout:
        print(r.stdout[-1500:] + r.stderr[-1500:])
        raise SystemExit("ERROR: load failed (see gdb.log)")
    for line in r.stdout.splitlines():
        if line.startswith(("Loading", "Start address", "Transfer rate", "  loaded")):
            print("  " + line.strip())


def load_elf(elf: Path) -> None:
    """Loads and starts elf in eSRAM (OpenOCD + GDB); OpenOCD is shut down afterwards."""
    logdir = ROOT / "build" / "_hwlog"
    logdir.mkdir(parents=True, exist_ok=True)
    ocd = start_openocd(logdir)
    try:
        load(elf, logdir)
    finally:
        try:
            ocd.wait(timeout=10)
        except subprocess.TimeoutExpired:
            ocd.kill()


def read_ram_log(elf: Path, wait_s: float, timeout_s: float) -> str:
    """--gdb-log: waits, then halts the core and reads the console copy kept in RAM by the
    hardware test application (g_aieb_console_log / g_aieb_console_log_len / g_aieb_console_done)."""
    logdir = ROOT / "build" / "_hwlog"
    dump = logdir / "ram_log.bin"
    script = logdir / "read_log.gdb"
    script.write_text("\n".join([
        "set pagination off",
        "set confirm off",
        "target extended-remote localhost:3333",
        "monitor halt",
        'printf "AIEB_DONE=%08x\\n", g_aieb_console_done',
        'printf "AIEB_LEN=%u\\n", g_aieb_console_log_len',
        f"dump binary memory {dump.as_posix()} &g_aieb_console_log[0] &g_aieb_console_log[sizeof(g_aieb_console_log)]",
        "monitor resume",
        "monitor shutdown",
    ]) + "\n")
    t0 = time.time()
    time.sleep(wait_s)
    while True:
        ocd = start_openocd(logdir)
        try:
            r = subprocess.run([str(GDB), "-batch", "-nx", "-x", str(script), elf.as_posix()],
                               capture_output=True, text=True, timeout=120)
        finally:
            try:
                ocd.wait(timeout=10)
            except subprocess.TimeoutExpired:
                ocd.kill()
        done = re.search(r"AIEB_DONE=d0e0d0e0", r.stdout) is not None
        m = re.search(r"AIEB_LEN=(\d+)", r.stdout)
        if done or time.time() - t0 > timeout_s:
            n = int(m.group(1)) if m else 0
            return dump.read_bytes()[:n].decode("ascii", errors="replace") if dump.exists() else ""
        time.sleep(5.0)


def parse_results(text: str) -> dict:
    """testkit output -> {tc_id: {"name":..., "status": PASS|FAIL|NOT RUN, "detail": [...]}}"""
    results: dict[str, dict] = {}
    current = None
    for line in text.splitlines():
        m = re.match(r"\s+\* (AIEB-TC-\d{4}) (.*)$", line)
        if m:
            current = m.group(1)
            results[current] = {"name": m.group(2).strip(), "status": "INCOMPLETE", "detail": []}
            continue
        m = re.match(r"\s+=> (PASS|FAIL|SKIP)", line)
        if m and current:
            results[current]["status"] = {"PASS": "PASS", "FAIL": "FAIL", "SKIP": "NOT RUN"}[m.group(1)]
            current = None
            continue
        if current and line.strip():
            results[current]["detail"].append(line.strip())
    return results


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--elf", required=True, type=Path)
    ap.add_argument("--port")
    ap.add_argument("--until", default=r"== SUMMARY:[^\r\n]*==", help="regex that ends the capture")
    ap.add_argument("--seconds", type=float, default=0, help="capture for a fixed time instead of --until")
    ap.add_argument("--timeout", type=float, default=180)
    ap.add_argument("--log", type=Path)
    ap.add_argument("--results", type=Path, help="write parsed AIEB-TC results (JSON)")
    ap.add_argument("--gdb-log", action="store_true",
                    help="do not use the console port: read the report from RAM with the debugger "
                         "(hardware test application only)")
    args = ap.parse_args()

    import serial
    for tool in (OPENOCD, GDB):
        if not tool.exists():
            print(f"ERROR: {tool} not found (set SC_INSTALL_DIR)")
            return 2
    elf = args.elf.resolve()
    if not elf.exists():
        print(f"ERROR: {elf} not found (build the target first)")
        return 2
    logdir = ROOT / "build" / "_hwlog"
    logdir.mkdir(parents=True, exist_ok=True)
    if args.gdb_log:
        print(f"Loading {elf.name} into eSRAM (report read from RAM, console port not used)")
        load_elf(elf)
        if args.seconds > 0:            # examples: read once after a fixed time
            text = read_ram_log(elf, wait_s=args.seconds, timeout_s=0.0)
        else:                           # test applications: until g_aieb_console_done
            text = read_ram_log(elf, wait_s=20.0, timeout_s=args.timeout)
        print(text)
        return finish(args, elf, text, "gdb")
    port = args.port or console_port()

    try:
        sp = serial.Serial(port, 115200, timeout=0.05)
    except serial.SerialException as e:
        print(f"ERROR: console port {port} cannot be opened ({e}).\n"
              "       Is a terminal (SoftConsole Terminal view, PuTTY, ...) connected to it? Disconnect it.")
        return 2
    sp.reset_input_buffer()
    text = ""
    try:
        print(f"Loading {elf.name} into eSRAM (console {port})")
        load_elf(elf)
        t0 = time.time()
        limit = args.seconds if args.seconds > 0 else args.timeout
        while time.time() - t0 < limit:
            chunk = sp.read(4096).decode("ascii", errors="replace")
            if chunk:
                sys.stdout.write(chunk)
                sys.stdout.flush()
                text += chunk
                if args.seconds <= 0 and re.search(args.until, text):
                    time.sleep(0.2)
                    text += sp.read(4096).decode("ascii", errors="replace")
                    break
    finally:
        sp.close()
    return finish(args, elf, text, port)


def finish(args: argparse.Namespace, elf: Path, text: str, port: str) -> int:
    if args.log:
        args.log.parent.mkdir(parents=True, exist_ok=True)
        args.log.write_text(text, encoding="utf-8")
        print(f"\nLog: {args.log}")
    rc = 0
    if args.results:
        res = parse_results(text)
        summary = re.search(r"== SUMMARY:([^\r\n]*)==", text)
        doc = {"elf": elf.name, "date": time.strftime("%Y-%m-%d %H:%M:%S"), "port": port,
               "summary": summary.group(1).strip() if summary else "NO SUMMARY", "results": res}
        args.results.parent.mkdir(parents=True, exist_ok=True)
        args.results.write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
        failed = [k for k, v in res.items() if v["status"] in ("FAIL", "INCOMPLETE")]
        print(f"Results: {args.results} ({len(res)} cases, failed: {failed or 'none'})")
        rc = 1 if failed or not summary else 0
    elif args.seconds <= 0 and not re.search(args.until, text):
        print(f"ERROR: pattern not seen within {args.timeout} s")
        rc = 1
    return rc


if __name__ == "__main__":
    sys.exit(main())
