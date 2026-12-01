#!/usr/bin/env python3
"""One-command build / test / analysis pipeline of the AIEB development package (vendor-neutral:
any CI system runs `python scripts/ci.py` and collects reports/).

Default steps (in order):
  regmap     register map YAML <-> VHDL <-> Libero script <-> generated header   (AIEB-TC-0600)
  pins       pin map CSV <-> baseline pin report                                 (AIEB-TC-0601)
  timing     baseline timing reports: no violation, slack >= 0                   (AIEB-TC-0602)
  bitstream  baseline bitstream hash, signature, device                          (AIEB-TC-0603)
  inspect    examples / register access / design inspections                     (AIEB-TC-0607..0609)
  host       host build (GCC) + CTest (unit, integration, regression), JUnit XML
  coverage   GCC coverage build + gcovr (HTML, XML, JSON, text) and thresholds
  sanitize   MSVC AddressSanitizer build + CTest
  target     arm-none-eabi build of the library, port, examples and hardware tests
  no_heap    no dynamic memory symbol in the production libraries                (AIEB-TC-0604)
  warnings   all production builds with warnings as errors succeeded              (AIEB-TC-0605)
  static     MSVC /analyze (+ cppcheck when installed)                           (AIEB-TC-0606)
  baseline   validated baseline tree unchanged (needs ../BFI-AIEB-SF2-TEST or --baseline)
  trace      traceability matrix and consistency checks
Optional: --with-sim (QuestaSim testbenches), --with-hw (board + FlashPro5 + Ballard),
          --with-docs (LaTeX/PDF, API docs), --release (package archive).

Results: reports/ci/checks.json, reports/ci/ci_summary.md. Exit code 1 when a step FAILs
(NOT RUN steps are reported, not failed).
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import aieb_tools as T  # noqa: E402

ROOT = T.ROOT
REPORTS = ROOT / "reports"
CI = REPORTS / "ci"
BASELINE_RPT = ROOT / "fpga" / "bitstream" / "baseline" / "6B0EDA7A"
COVERAGE_MIN = {"line": 90.0, "branch": 85.0, "function": 95.0}
checks: dict[str, dict] = {}


def run(cmd: list, env: dict | None = None, cwd: Path = ROOT, log: Path | None = None, timeout: int = 1800) -> tuple[int, str]:
    r = subprocess.run([str(c) for c in cmd], cwd=cwd, env=env, capture_output=True, text=True,
                       encoding="utf-8", errors="replace", timeout=timeout)
    out = r.stdout + r.stderr
    if log:
        log.parent.mkdir(parents=True, exist_ok=True)
        log.write_text(out, encoding="utf-8")
    return r.returncode, out


def record(name: str, status: str, detail: str = "", **extra) -> None:
    checks[name] = {"status": status, "detail": detail, **extra}
    print(f"[{status:7}] {name}: {detail}")


def sha256(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


# ------------------------------------------------------------------ analysis / inspection steps
def step_regmap() -> None:
    rc, out = run([sys.executable, "scripts/gen_regmap.py", "--check"], log=CI / "regmap.log")
    record("regmap", "PASS" if rc == 0 else "FAIL", out.strip().splitlines()[-1] if out.strip() else "")


def step_pins() -> None:
    rpt = BASELINE_RPT / "reports" / "aieb_top_pinrpt_name.rpt"
    rc, out = run([sys.executable, "fpga/scripts/check_pins.py", "--csv", "fpga/constraints/aieb_sf2_pins.csv",
                   "--report", rpt], log=CI / "pins.log")
    record("pins", "PASS" if rc == 0 else "FAIL", out.strip().splitlines()[-1] if out.strip() else "")


def step_timing() -> None:
    errs = []
    for f in ("aieb_top_max_timing_violations_multi_corner.xml", "aieb_top_min_timing_violations_multi_corner.xml"):
        txt = (BASELINE_RPT / "reports" / f).read_text(encoding="utf-8", errors="replace")
        if "<text>No Path</text>" not in txt:
            errs.append(f"{f}: violating paths listed")
    root = ET.parse(BASELINE_RPT / "reports" / "aieb_top_max_timing_multi_corner.xml").getroot()
    slack = None
    for row in root.iter("row"):
        cells = [c.text or "" for c in row.findall("cell")]
        if cells and cells[0] == "aieb_sb_0/CCC_0/GL0" and len(cells) >= 4:
            slack, period = float(cells[3]), float(cells[1])
            if period != 10.0:
                errs.append(f"GL0 period {period} ns, expected 10.000 ns")
            break
    if slack is None or slack < 0:
        errs.append(f"GL0 worst setup slack {slack}")
    record("timing", "FAIL" if errs else "PASS", "; ".join(errs) or f"GL0 100 MHz, worst setup slack {slack} ns, no violations (multi-corner max/min)")


def step_bitstream() -> None:
    errs = []
    manifest = json.loads((ROOT / "docs" / "baseline" / "BASELINE_MANIFEST.json").read_text(encoding="utf-8"))
    stp = BASELINE_RPT / "bitstream" / "sf2_aieb.stp"
    if sha256(stp) != manifest["bitstream"]["sha256"]:
        errs.append("bitstream SHA-256 differs from the baseline manifest")
    bi = json.loads((BASELINE_RPT / "build_info.json").read_text(encoding="utf-8-sig"))
    if bi.get("signature") != "6B0EDA7A":
        errs.append(f"signature {bi.get('signature')}")
    st = (ROOT / "fpga" / "project" / "settings.tcl").read_text(encoding="utf-8")
    for pat in (r"prj_die\s+\{M2S090TS\}", r"prj_package\s+\{484 FBGA\}", r"prj_speed\s+\{-1\}"):
        if not re.search(pat, st):
            errs.append(f"settings.tcl: {pat} not found")
    if not re.search(r"USERCODE|set_device_programming|design_version|signature", (ROOT / "fpga" / "project" / "build.tcl").read_text(encoding="utf-8"), re.I):
        errs.append("build.tcl: no signature handling found")
    record("bitstream", "FAIL" if errs else "PASS", "; ".join(errs) or f"sf2_aieb.stp SHA-256 {sha256(stp)[:16]}..., signature 6B0EDA7A, M2S090TS 484 FBGA -1")


def step_fpga_repro() -> None:
    cands = sorted((ROOT / "fpga" / "bitstream" / "candidates").glob("*/bitstream/*.digest"))
    if not cands:
        return record("fpga_repro", "NOT RUN", "no candidate bitstream (python fpga/scripts/fpga.py all)")
    def fields(p: Path) -> dict:
        return dict(re.findall(r"^([^:]+):\s*(.+)$", p.read_text(encoding="utf-8", errors="replace"), re.M))
    base = fields(BASELINE_RPT / "bitstream" / "sf2_aieb_stp.digest")
    cdir = cands[-1].parents[1]
    cand = fields(cands[-1])
    errs = []
    for k in ("Fabric component bitstream digest", "Checksum"):
        if base.get(k) != cand.get(k):
            errs.append(f"{k} differs")
    def strip(text: str) -> str:
        return "\n".join(ln for ln in text.splitlines() if not re.search(r"(?i)date|generated|time:", ln))
    base_pins = strip((BASELINE_RPT / "reports" / "aieb_top_pinrpt_name.rpt").read_text(errors="replace"))
    cand_pins = strip((cdir / "reports" / "aieb_top_pinrpt_name.rpt").read_text(errors="replace"))
    if base_pins != cand_pins:
        errs.append("pin report differs")
    if "<text>No Path</text>" not in (cdir / "reports" / "aieb_top_max_timing_violations_multi_corner.xml").read_text(errors="replace"):
        errs.append("candidate has timing violations")
    record("fpga_repro", "FAIL" if errs else "PASS", "; ".join(errs) or
           f"candidate {cdir.name}: fabric digest and checksum {cand.get('Checksum')} identical to baseline 6B0EDA7A, pin report identical, no timing violation")


def step_inspect() -> None:
    bad = []
    for p in (ROOT / "examples").rglob("*.c"):
        t = p.read_text(encoding="utf-8")
        for pat, why in ((r'#include\s+"(?:hi3593|a429ip|ringbuf|sf2)/', "driver/port-internal header"),
                         (r'#include\s+"(?:CMSIS|drivers|m2sxxx)', "vendor header"),
                         (r"\bvolatile\b", "volatile access"), (r"0x500[0-9A-Fa-f]{5}", "FPGA address literal"),
                         (r"->regs\b|\bregs\[", "register pointer")):
            if re.search(pat, t):
                bad.append(f"{p.relative_to(ROOT).as_posix()}: {why}")
    record("inspect_examples", "FAIL" if bad else "PASS", "; ".join(bad) or "examples use only public interfaces")
    bad = []
    for p in sorted((ROOT / "examples").rglob("*.c")):
        t = re.sub(r"/\*.*?\*/|//[^\n]*", "", p.read_text(encoding="utf-8"), flags=re.S)
        rel = p.relative_to(ROOT).as_posix()
        for inc in re.findall(r'#include\s+([<"][^>"]+[>"])', t):
            if inc != '"bfi_aieb_hal.h"' and not inc.startswith("<"):
                bad.append(f"{rel}: includes {inc}")
        for call in re.findall(r"\b((?:aieb|console|io|a429|sf2|MSS)_\w+)\s*\(", t):
            bad.append(f"{rel}: calls {call}()")
    sf2 = (ROOT / "src" / "simple" / "bfi_aieb_hal_sf2.c").read_text(encoding="utf-8")
    halt = sf2[sf2.find("void BFI_AIEB_HAL_Halt"):]
    for pat, why in ((r"STOPPED: %s \(%s\)", "Halt prints reason and last error"),
                     (r"console_tee_mark_done\(\)", "Halt marks the console log complete"),
                     (r"for \(;;\)", "Halt stops")):
        if not re.search(pat, halt):
            bad.append(f"bfi_aieb_hal_sf2.c: {why} not found")
    led = sf2[sf2.find("void BFI_AIEB_HAL_Led("):sf2.find("void BFI_AIEB_HAL_LedToggle")]
    if "led < 8u" not in led or "aieb_port_sf2_leds(" not in led:
        bad.append("bfi_aieb_hal_sf2.c: Led range check / port LED call not found")
    record("inspect_simple", "FAIL" if bad else "PASS", "; ".join(bad) or
           "examples include only bfi_aieb_hal.h and call only BFI_AIEB_HAL_*; LED and halt behaviour present")
    bad = []
    for p in (ROOT / "src" / "drivers").rglob("*.c"):
        for i, ln in enumerate(p.read_text(encoding="utf-8").splitlines(), 1):
            if "regs[" in ln and "AIEB_REG_" not in ln:
                bad.append(f"{p.relative_to(ROOT).as_posix()}:{i}")
    record("inspect_regs", "FAIL" if bad else "PASS", "; ".join(bad) or "all IP core register accesses use AIEB_REG_READ32/WRITE32")
    pats = [
        (ROOT / "include" / "aieb_hal_arinc429.h", [r"AIEB_A429_TX_SPI1", r"AIEB_A429_TX_PL2", r"AIEB_A429_RX_SPI1_1", r"AIEB_A429_RX_SPI3_2", r"AIEB_A429_RX_PL2"]),
        (ROOT / "include" / "aieb_hal_rs422.h", [r"AIEB_RS422_CH2", r"AIEB_RS422_CH3"]),
        (ROOT / "fpga" / "rtl" / "a429_ip_aieb.vhd", [r"TX1_SLP\s*<=\s*tx_hs\(0\)", r"TX2_SLP\s*<=\s*tx_hs\(1\)"]),
        (ROOT / "fpga" / "project" / "settings.tcl", [r"prj_die\s+\{M2S090TS\}"]),
        (ROOT / "config" / "aieb_board_sf2.h", [r"AIEB_BOARD_CONSOLE_BAUD\s+115200u", r"AIEB_BOARD_GPIO_OUT_INIT\s+\(AIEB_BOARD_LED_MASK \| AIEB_BOARD_A429_CS_MASK\)"]),
    ]
    bad = [f"{p.relative_to(ROOT).as_posix()}: '{x}' missing" for p, xs in pats for x in xs
           if not re.search(x, p.read_text(encoding="utf-8"))]
    tcl = (ROOT / "fpga" / "project" / "create_project.tcl").read_text(encoding="utf-8")
    for pat in ("GPIO_7_0_SET_RESET_VAL:RESET_STATE_1", "GPIO_15_8_SET_RESET_VAL:RESET_STATE_1",
                "GPIO_23_16_SET_RESET_VAL:RESET_STATE_0"):          # LEDs off, CS_N = 1, MR = 0
        if pat not in tcl:
            bad.append(f"create_project.tcl: {pat} not found")
    record("inspect_design", "FAIL" if bad else "PASS", "; ".join(bad) or "identifiers, SLP <= HS, device, console, GPIO safe states present")


# ------------------------------------------------------------------ builds
def cmake_env(*extra) -> dict:
    return T.env_with(T.cmake(), T.ninja(), *extra)


def build(name: str, args: list, env: dict, ctest: bool) -> tuple[bool, str]:
    bdir = ROOT / "build" / name
    rc, out = run([T.cmake(), "-S", ".", "-B", bdir, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Debug", *args], env=env, log=CI / f"{name}.configure.log")
    if rc != 0:
        return False, "configure failed"
    rc, out = run([T.cmake(), "--build", bdir], env=env, log=CI / f"{name}.build.log")
    if rc != 0:
        return False, "build failed (warnings are errors): see reports/ci/" + f"{name}.build.log"
    if ctest:
        ctest_exe = Path(T.cmake()).with_name("ctest" + T.EXE)
        rc, out = run([ctest_exe, "--test-dir", bdir, "--output-on-failure", "--output-junit", CI / f"{name}.ctest.xml"],
                      env=env, log=CI / f"{name}.ctest.log")
        m = re.search(r"(\d+)% tests passed, (\d+) tests failed out of (\d+)", out)
        return rc == 0, m.group(0) if m else "ctest output not recognised"
    return True, "built"


def step_host() -> None:
    gcc = T.host_gcc()
    if not (gcc and T.cmake() and T.ninja()):
        return record("host", "NOT RUN", "host gcc / cmake / ninja not found")
    ok, msg = build("host-gcc", [f"-DCMAKE_C_COMPILER={gcc}"], cmake_env(gcc), True)
    (REPORTS / "tests").mkdir(parents=True, exist_ok=True)
    for x in (ROOT / "build" / "host-gcc" / "junit").glob("*.xml"):
        shutil.copy2(x, REPORTS / "tests" / x.name)
    record("host", "PASS" if ok else "FAIL", f"GCC {gcc_version(gcc)}: {msg}")


def gcc_version(gcc: str) -> str:
    rc, out = run([gcc, "-dumpfullversion"])
    return out.strip()


def step_coverage() -> None:
    gcc, gcovr = T.host_gcc(), T.gcovr()
    if not (gcc and gcovr):
        return record("coverage", "NOT RUN", "gcc or gcovr not found (python -m venv .tools/venv; pip install gcovr==7.2)")
    ok, msg = build("host-gcc-cov", [f"-DCMAKE_C_COMPILER={gcc}", "-DAIEB_COVERAGE=ON"], cmake_env(gcc), True)
    if not ok:
        return record("coverage", "FAIL", msg)
    out_dir = REPORTS / "coverage"
    if out_dir.exists():
        shutil.rmtree(out_dir)
    (out_dir / "html").mkdir(parents=True)
    filters = ["--filter", "src/hal/", "--filter", "src/drivers/", "--filter", "src/util/", "--filter", "src/simple/"]
    # gcovr splits --gcov-executable like a shell command line: use forward slashes on Windows
    cmd = [gcovr, "--root", ".", "--gcov-executable", Path(T.gcov_for(gcc)).as_posix(), *filters, "--exclude-unreachable-branches",
           "--html-details", out_dir / "html" / "index.html", "--xml-pretty", "--xml", out_dir / "coverage.xml",
           "--json-summary-pretty", "--json-summary", out_dir / "coverage_summary.json",
           "--json", out_dir / "coverage.json", "--txt", out_dir / "coverage.txt", "--print-summary",
           ROOT / "build" / "host-gcc-cov" / "tests"]
    rc, out = run(cmd, env=T.env_with(gcc), log=CI / "coverage.log")
    if rc != 0:
        return record("coverage", "FAIL", "gcovr failed: reports/ci/coverage.log")
    s = json.loads((out_dir / "coverage_summary.json").read_text(encoding="utf-8"))
    vals = {"line": s["line_percent"], "branch": s["branch_percent"], "function": s["function_percent"]}
    low = [f"{k} {v:.1f}% < {COVERAGE_MIN[k]}%" for k, v in vals.items() if v < COVERAGE_MIN[k]]
    record("coverage", "FAIL" if low else "PASS",
           "; ".join(low) or f"line {vals['line']:.1f}%, branch {vals['branch']:.1f}%, function {vals['function']:.1f}%", **vals)


def step_sanitize() -> None:
    env = T.msvc_env()
    if not env:
        return record("sanitize", "NOT RUN", "MSVC (Visual Studio Build Tools) not found")
    ok, msg = build("host-msvc-asan", ["-DCMAKE_C_COMPILER=cl", "-DAIEB_SANITIZE=ON"], T.env_with(T.cmake(), T.ninja(), base=env), True)
    record("sanitize", "PASS" if ok else "FAIL", f"MSVC AddressSanitizer: {msg} (UBSan: not available on MSVC/MinGW)")


def step_target() -> None:
    arm = T.arm_gcc()
    if not arm:
        return record("target", "NOT RUN", "arm-none-eabi-gcc not found (SoftConsole)")
    if not (ROOT / "third_party" / "microchip" / "platform" / "CMSIS" / "m2sxxx.h").exists():
        return record("target", "NOT RUN", "vendor platform not imported (scripts/import_vendor_platform.py)")
    ok, msg = build("target-sf2", ["-DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi-sf2.cmake"], cmake_env(), False)
    sizes = []
    if ok:
        for elf in sorted((ROOT / "build" / "target-sf2").rglob("*.elf")):
            rc, out = run([Path(arm).with_name("arm-none-eabi-size" + T.EXE), elf.relative_to(ROOT)])
            sizes.append(out.strip().splitlines()[-1].replace("\\", "/"))
        (REPORTS / "build").mkdir(parents=True, exist_ok=True)
        (REPORTS / "build" / "target_sizes.txt").write_text("   text\t   data\t    bss\t    dec\t    hex\tfilename\n" + "\n".join(sizes) + "\n", encoding="utf-8")
    record("target", "PASS" if ok else "FAIL", f"{msg}: {len(sizes)} ELF files (reports/build/target_sizes.txt)")


def step_no_heap() -> None:
    arm = T.arm_gcc()
    tgt = ROOT / "build" / "target-sf2"
    libs = [tgt / "libaieb_hal.a", tgt / "libbfi_aieb_hal.a", tgt / "src" / "port" / "sf2" / "libaieb_port_sf2.a",
            tgt / "src" / "port" / "sf2" / "libbfi_aieb_hal_sf2.a"]
    if not arm or not all(p.exists() for p in libs):
        return record("no_heap", "NOT RUN", "target libraries not built")
    rc, out = run([Path(arm).with_name("arm-none-eabi-nm" + T.EXE), "-u", *libs])
    found = sorted(set(re.findall(r"\b(malloc|calloc|realloc|free|_sbrk)\b", out)))
    record("no_heap", "FAIL" if found else "PASS", ", ".join(found) or "no malloc/calloc/realloc/free/_sbrk reference in " + ", ".join(p.name for p in libs))


def step_warnings() -> None:
    sts = {k: checks.get(k, {}).get("status", "NOT RUN") for k in ("host", "sanitize", "target")}
    if any(s == "FAIL" for s in sts.values()):
        status = "FAIL"
    elif all(s == "PASS" for s in sts.values()):
        status = "PASS"
    else:
        status = "NOT RUN"
    record("warnings", status, f"warnings-as-errors builds: {sts}")


def step_static() -> None:
    findings: list[str] = []
    tools = []
    env = T.msvc_env()
    if env:
        tools.append("MSVC /analyze")
        inc = [f"/I{ROOT / d}" for d in ("include", "config", "config/generated", "src/drivers", "src/hal", "src/util", "src/simple")]
        cl = shutil.which("cl", path=env.get("PATH", env.get("Path", "")))   # child PATH is not searched by CreateProcess
        if cl is None:
            return record("static", "NOT RUN", "cl.exe not found in the MSVC environment")
        out_dir = ROOT / "build" / "static"
        out_dir.mkdir(parents=True, exist_ok=True)
        log = []
        sources = [c for d in ("src/hal", "src/drivers", "src/util") for c in sorted((ROOT / d).rglob("*.c"))]
        sources.append(ROOT / "src" / "simple" / "bfi_aieb_hal.c")      # portable part (the SF2 binding: cppcheck)
        for c in sources:
            rc, out = run([cl, "/nologo", "/analyze", "/W4", "/std:c11", "/experimental:c11atomics", "/c", *inc,
                           f"/Fo{out_dir / (c.stem + '.obj')}", c], env=env)
            log.append(out)
            findings += [ln.strip() for ln in out.splitlines() if re.search(r"warning C\d{4}|error C\d{4}", ln)]
        (REPORTS / "static").mkdir(parents=True, exist_ok=True)
        (REPORTS / "static" / "msvc_analyze.txt").write_text("\n".join(log), encoding="utf-8")
    cpp = T.cppcheck()
    if cpp:
        tools.append("cppcheck")
        rc, out = run([cpp, "--enable=warning,style,performance,portability", "--std=c11", "--inline-suppr", "--quiet",
                       "--check-level=exhaustive",
                       "-I", "include", "-I", "config", "-I", "config/generated", "-I", "src/drivers", "-I", "src/hal",
                       "-I", "src/util", "-I", "src/port", "-I", "src/simple", "-I", "src/port/sf2",
                       "--suppress=missingIncludeSystem", "src/hal", "src/drivers", "src/util", "src/port/sf2", "src/simple"],
                      log=REPORTS / "static" / "cppcheck.txt")
        # cppcheck 2.x text format: "<file>:<line>:<col>: <severity>: <message> [<id>]"
        findings += [ln for ln in out.splitlines()
                     if re.search(r":\d+:\d+: (error|warning|style|performance|portability):", ln)]
    if not tools:
        return record("static", "NOT RUN", "no static analyser available")
    note = "" if cpp else " (cppcheck not available: NOT RUN for the SF2 port sources)"
    record("static", "FAIL" if findings else "PASS",
           (f"{len(findings)} finding(s), see reports/static" if findings else f"{', '.join(tools)}: no finding") + note,
           tools=tools, findings=findings[:50])


def step_baseline(baseline: Path) -> None:
    if not baseline.exists():
        return record("baseline", "NOT RUN", f"baseline tree {baseline} not present")
    rc, out = run([sys.executable, "scripts/baseline_snapshot.py", "--source", baseline, "--verify",
                   "docs/baseline/BASELINE_MANIFEST.json"], log=CI / "baseline.log")
    record("baseline", "PASS" if rc == 0 else "FAIL", out.strip().splitlines()[-1] if out.strip() else "")


def step_sim() -> None:
    rc, out = run([sys.executable, "fpga/sim/run_sim.py"], log=CI / "sim.log", timeout=3600)
    record("sim", {0: "PASS", 2: "NOT RUN"}.get(rc, "FAIL"), out.strip().splitlines()[-1] if out.strip() else "")


def step_hw() -> None:
    rc1, out1 = run([sys.executable, "scripts/hw_run.py", "--gdb-log", "--elf", "build/target-sf2/tests/hardware/aieb_hw_test.elf",
                     "--log", "reports/hardware/aieb_hw_test.log", "--results", "reports/hardware/aieb_hw_test.json"], log=CI / "hw_test.log")
    rc2, out2 = run([sys.executable, "scripts/hw_run.py", "--gdb-log", "--elf", "build/target-sf2/tests/hardware/aieb_hw_stress.elf",
                     "--log", "reports/hardware/aieb_hw_stress.log", "--results", "reports/hardware/aieb_hw_stress.json"], log=CI / "hw_stress.log")
    rc3, out3 = run([sys.executable, "tests/hardware/host/ballard_pl_echo_test.py"], log=CI / "hw_ballard.log")
    rc4, out4 = run([sys.executable, "tests/hardware/host/examples_check.py"], log=CI / "hw_examples.log", timeout=600)
    worst = max(rc1, rc2, rc3, rc4)
    record("hw", {0: "PASS", 2: "NOT RUN"}.get(worst, "FAIL"),
           f"hw_test rc={rc1}, stress rc={rc2}, ballard rc={rc3}, examples rc={rc4}")


def step_trace() -> None:
    (REPORTS / "ci").mkdir(parents=True, exist_ok=True)
    (CI / "checks.json").write_text(json.dumps(checks, indent=2) + "\n", encoding="utf-8")
    rc, out = run([sys.executable, "scripts/trace.py"], log=CI / "trace.log")
    record("trace", "PASS" if rc == 0 else "FAIL", out.strip().splitlines()[-1] if out.strip() else "")


def step_docs() -> None:
    rc, out = run([sys.executable, "scripts/gen_docs.py", "--pdf"], log=CI / "docs.log", timeout=3600)
    record("docs", {0: "PASS", 2: "NOT RUN"}.get(rc, "FAIL"), out.strip().splitlines()[-1] if out.strip() else "")


def step_release() -> None:
    rc, out = run([sys.executable, "scripts/make_release.py"], log=CI / "release.log", timeout=3600)
    record("release", "PASS" if rc == 0 else "FAIL", out.strip().splitlines()[-1] if out.strip() else "")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--steps", help="comma separated subset of the default steps")
    ap.add_argument("--with-sim", action="store_true")
    ap.add_argument("--with-hw", action="store_true")
    ap.add_argument("--with-docs", action="store_true")
    ap.add_argument("--release", action="store_true")
    ap.add_argument("--baseline", type=Path, default=ROOT.parent / "BFI-AIEB-SF2-TEST")
    args = ap.parse_args()
    CI.mkdir(parents=True, exist_ok=True)
    prev = CI / "checks.json"
    if prev.exists() and args.steps:
        checks.update(json.loads(prev.read_text(encoding="utf-8")))
    steps = {"regmap": step_regmap, "pins": step_pins, "timing": step_timing, "bitstream": step_bitstream,
             "inspect": step_inspect, "fpga_repro": step_fpga_repro, "host": step_host, "coverage": step_coverage, "sanitize": step_sanitize,
             "target": step_target, "no_heap": step_no_heap, "warnings": step_warnings, "static": step_static,
             "baseline": lambda: step_baseline(args.baseline)}
    order = args.steps.split(",") if args.steps else list(steps)
    if args.with_sim:
        order.append("sim")
    if args.with_hw:
        order.append("hw")
    order.append("trace")
    if args.with_docs:
        order.append("docs")
    if args.release:
        order.append("release")
    extra = {"sim": step_sim, "hw": step_hw, "trace": step_trace, "docs": step_docs, "release": step_release}
    t0 = time.time()
    for name in order:
        fn = steps.get(name) or extra.get(name)
        if fn is None:
            print(f"unknown step {name}")
            return 2
        try:
            fn()
        except Exception as e:  # a crashing step is a failed step, the pipeline continues
            record(name, "FAIL", f"exception: {e}")
    (CI / "checks.json").write_text(json.dumps(checks, indent=2) + "\n", encoding="utf-8")
    lines = ["# CI summary", "", f"Date: {time.strftime('%Y-%m-%d %H:%M:%S')}, duration {time.time() - t0:.0f} s", "",
             "| Step | Status | Detail |", "|---|---|---|"]
    lines += [f"| {k} | {v['status']} | {v['detail']} |" for k, v in checks.items()]
    (CI / "ci_summary.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    failed = [k for k, v in checks.items() if v["status"] == "FAIL"]
    print(f"\nCI: {len(checks)} steps, failed: {failed or 'none'} (reports/ci/ci_summary.md)")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
