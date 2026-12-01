"""Tool discovery shared by the package scripts (no user-specific paths).

Every tool is searched in this order: environment variable, package-local .tools/, PATH,
then the standard installation folders of the vendor (Microchip, Microsoft). A missing tool
is reported as None; the calling step is then reported as NOT RUN with the reason.
"""
from __future__ import annotations

import glob
import os
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXE = ".exe" if os.name == "nt" else ""
TOOLS = ROOT / ".tools"


def _first(*candidates) -> str | None:
    for c in candidates:
        if not c:
            continue
        p = shutil.which(str(c))
        if p:
            return p
        if Path(c).is_file():
            return str(Path(c))
    return None


def _globs(*patterns: str) -> list[str]:
    out: list[str] = []
    for pat in patterns:
        out += sorted(glob.glob(pat, recursive=True), reverse=True)
    return out


def _vs_cmake_dirs() -> list[str]:
    return _globs(r"C:\Program Files*\Microsoft Visual Studio\*\*\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin")


def cmake() -> str | None:
    return _first(os.environ.get("AIEB_CMAKE"), "cmake", *[Path(d) / f"cmake{EXE}" for d in _vs_cmake_dirs()])


def ninja() -> str | None:
    vs = [Path(d).parents[1] / "Ninja" / f"ninja{EXE}" for d in _vs_cmake_dirs()]
    return _first(os.environ.get("AIEB_NINJA"), "ninja", *vs)


def host_gcc() -> str | None:
    """Host GCC with gcov (coverage). AIEB_HOST_GCC_DIR, PATH, MinGW of a Libero installation."""
    env = os.environ.get("AIEB_HOST_GCC_DIR")
    libero = _globs(r"C:\Microchip\Libero_SoC_*\SmartHLS\SmartHLS\dependencies\mingw64\bin")
    return _first(Path(env) / f"gcc{EXE}" if env else None, "gcc", *[Path(d) / f"gcc{EXE}" for d in libero])


def gcov_for(gcc: str) -> str | None:
    return _first(Path(gcc).with_name(f"gcov{EXE}"), "gcov")


def gcovr() -> str | None:
    return _first(os.environ.get("AIEB_GCOVR"), TOOLS / "venv" / ("Scripts" if os.name == "nt" else "bin") / f"gcovr{EXE}", "gcovr")


def arm_gcc() -> str | None:
    sc = os.environ.get("SC_INSTALL_DIR", r"C:\Microchip\SoftConsole-v2021.1")
    return _first(os.environ.get("AIEB_ARM_GCC"), Path(sc) / "arm-none-eabi-gcc" / "bin" / f"arm-none-eabi-gcc{EXE}",
                  "arm-none-eabi-gcc")


def tectonic() -> str | None:
    return _first(os.environ.get("AIEB_TECTONIC"), TOOLS / "tectonic" / f"tectonic{EXE}", "tectonic")


def pdflatex() -> str | None:
    return _first("latexmk", "pdflatex")


def doxygen() -> str | None:
    return _first(os.environ.get("AIEB_DOXYGEN"), TOOLS / "doxygen" / f"doxygen{EXE}", "doxygen")


def cppcheck() -> str | None:
    local = _globs(str(TOOLS / "cppcheck" / "**" / f"cppcheck{EXE}"))
    return _first(os.environ.get("AIEB_CPPCHECK"), *local, "cppcheck")


def libero() -> str | None:
    env = os.environ.get("LIBERO_INSTALL_DIR")
    cands = [Path(env) / "Designer" / "bin" / f"libero{EXE}"] if env else []
    cands += [Path(d) / "Designer" / "bin" / f"libero{EXE}" for d in _globs(r"C:\Microchip\Libero_SoC_*\Libero_SoC")]
    return _first(*cands)


def msvc_env() -> dict | None:
    """Environment of the newest MSVC x64 toolset (vswhere + vcvars64.bat); None if absent."""
    if os.name != "nt":
        return None
    vswhere = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    if not vswhere.exists():
        return None
    r = subprocess.run([str(vswhere), "-latest", "-products", "*", "-requires",
                        "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
                       capture_output=True, text=True)
    inst = r.stdout.strip().splitlines()
    if not inst:
        return None
    vcvars = Path(inst[0]) / "VC" / "Auxiliary" / "Build" / "vcvars64.bat"
    if not vcvars.exists():
        return None
    r = subprocess.run(f'"{vcvars}" >nul && set', capture_output=True, text=True, shell=True,
                       encoding="utf-8", errors="replace")
    env = {}
    for line in r.stdout.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            env[k] = v
    env["VSLANG"] = "1033"                      # English compiler messages
    return env if "VCToolsInstallDir" in env else None


def env_with(*bins: str | None, base: dict | None = None) -> dict:
    """os.environ (or base) with the folders of the given executables prepended to PATH."""
    env = dict(base if base is not None else os.environ)
    dirs = [str(Path(b).parent) for b in bins if b]
    env["PATH"] = os.pathsep.join(dirs + [env.get("PATH", "")])
    return env
