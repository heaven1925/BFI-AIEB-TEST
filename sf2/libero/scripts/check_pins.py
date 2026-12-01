#!/usr/bin/env python3
"""
Pin map check.

  --doc <docx>     Compares the CSV with the tables of the AIEB pin selection document
                   (5001-K-AIEB-ConnectorPinSelection): package pin, connector pin and direction
                   (Eval -> AIEB = OUT).
  --report <rpt>   Compares the CSV with Libero's post-layout pin report (*_pinrpt_name.rpt):
                   pin, bank, I/O standard, direction, pull, fixed placement.

Exit code 0 = all checks passed. Uses the standard library only.
"""
import argparse
import csv
import re
import sys
import zipfile

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")


def load_csv(path):
    with open(path, encoding="utf-8") as f:
        return list(csv.DictReader(f))


# ---------------------------------------------------------------- document (docx)
def doc_tables(path):
    x = zipfile.ZipFile(path).read("word/document.xml").decode("utf-8")
    text = lambda s: "".join(re.findall(r"<w:t[^>]*>([^<]*)</w:t>", s)).strip()
    tables = []
    for tbl in re.findall(r"<w:tbl>.*?</w:tbl>", x, flags=re.S):
        rows = []
        for row in re.findall(r"<w:tr[ >].*?</w:tr>", tbl, flags=re.S):
            rows.append([text(c) for c in re.findall(r"<w:tc>.*?</w:tc>", row, flags=re.S)])
        tables.append(rows)
    return tables


def check_doc(rows, path):
    # Collect all "Eval Board Signal | Pin | Net | Con | Direction ..." rows of the document
    doc = {}
    for t in doc_tables(path):
        if not t or len(t[0]) < 5 or t[0][0] != "Eval Board Signal":
            continue
        for r in t[1:]:
            sig, pin, net, con, direction = r[:5]
            if pin:
                doc[sig] = {"pin": pin, "net": net, "con": con, "dir": direction}
    errors = 0
    checked = 0
    for r in rows:
        sig = r["doc_signal"]
        if not sig:
            continue
        checked += 1
        d = doc.get(sig)
        if d is None:
            print(f"  [ERROR] {r['port']}: no '{sig}' row in the document")
            errors += 1
            continue
        want_dir = "OUT" if d["dir"].startswith("Eval") else "IN"
        problems = []
        if d["pin"] != r["pin"]:
            problems.append(f"pin doc={d['pin']} csv={r['pin']}")
        if d["con"] != r["connector"]:
            problems.append(f"connector doc={d['con']} csv={r['connector']}")
        if want_dir != r["dir"]:
            problems.append(f"direction doc={d['dir']} csv={r['dir']}")
        if problems:
            print(f"  [ERROR] {r['port']} ({sig}): " + "; ".join(problems))
            errors += 1
        else:
            print(f"  [OK]   {r['port']:<20} {r['pin']:<5} {r['connector']:<6} {r['dir']:<3}  = doc: {sig}")
    print(f"Document check: {checked} rows, {errors} errors")
    return errors


# ---------------------------------------------------------------- Libero pin report
def parse_report(path):
    lines = open(path, encoding="utf-8", errors="replace").read().splitlines()
    hi = next(i for i, l in enumerate(lines) if l.startswith("Port") and "|" in l)
    header = lines[hi]
    # Column starts: line start and after every '|'
    starts = [0] + [m.end() for m in re.finditer(r"\|", header)]
    names = [h.strip() for h in header.split("|")]
    result = {}
    for l in lines[hi + 1:]:
        if not l.strip() or set(l.strip()) <= set("-|"):
            continue
        cells = []
        for k, s in enumerate(starts[: len(names)]):
            e = starts[k + 1] - 1 if k + 1 < len(starts) else len(l)
            cells.append(l[s:e].strip() if s < len(l) else "")
        d = dict(zip(names, cells))
        if d.get("Port"):
            result[d["Port"]] = d
    return result


def check_report(rows, path):
    rpt = parse_report(path)
    errors = 0
    for r in rows:
        p = rpt.get(r["port"])
        if p is None:
            print(f"  [ERROR] {r['port']}: not in the pin report")
            errors += 1
            continue
        problems = []
        if p.get("Pin") != r["pin"]:
            problems.append(f"pin {p.get('Pin')} (expected {r['pin']})")
        bank = p.get("Bank", "")
        if bank.replace(" ", "") != f"Bank{r['bank']}":
            problems.append(f"bank {bank} (expected Bank{r['bank']})")
        if p.get("I/O Std") != r["iostd"]:
            problems.append(f"I/O std {p.get('I/O Std')} (expected {r['iostd']})")
        want_dir = "Output" if r["dir"] == "OUT" else "Input"
        if p.get("Direction") != want_dir:
            problems.append(f"direction {p.get('Direction')} (expected {want_dir})")
        if r["dir"] == "IN":
            pull = p.get("Resistor Pull", "")
            if pull.lower() != r["res_pull"].lower():
                problems.append(f"pull {pull} (expected {r['res_pull']})")
        if p.get("Fixed") not in ("Yes", "Fixed"):
            problems.append(f"not fixed ({p.get('Fixed')})")
        func = p.get("Function", "")
        if problems:
            print(f"  [ERROR] {r['port']}: " + "; ".join(problems))
            errors += 1
        else:
            print(f"  [OK]   {r['port']:<20} {r['pin']:<5} {bank:<6} {p.get('I/O Std'):<9} {want_dir:<6} {func}")
    known = {r["port"] for r in rows} | {"DEVRST_N", "MMUART_1_TXD", "MMUART_1_RXD"}
    extra = sorted(set(rpt) - known)
    for e in extra:
        print(f"  [INFO] port in report but not in CSV: {e} -> {rpt[e].get('Pin')} {rpt[e].get('Function')}")
    for e in ("MMUART_1_TXD", "MMUART_1_RXD", "DEVRST_N"):
        if e in rpt:
            print(f"  [INFO]  {e:<20} {rpt[e].get('Pin'):<5} {rpt[e].get('Function')}")
    print(f"Pin report check: {len(rows)} ports, {errors} errors")
    return errors


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    ap.add_argument("--csv", required=True)
    ap.add_argument("--doc")
    ap.add_argument("--report")
    a = ap.parse_args()
    rows = load_csv(a.csv)
    errors = 0
    if a.doc:
        errors += check_doc(rows, a.doc)
    if a.report:
        errors += check_report(rows, a.report)
    if not (a.doc or a.report):
        ap.error("pass --doc or --report")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
