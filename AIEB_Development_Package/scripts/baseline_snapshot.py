#!/usr/bin/env python3
"""Create an immutable snapshot and a SHA-256 manifest of the validated baseline project.

The baseline is the hardware-validated SmartFusion2 project (BFI-AIEB-SF2-TEST) from which the
development package was derived. The script never modifies the baseline tree; it only reads it.

Usage (from the package root):
    python scripts/baseline_snapshot.py --source ../BFI-AIEB-SF2-TEST \
        --zip ../baseline/AIEB_SF2_baseline_2026-12-01.zip \
        --manifest docs/baseline/BASELINE_MANIFEST.json

    python scripts/baseline_snapshot.py --source ../BFI-AIEB-SF2-TEST \
        --verify docs/baseline/BASELINE_MANIFEST.json

Exit code: 0 on success, 1 on a verification mismatch or an error.
"""
from __future__ import annotations

import argparse
import datetime as _dt
import fnmatch
import hashlib
import json
import os
import subprocess
import sys
import zipfile
from pathlib import Path

# Paths (relative to the baseline root, POSIX style) that are not part of the baseline:
# generated Libero work area, build outputs, third-party documents and caches.
EXCLUDE = [
    "libero/work/*",
    "libero/documents/*",
    "documents/*",
    "build/*",
    "*/__pycache__/*",
    "examples/*/Debug/*",
    "*.pyc",
]
# Build outputs that ARE part of the baseline evidence (validated bitstream, reports, logs).
INCLUDE_BUILD = [
    "build/fpga/latest/*",
    "build/_log/test-*.log",
]


def classify(rel: str) -> str:
    """Return the manifest group of a baseline file."""
    if rel.startswith("build/fpga/latest/bitstream/"):
        return "bitstream"
    if rel.startswith("build/fpga/latest/"):
        return "fpga_build_reports"
    if rel.startswith("build/_log/"):
        return "hardware_test_logs"
    if rel.startswith("firmware/platform/"):
        return "vendor_firmware"
    if rel.startswith("libero/external/"):
        return "external_ip"
    if rel.startswith(("libero/", "scripts/")):
        return "fpga_and_scripts"
    if rel.startswith("firmware/"):
        return "firmware_source"
    if rel.startswith("examples/"):
        return "examples"
    if rel.startswith("tools/"):
        return "host_tools"
    if rel.startswith("backup/"):
        return "board_backup"
    return "documentation_and_config"


def selected(rel: str) -> bool:
    if any(fnmatch.fnmatch(rel, p) for p in INCLUDE_BUILD):
        return True
    return not any(fnmatch.fnmatch(rel, p) for p in EXCLUDE)


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def collect(root: Path) -> list[dict]:
    files = []
    for p in sorted(root.rglob("*")):
        if not p.is_file():
            continue
        rel = p.relative_to(root).as_posix()
        if selected(rel):
            files.append({"path": rel, "size": p.stat().st_size, "sha256": sha256(p),
                          "group": classify(rel)})
    return files


def tool_version(cmd: list[str]) -> str:
    try:
        out = subprocess.run(cmd, capture_output=True, text=True, timeout=30)
        text = (out.stdout or out.stderr).strip().splitlines()
        return text[0].strip() if text else "unknown"
    except (OSError, subprocess.SubprocessError):
        return "not available"


def toolchain(sc_dir: Path, libero_dir: Path) -> dict:
    gcc = sc_dir / "arm-none-eabi-gcc" / "bin" / "arm-none-eabi-gcc.exe"
    ocd = sc_dir / "openocd" / "bin" / "openocd.exe"
    return {
        "softconsole": str(sc_dir.name),
        "arm_none_eabi_gcc": tool_version([str(gcc), "--version"]),
        "openocd": tool_version([str(ocd), "--version"]),
        "libero_soc": libero_dir.parent.name.replace("Libero_SoC_", "Libero SoC "),
        "python": sys.version.split()[0],
    }


def create(args: argparse.Namespace) -> int:
    root = Path(args.source).resolve()
    files = collect(root)
    groups: dict[str, int] = {}
    for f in files:
        groups[f["group"]] = groups.get(f["group"], 0) + 1

    build_info = root / "build" / "fpga" / "latest" / "build_info.json"
    bitstream = {}
    if build_info.exists():
        bi = json.loads(build_info.read_text(encoding="utf-8-sig"))
        stp = next((f for f in files if f["path"].endswith(".stp")), None)
        bitstream = {
            "file": stp["path"] if stp else None,
            "sha256": stp["sha256"] if stp else None,
            "design_signature_usercode": bi.get("signature"),
            "built": bi.get("built"),
            "device": "SmartFusion2 M2S090TS, 484 FBGA, speed grade -1, 1.2 V, COM (M2S090TS-EVAL-KIT)",
            "programmed_checksum_reported_by_board": "BAB2",
        }

    manifest = {
        "manifest_version": 1,
        "description": "Hardware-validated baseline of the AIEB SmartFusion2 project",
        "created_utc": _dt.datetime.now(_dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "baseline_root_name": root.name,
        "source_control": {
            "working_copy_under_git": (root / ".git").exists(),
            "public_repository": "github.com/heaven1925/BFI-AIEB-TEST",
            "public_repository_commit": args.repo_commit,
            "note": ("The baseline working copy is not a git repository. The public repository "
                     "commit contains an older copy (sf2/) without the ARINC 429 IP core work. "
                     "File identity is therefore established by the SHA-256 values below."),
        },
        "toolchain": toolchain(Path(args.softconsole), Path(args.libero)),
        "bitstream": bitstream,
        "file_count": len(files),
        "groups": groups,
        "excluded_patterns": EXCLUDE,
        "included_build_patterns": INCLUDE_BUILD,
        "files": files,
    }
    if args.zip:
        zpath = Path(args.zip).resolve()
        zpath.parent.mkdir(parents=True, exist_ok=True)
        if zpath.exists():
            print(f"ERROR: snapshot already exists and is immutable: {zpath}", file=sys.stderr)
            return 1
        with zipfile.ZipFile(zpath, "w", compression=zipfile.ZIP_DEFLATED) as z:
            for f in files:
                z.write(root / f["path"], f"{root.name}/{f['path']}")
        manifest["snapshot_zip"] = {"file": zpath.name, "sha256": sha256(zpath),
                                    "size": zpath.stat().st_size}
        print(f"Snapshot: {zpath} ({len(files)} files)")
    out = Path(args.manifest)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Manifest: {out} ({len(files)} files, groups: {groups})")
    return 0


def verify(args: argparse.Namespace) -> int:
    root = Path(args.source).resolve()
    manifest = json.loads(Path(args.verify).read_text(encoding="utf-8"))
    bad = 0
    for f in manifest["files"]:
        p = root / f["path"]
        if not p.exists():
            print(f"MISSING  {f['path']}")
            bad += 1
        elif sha256(p) != f["sha256"]:
            print(f"CHANGED  {f['path']}")
            bad += 1
    print(f"Baseline verification: {len(manifest['files']) - bad}/{len(manifest['files'])} "
          f"files unchanged -> {'PASS' if bad == 0 else 'FAIL'}")
    return 0 if bad == 0 else 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--source", required=True, help="baseline project root")
    ap.add_argument("--zip", help="snapshot archive to create (must not exist)")
    ap.add_argument("--manifest", help="manifest JSON to write")
    ap.add_argument("--verify", help="manifest JSON to verify the baseline tree against")
    ap.add_argument("--repo-commit", default="1f39796")
    ap.add_argument("--softconsole", default=os.environ.get("SC_INSTALL_DIR", r"C:\Microchip\SoftConsole-v2021.1"))
    ap.add_argument("--libero", default=os.environ.get("LIBERO_INSTALL_DIR", r"C:\Microchip\Libero_SoC_2025.2\Libero_SoC"))
    args = ap.parse_args()
    if args.verify:
        return verify(args)
    if not args.manifest:
        ap.error("--manifest or --verify is required")
    return create(args)


if __name__ == "__main__":
    sys.exit(main())
