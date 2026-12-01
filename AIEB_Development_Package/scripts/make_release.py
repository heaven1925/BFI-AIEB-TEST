#!/usr/bin/env python3
"""Create and verify the release package AIEB_Development_Package_v<VERSION>.zip.

  python scripts/make_release.py            check version consistency, write RELEASE_MANIFEST.json and
                                            SHA256SUMS, create release/AIEB_Development_Package_v<V>.zip
  python scripts/make_release.py --verify   extract the archive into a temporary folder, verify
                                            SHA256SUMS and run the portability test there (vendor
                                            import, host build + tests, target build, regmap and
                                            traceability checks); results in reports/release/

Excluded from the archive: build/, .tools/, fpga/work/, release/, third_party/microchip/
(unstated redistribution terms), __pycache__/, LaTeX intermediate files.
Exit code 0 = success, 1 = failure.
"""
from __future__ import annotations

import argparse
import datetime as dt
import fnmatch
import hashlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import aieb_tools as T  # noqa: E402

ROOT = T.ROOT
EXCLUDE = ["build/*", ".tools/*", "fpga/work/*", "release/*", "third_party/microchip/*", "*/__pycache__/*",
           "*.pyc", "docs/pdf/*.log", "docs/pdf/*.aux", "docs/pdf/*.toc", "docs/pdf/*.out", "SHA256SUMS"]


def sha256(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def version() -> str:
    v = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    errs = []
    if not re.fullmatch(r"\d+\.\d+\.\d+", v):
        errs.append(f"VERSION '{v}' is not MAJOR.MINOR.PATCH")
    if f'#define AIEB_HAL_VERSION_STRING "{v}"' not in (ROOT / "include" / "aieb_hal_types.h").read_text(encoding="utf-8"):
        errs.append("include/aieb_hal_types.h AIEB_HAL_VERSION_STRING differs from VERSION")
    if f"PROJECT_NUMBER         = {v}" not in (ROOT / "docs" / "api" / "Doxyfile").read_text(encoding="utf-8"):
        errs.append("docs/api/Doxyfile PROJECT_NUMBER differs from VERSION")
    for tex in ROOT.glob("docs/**/AIEB-*.tex"):
        if f"\\docversion{{{v}}}" not in tex.read_text(encoding="utf-8"):
            errs.append(f"{tex.relative_to(ROOT).as_posix()}: \\docversion differs from VERSION")
    if f"## [{v}]" not in (ROOT / "CHANGELOG.md").read_text(encoding="utf-8"):
        errs.append("CHANGELOG.md has no entry for VERSION")
    if errs:
        raise SystemExit("ERROR: " + "; ".join(errs))
    return v


def release_files() -> list[Path]:
    out = []
    for p in sorted(ROOT.rglob("*")):
        rel = p.relative_to(ROOT).as_posix()
        if p.is_file() and not any(fnmatch.fnmatch(rel, pat) for pat in EXCLUDE):
            out.append(p)
    return out


def tool_versions() -> dict:
    def ver(cmd):
        try:
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=30, encoding="utf-8", errors="replace")
            return (r.stdout or r.stderr).strip().splitlines()[0]
        except Exception:
            return "not available"
    gcc, arm, cm = T.host_gcc(), T.arm_gcc(), T.cmake()
    return {"host_gcc": ver([gcc, "--version"]) if gcc else "not available",
            "arm_none_eabi_gcc": ver([arm, "--version"]) if arm else "not available",
            "cmake": ver([cm, "--version"]) if cm else "not available",
            "python": sys.version.split()[0], "libero_soc": "2025.2 (FPGA build, simulation)",
            "softconsole": "v2021.1", "cunit": "2.1-3", "gcovr": "7.2"}


def manifest(v: str, files: list[Path]) -> dict:
    def load(p):
        p = ROOT / p
        return json.loads(p.read_text(encoding="utf-8")) if p.exists() else {}
    checks = load("reports/ci/checks.json")
    trace = load("docs/traceability/traceability.json").get("summary", {})
    hw = load("reports/hardware/aieb_hw_test.json")
    ball = load("reports/hardware/ballard_pl_echo.json")
    stress = load("reports/hardware/aieb_hw_stress.json")
    sim = load("reports/fpga_sim/results.json")
    cand = load("fpga/bitstream/candidates/6B0EFDBE/metadata.json")
    base = load("docs/baseline/BASELINE_MANIFEST.json")
    content = hashlib.sha256("".join(f"{p.relative_to(ROOT).as_posix()}:{sha256(p)}\n" for p in files
                                     if p.name != "RELEASE_MANIFEST.json").encode()).hexdigest()
    return {
        "package": "AIEB_Development_Package", "version": v,
        "release_date": dt.date.today().isoformat(),
        "source_revision": {"vcs": "none (package working tree)", "content_sha256": content,
                            "baseline": {"name": "BFI-AIEB-SF2-TEST", "snapshot_sha256": base.get("snapshot_zip", {}).get("sha256"),
                                         "public_repository_commit": "1f39796 (older copy)"}},
        "supported_hardware": ["M2S090TS-EVAL-KIT (SmartFusion2 M2S090TS, 484 FBGA, -1) + AIEB (P18=2-3, P19=2-3)"],
        "fpga_bitstream": {"validated_baseline": {"path": "fpga/bitstream/baseline/6B0EDA7A/bitstream/sf2_aieb.stp",
                                                  "signature": "6B0EDA7A", "checksum": "BAB2",
                                                  "sha256": base.get("bitstream", {}).get("sha256"),
                                                  "verification_status": "hardware verified (baseline and this package's hardware tests)"},
                           "candidates": [{"path": "fpga/bitstream/candidates/6B0EFDBE", "signature": "6B0EFDBE",
                                           "sha256": cand.get("sha256"), "verification_status": cand.get("verification_status")}]},
        "toolchain": tool_versions(),
        "external_dependencies": [
            {"name": "Microchip SmartFusion2 platform firmware", "included": False, "reason": "redistribution terms not stated", "obtain": "scripts/import_vendor_platform.py"},
            {"name": "CMSIS core V4.5", "included": False, "obtain": "SoftConsole v2021.1"},
            {"name": "CUnit 2.1-3", "license": "LGPL-2.0", "included": False, "obtain": "CMake download (SHA-256 pinned) or .tools/cunit"},
            {"name": "gcovr 7.2", "license": "BSD-3-Clause", "included": False, "obtain": "pip"},
            {"name": "Libero SoC IP cores", "included": False, "obtain": "fpga/scripts/fpga.py cores"},
            {"name": "ARINC 429 IP core (user IP)", "included": True, "note": "public publication not yet confirmed by the owner"},
            {"name": "Ballard BTIDriver Python API", "included": False, "obtain": "Ballard USB5G API"},
        ],
        "included_artifacts": len(files),
        "artifact_checksums": "SHA256SUMS",
        "verification_results": {
            "ci_steps": {k: c.get("status") for k, c in checks.items()},
            "coverage": {k: checks.get("coverage", {}).get(k) for k in ("line", "branch", "function")},
            "traceability": {k: trace.get(k) for k in ("requirements", "test_cases", "test_status", "requirement_status")},
            "hardware_test": hw.get("summary"), "hardware_stress": stress.get("summary"),
            "ballard": {k: r["status"] for k, r in ball.get("results", {}).items()},
            "fpga_simulation": {k: r["status"] for k, r in sim.get("results", {}).items()},
        },
        "hardware_verification_status": "partial: HAL verified on the board (AIEB-TC-0400..0416, 0420, 0421); AIEB-TC-0413 (RS-422 cable) NOT RUN; candidate bitstream not programmed",
        "known_limitations": "docs/DECISIONS.md (Kısıtlar), RELEASE_NOTES.md",
    }


def create() -> int:
    v = version()
    files = release_files()
    (ROOT / "RELEASE_MANIFEST.json").write_text(json.dumps(manifest(v, files), indent=2) + "\n", encoding="utf-8")
    files = release_files()
    sums = "".join(f"{sha256(p)}  {p.relative_to(ROOT).as_posix()}\n" for p in files)
    (ROOT / "SHA256SUMS").write_text(sums, encoding="utf-8", newline="\n")
    out = ROOT / "release" / f"AIEB_Development_Package_v{v}.zip"
    out.parent.mkdir(exist_ok=True)
    top = f"AIEB_Development_Package_v{v}"
    with zipfile.ZipFile(out, "w", compression=zipfile.ZIP_DEFLATED) as z:
        for p in files + [ROOT / "SHA256SUMS"]:
            z.write(p, f"{top}/{p.relative_to(ROOT).as_posix()}")
    digest = sha256(out)
    (out.parent / (out.name + ".sha256")).write_text(f"{digest}  {out.name}\n", encoding="utf-8")
    print(f"Release: {out.relative_to(ROOT).as_posix()} ({len(files) + 1} files, {out.stat().st_size // 1024} KB), SHA-256 {digest}")
    return 0


def run(cmd, cwd, env=None, timeout=1800):
    r = subprocess.run([str(c) for c in cmd], cwd=cwd, env=env, capture_output=True, text=True, timeout=timeout,
                       encoding="utf-8", errors="replace")
    return r.returncode, r.stdout + r.stderr


def verify(baseline: Path) -> int:
    v = version()
    zpath = ROOT / "release" / f"AIEB_Development_Package_v{v}.zip"
    results: dict[str, str] = {}
    exp = (zpath.parent / (zpath.name + ".sha256")).read_text(encoding="utf-8").split()[0]
    results["archive_sha256"] = "PASS" if sha256(zpath) == exp else "FAIL"
    tmp = Path(tempfile.mkdtemp(prefix="aieb_release_"))
    try:
        with zipfile.ZipFile(zpath) as z:
            z.extractall(tmp)
        pkg = tmp / f"AIEB_Development_Package_v{v}"
        bad = 0
        for line in (pkg / "SHA256SUMS").read_text(encoding="utf-8").splitlines():
            h, rel = line.split("  ", 1)
            if sha256(pkg / rel) != h:
                bad += 1
        results["sha256sums"] = "PASS" if bad == 0 else f"FAIL ({bad} files)"
        # tools needed by the moved package: CUnit source and gcovr are taken from the original
        # .tools cache (offline); the vendor platform is imported from the baseline.
        if (ROOT / ".tools" / "cunit").exists():
            shutil.copytree(ROOT / ".tools" / "cunit", pkg / ".tools" / "cunit")
        rc, out = run([sys.executable, "scripts/import_vendor_platform.py", "--from-baseline", baseline], pkg)
        results["vendor_import"] = "PASS" if rc == 0 else "FAIL"
        gcc = T.host_gcc()
        env = T.env_with(T.cmake(), T.ninja(), gcc)
        steps = [
            ("host_configure", [T.cmake(), "--preset", "host-gcc", f"-DCMAKE_C_COMPILER={gcc}"]),
            ("host_build", [T.cmake(), "--build", "--preset", "host-gcc"]),
            ("host_tests", [Path(T.cmake()).with_name("ctest" + T.EXE), "--preset", "host-gcc"]),
            ("target_configure", [T.cmake(), "--preset", "target-sf2"]),
            ("target_build", [T.cmake(), "--build", "--preset", "target-sf2"]),
            ("regmap_check", [sys.executable, "scripts/gen_regmap.py", "--check"]),
            ("trace_check", [sys.executable, "scripts/trace.py"]),
            ("docs_tables", [sys.executable, "scripts/gen_docs.py"]),
        ]
        for name, cmd in steps:
            rc, out = run(cmd, pkg, env)
            results[name] = "PASS" if rc == 0 else "FAIL"
            if rc != 0:
                print(out[-1500:])
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    (ROOT / "reports" / "release").mkdir(parents=True, exist_ok=True)
    doc = {"archive": zpath.name, "sha256": exp, "moved_to": "temporary folder outside the package",
           "date": dt.datetime.now().isoformat(timespec="seconds"), "results": results}
    (ROOT / "reports" / "release" / "portability.json").write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
    for k, s in results.items():
        print(f"[{s}] {k}")
    ok = all(s == "PASS" for s in results.values())
    print(f"Release verification: {'PASS' if ok else 'FAIL'}")
    return 0 if ok else 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--verify", action="store_true")
    ap.add_argument("--baseline", type=Path, default=ROOT.parent / "BFI-AIEB-SF2-TEST")
    args = ap.parse_args()
    return verify(args.baseline.resolve()) if args.verify else create()


if __name__ == "__main__":
    sys.exit(main())
