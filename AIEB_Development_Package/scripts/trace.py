#!/usr/bin/env python3
"""Bidirectional traceability: requirements <-> design/implementation <-> verification <-> results.

Sources
  requirements/{software,fpga,interface,llr}.yaml   requirements (single source)
  requirements/verification.yaml                    non-CUnit verification activities
  @requirement <ID> tags in src/, include/, config/, tests/hardware, examples/  implementation
  "implementation:" lists in the requirement YAML                               implementation
  @test <TC> / @verifies <IDs> tags in tests/unit, tests/integration, tests/regression
  results: JUnit XML (reports/tests/*.xml), hardware/FPGA JSON (reports/...), reports/ci/checks.json

Outputs (docs/traceability/): TRACEABILITY_MATRIX.csv, TRACEABILITY_MATRIX.md, traceability.json
Checks: duplicate IDs, unknown references, invalid parents, requirements without verification,
test cases without requirements, requirements without implementation (methods T/A), missing
files, results of test cases that do not exist.

Usage:  python scripts/trace.py [--strict]     (--strict: also fail when a result is FAIL)
Exit code: 0 = consistent, 1 = traceability errors (or FAIL results with --strict).
"""
from __future__ import annotations

import argparse
import csv
import json
import re
import sys
import xml.etree.ElementTree as ET
from collections import defaultdict
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[1]
REQ_FILES = ["software", "fpga", "interface", "llr"]
OUT = ROOT / "docs" / "traceability"
ID_RE = r"AIEB-(?:SW-REQ|FPGA-REQ|IF-REQ|LLR)-\d{4}"
TC_RE = r"AIEB-TC-\d{4}"
IMPL_DIRS = ["src", "include", "config", "examples", "tests/hardware"]
TEST_DIRS = {"tests/unit": "UNIT", "tests/integration": "SW_INTEGRATION", "tests/regression": "REGRESSION"}
STATUS_ORDER = {"FAIL": 0, "BLOCKED": 1, "INCOMPLETE": 1, "NOT RUN": 2, "PASS": 3}


def load_requirements() -> tuple[dict, list[str]]:
    reqs: dict[str, dict] = {}
    errors: list[str] = []
    for name in REQ_FILES:
        doc = yaml.safe_load((ROOT / "requirements" / f"{name}.yaml").read_text(encoding="utf-8"))
        for r in doc["requirements"]:
            if r["id"] in reqs:
                errors.append(f"duplicate requirement ID {r['id']}")
            r["doc"] = doc["document"]["id"]
            r.setdefault("parent", None)
            r.setdefault("implementation", [])
            reqs[r["id"]] = r
            if len(re.findall(r"\bshall\b", r["text"])) != 1:
                errors.append(f"{r['id']}: requirement text must contain exactly one 'shall'")
    return reqs, errors


def function_after(lines: list[str], i: int) -> str:
    for ln in lines[i:i + 12]:
        m = re.match(r"^(?:static\s+)?(?:inline\s+)?(?:const\s+)?[A-Za-z_][\w \*]*?\b(\w+)\s*\(", ln)
        if m and not ln.strip().startswith(("/*", "*", "//", "#")):
            return m.group(1)
    return "(file)"


def scan_implementation() -> dict[str, set]:
    impl: dict[str, set] = defaultdict(set)
    for d in IMPL_DIRS:
        for p in sorted((ROOT / d).rglob("*")):
            if p.suffix not in (".c", ".h") or "generated" in p.parts and p.name != "aieb_fpga_map.h":
                continue
            lines = p.read_text(encoding="utf-8", errors="replace").splitlines()
            rel = p.relative_to(ROOT).as_posix()
            for i, ln in enumerate(lines):
                for rid in re.findall(r"@requirement\s+(" + ID_RE + ")", ln):
                    impl[rid].add(f"{rel}:{function_after(lines, i)}")
    return impl


def scan_tests() -> tuple[dict, list[str]]:
    tests: dict[str, dict] = {}
    errors: list[str] = []
    for d, level in TEST_DIRS.items():
        for p in sorted((ROOT / d).rglob("*.c")):
            text = p.read_text(encoding="utf-8", errors="replace")
            rel = p.relative_to(ROOT).as_posix()
            for m in re.finditer(r"@test\s+(" + TC_RE + r")\s*\n\s*\*\s*@verifies\s+([^\n*]+)", text):
                tc = m.group(1)
                if tc in tests:
                    errors.append(f"duplicate test case ID {tc} ({rel})")
                func = re.search(r"static void (\w+)\(void\)", text[m.end():m.end() + 300])
                title = re.search(r'"' + tc + r' ([^"]+)"', text)
                tests[tc] = {"id": tc, "title": title.group(1) if title else "", "level": level, "method": "T",
                             "verifies": re.findall(ID_RE, m.group(2)), "file": rel,
                             "function": func.group(1) if func else "", "procedure": [f"automated: {rel}::{func.group(1) if func else ''}"],
                             "result_source": "junit"}
    return tests, errors


def load_activities(tests: dict) -> list[str]:
    errors = []
    doc = yaml.safe_load((ROOT / "requirements" / "verification.yaml").read_text(encoding="utf-8"))
    for a in doc["activities"]:
        if a["id"] in tests:
            errors.append(f"duplicate test case ID {a['id']} (verification.yaml)")
        a["result_source"] = a.get("result", {})
        tests[a["id"]] = a
    return errors


def junit_results() -> dict[str, str]:
    res = {}
    for p in sorted((ROOT / "reports" / "tests").glob("*.xml")):
        for tc in ET.parse(p).getroot().iter("testcase"):
            m = re.match(TC_RE, tc.get("name", ""))
            if m:
                res[m.group(0)] = "FAIL" if tc.find("failure") is not None or tc.find("error") is not None else "PASS"
    return res


def json_results() -> dict[str, dict]:
    res: dict[str, dict] = {}
    doc = yaml.safe_load((ROOT / "requirements" / "verification.yaml").read_text(encoding="utf-8"))
    files = sorted({a["result"]["file"] for a in doc.get("activities", [])
                    if isinstance(a.get("result"), dict) and "file" in a["result"]})
    for p in (ROOT / f for f in files):
        if p.exists():
            doc = json.loads(p.read_text(encoding="utf-8"))
            for tc, r in doc.get("results", {}).items():
                res[tc] = {"status": r["status"], "evidence": p.relative_to(ROOT).as_posix(), "date": doc.get("date", "")}
    return res


def check_results() -> dict[str, str]:
    p = ROOT / "reports" / "ci" / "checks.json"
    return json.loads(p.read_text(encoding="utf-8")) if p.exists() else {}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--strict", action="store_true")
    args = ap.parse_args()

    reqs, errors = load_requirements()
    impl = scan_implementation()
    tests, e2 = scan_tests()
    errors += e2 + load_activities(tests)
    junit, jres, checks = junit_results(), json_results(), check_results()
    warnings: list[str] = []

    # results per test case
    for tc, t in tests.items():
        src = t.get("result_source")
        if src == "junit":
            t["status"] = junit.get(tc, "NOT RUN")
            t["evidence"] = "reports/tests/*.xml" if tc in junit else ""
        elif isinstance(src, dict) and "check" in src:
            t["status"] = checks.get(src["check"], {}).get("status", "NOT RUN")
            t["evidence"] = "reports/ci/checks.json" if src["check"] in checks else ""
        else:
            r = jres.get(tc)
            t["status"] = r["status"] if r else ("NOT RUN" if t["level"] != "HW_FUNCTIONAL" else "NOT RUN")
            t["evidence"] = r["evidence"] if r else ""
        if not t.get("verifies"):
            errors.append(f"{tc}: test case without requirement reference")
        for rid in t.get("verifies", []):
            if rid not in reqs:
                errors.append(f"{tc}: references unknown requirement {rid}")
    for tc in set(junit) | set(jres):
        if tc not in tests:
            errors.append(f"result for unknown test case {tc}")

    # requirement links
    verified_by: dict[str, list[str]] = defaultdict(list)
    for tc, t in tests.items():
        for rid in t.get("verifies", []):
            verified_by[rid].append(tc)
    for rid in impl:
        if rid not in reqs:
            errors.append(f"@requirement tag references unknown requirement {rid}")
    rows = []
    for rid, r in sorted(reqs.items()):
        if r["parent"] and r["parent"] not in reqs:
            errors.append(f"{rid}: invalid parent {r['parent']}")
        if rid.startswith("AIEB-LLR") and not r["parent"]:
            errors.append(f"{rid}: low-level requirement without parent")
        for f in r["implementation"]:
            if not (ROOT / f).exists():
                errors.append(f"{rid}: implementation file missing: {f}")
        refs = sorted(impl.get(rid, set())) + [f"{f}:(file)" for f in r["implementation"]]
        if not refs and r["method"] in ("T", "A") and not rid.startswith("AIEB-FPGA"):
            errors.append(f"{rid}: no implementation reference")
        tcs = sorted(verified_by.get(rid, []))
        if not tcs:
            errors.append(f"{rid}: no verification activity")
        sts = [tests[tc]["status"] for tc in tcs]
        if any(s == "FAIL" for s in sts):
            vstat = "FAILED"
        elif any(s == "PASS" for s in sts):
            vstat = "VERIFIED" if all(s == "PASS" for s in sts) else "VERIFIED (PARTIAL)"
        else:
            vstat = "NOT VERIFIED"
        children = sorted(c for c, x in reqs.items() if x["parent"] == rid)
        rows.append({"requirement": rid, "document": r["doc"], "parent": r["parent"] or "", "children": children,
                     "category": r["category"], "origin": r["origin"], "method": r["method"], "text": r["text"],
                     "design": design_ref(rid, r), "implementation": refs, "test_cases": tcs,
                     "results": {tc: tests[tc]["status"] for tc in tcs}, "verification_status": vstat})

    OUT.mkdir(parents=True, exist_ok=True)
    write_outputs(rows, tests)
    n_fail_tc = sum(1 for t in tests.values() if t["status"] == "FAIL")
    summary = {
        "requirements": len(reqs), "by_document": {d: sum(1 for r in reqs.values() if r["doc"] == d) for d in sorted({r["doc"] for r in reqs.values()})},
        "test_cases": len(tests), "test_status": {s: sum(1 for t in tests.values() if t["status"] == s) for s in ("PASS", "FAIL", "NOT RUN", "INCOMPLETE")},
        "requirement_status": {s: sum(1 for r in rows if r["verification_status"] == s) for s in ("VERIFIED", "VERIFIED (PARTIAL)", "NOT VERIFIED", "FAILED")},
        "errors": errors, "warnings": warnings,
    }
    (OUT / "traceability.json").write_text(json.dumps({"summary": summary, "requirements": rows,
                                                        "test_cases": tests}, indent=2, default=list) + "\n", encoding="utf-8")
    for e in errors:
        print(f"TRACE ERROR: {e}")
    print(f"Requirements: {summary['by_document']}  total {len(reqs)}")
    print(f"Test cases: {len(tests)}  {summary['test_status']}")
    print(f"Requirement verification: {summary['requirement_status']}")
    ok = not errors and not (args.strict and n_fail_tc)
    print(f"Traceability check: {'PASS' if ok else 'FAIL'} ({len(errors)} error(s))")
    return 0 if ok else 1


def design_ref(rid: str, r: dict) -> str:
    """Design element (SDD / FRS section) that realises the requirement."""
    if rid.startswith("AIEB-LLR"):
        return "SDD 4 (low-level design)"
    if rid.startswith("AIEB-FPGA"):
        return "FRS 4 / SDD 5 (FPGA design)"
    if rid.startswith("AIEB-IF"):
        return "HSI / SDD 3.4 (port interface)"
    cat = r["category"]
    if "SPI" in cat:
        return "SDD 3.2.2 (SPI backend)"
    if "PL" in cat:
        return "SDD 3.2.3 (PL backend)"
    if "RS-422" in cat or rid >= "AIEB-SW-REQ-0100" and rid < "AIEB-SW-REQ-0130":
        return "SDD 3.3 (RS-422 module)"
    if rid >= "AIEB-SW-REQ-0130":
        return "SDD 3.5 (utilities)"
    if rid < "AIEB-SW-REQ-0010":
        return "SDD 3.1 (HAL core)"
    return "SDD 3.2.1 (ARINC 429 front end)"


def write_outputs(rows: list[dict], tests: dict) -> None:
    hdr = ["Requirement ID", "Parent", "Description", "Design reference", "Implementation reference",
           "Source file", "Function or HDL module", "Test Case ID", "Verification method",
           "Verification result", "Verification status"]
    with (OUT / "TRACEABILITY_MATRIX.csv").open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(hdr)
        for r in rows:
            files = sorted({i.split(":")[0] for i in r["implementation"]})
            funcs = sorted({i.split(":")[1] for i in r["implementation"]})
            w.writerow([r["requirement"], r["parent"], r["text"], r["design"], "; ".join(r["implementation"]),
                        "; ".join(files), "; ".join(funcs), "; ".join(r["test_cases"]), r["method"],
                        "; ".join(f"{k}={v}" for k, v in r["results"].items()), r["verification_status"]])
    md = ["# Traceability Matrix", "",
          "Generated by `scripts/trace.py` from `requirements/*.yaml`, the source tags and the test results. Do not edit.", "",
          "| Requirement | Parent | Method | Implementation | Test cases (result) | Status |", "|---|---|---|---|---|---|"]
    for r in rows:
        impl = "<br>".join(i.replace("|", "/") for i in r["implementation"][:4]) + (" ..." if len(r["implementation"]) > 4 else "")
        tcs = "<br>".join(f"{k} ({v})" for k, v in r["results"].items())
        md.append(f"| {r['requirement']} | {r['parent']} | {r['method']} | {impl} | {tcs} | {r['verification_status']} |")
    md += ["", "## Test cases", "", "| Test case | Level | Verifies | Result | Evidence |", "|---|---|---|---|---|"]
    for tc, t in sorted(tests.items()):
        md.append(f"| {tc} | {t['level']} | {', '.join(t['verifies'])} | {t['status']} | {t.get('evidence', '')} |")
    (OUT / "TRACEABILITY_MATRIX.md").write_text("\n".join(md) + "\n", encoding="utf-8")


if __name__ == "__main__":
    sys.exit(main())
