#!/usr/bin/env python3
"""
Pin haritasi denetimi.

  --doc <docx>     CSV'yi AIEB pin secim belgesindeki (5001-K-AIEB-ConnectorPinSelection) tablolarla
                   karsilastirir: paket pini, konnektor pini ve yon (Eval -> AIEB = OUT).
  --report <rpt>   CSV'yi Libero'nun yerlesim sonrasi pin raporuyla (*_pinrpt_name.rpt) karsilastirir:
                   pin, bank, I/O standardi, yon, pull, sabitlenmis (fixed) olma.

Cikis kodu 0 = tum denetimler gecti. Yalnizca standart kutuphane kullanir.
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


# ---------------------------------------------------------------- belge (docx)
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
    # Belgedeki tum "Eval Board Signal | Pin | Net | Con | Direction ..." satirlarini topla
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
            print(f"  [HATA] {r['port']}: belgede '{sig}' satiri yok")
            errors += 1
            continue
        want_dir = "OUT" if d["dir"].startswith("Eval") else "IN"
        problems = []
        if d["pin"] != r["pin"]:
            problems.append(f"pin belge={d['pin']} csv={r['pin']}")
        if d["con"] != r["connector"]:
            problems.append(f"konnektor belge={d['con']} csv={r['connector']}")
        if want_dir != r["dir"]:
            problems.append(f"yon belge={d['dir']} csv={r['dir']}")
        if problems:
            print(f"  [HATA] {r['port']} ({sig}): " + "; ".join(problems))
            errors += 1
        else:
            print(f"  [OK]   {r['port']:<20} {r['pin']:<5} {r['connector']:<6} {r['dir']:<3}  = belge: {sig}")
    print(f"Belge denetimi: {checked} satir, {errors} hata")
    return errors


# ---------------------------------------------------------------- Libero pin raporu
def parse_report(path):
    lines = open(path, encoding="utf-8", errors="replace").read().splitlines()
    hi = next(i for i, l in enumerate(lines) if l.startswith("Port") and "|" in l)
    header = lines[hi]
    # Sutun baslangiclari: satir basi ve her '|' sonrasi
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
            print(f"  [HATA] {r['port']}: pin raporunda yok")
            errors += 1
            continue
        problems = []
        if p.get("Pin") != r["pin"]:
            problems.append(f"pin {p.get('Pin')} (beklenen {r['pin']})")
        bank = p.get("Bank", "")
        if bank.replace(" ", "") != f"Bank{r['bank']}":
            problems.append(f"bank {bank} (beklenen Bank{r['bank']})")
        if p.get("I/O Std") != r["iostd"]:
            problems.append(f"I/O std {p.get('I/O Std')} (beklenen {r['iostd']})")
        want_dir = "Output" if r["dir"] == "OUT" else "Input"
        if p.get("Direction") != want_dir:
            problems.append(f"yon {p.get('Direction')} (beklenen {want_dir})")
        if r["dir"] == "IN":
            pull = p.get("Resistor Pull", "")
            if pull.lower() != r["res_pull"].lower():
                problems.append(f"pull {pull} (beklenen {r['res_pull']})")
        if p.get("Fixed") not in ("Yes", "Fixed"):
            problems.append(f"sabit degil ({p.get('Fixed')})")
        func = p.get("Function", "")
        if problems:
            print(f"  [HATA] {r['port']}: " + "; ".join(problems))
            errors += 1
        else:
            print(f"  [OK]   {r['port']:<20} {r['pin']:<5} {bank:<6} {p.get('I/O Std'):<9} {want_dir:<6} {func}")
    known = {r["port"] for r in rows} | {"DEVRST_N", "MMUART_1_TXD", "MMUART_1_RXD"}
    extra = sorted(set(rpt) - known)
    for e in extra:
        print(f"  [BILGI] raporda CSV disi port: {e} -> {rpt[e].get('Pin')} {rpt[e].get('Function')}")
    for e in ("MMUART_1_TXD", "MMUART_1_RXD", "DEVRST_N"):
        if e in rpt:
            print(f"  [BILGI] {e:<20} {rpt[e].get('Pin'):<5} {rpt[e].get('Function')}")
    print(f"Pin raporu denetimi: {len(rows)} port, {errors} hata")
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
        ap.error("--doc ya da --report verin")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
