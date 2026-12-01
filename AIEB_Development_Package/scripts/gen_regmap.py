#!/usr/bin/env python3
"""Generate the FPGA register map artefacts from fpga/regmap/aieb_fpga_regmap.yaml and check
them against the HDL and the Libero project script.

Outputs:
    config/generated/aieb_fpga_map.h          C definitions (addresses, IRQ lines, A429 IP registers)
    docs/requirements/generated/regmap.tex    LaTeX register tables for the HSI

Checks (--check, used by CI):
    * generated files are up to date with the YAML
    * a429_apb.vhd: IP ID, block decode, register indices, bit positions, IRQ bit positions
    * a429_ip_aieb.vhd: instance generics (NUM_TX, NUM_RX, TX_AW, RX_AW, FILT, CLK_HZ)
    * create_project.tcl: APB slot of every block and the A429 IP interrupt line

Exit code 0 = consistent, 1 = mismatch or stale output.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[1]
YAML_PATH = ROOT / "fpga" / "regmap" / "aieb_fpga_regmap.yaml"
HDR_PATH = ROOT / "config" / "generated" / "aieb_fpga_map.h"
TEX_PATH = ROOT / "docs" / "requirements" / "generated" / "regmap.tex"
VHDL_CORE = ROOT / "fpga" / "rtl" / "a429_ipcore" / "a429_ipcore" / "hdl" / "a429_apb.vhd"
VHDL_WRAP = ROOT / "fpga" / "rtl" / "a429_ip_aieb.vhd"
TCL_PRJ = ROOT / "fpga" / "project" / "create_project.tcl"


def load() -> dict:
    return yaml.safe_load(YAML_PATH.read_text(encoding="utf-8"))


def mask(hi: int, lo: int) -> int:
    return ((1 << (hi - lo + 1)) - 1) << lo


def c_fields(prefix: str, reg: dict, out: list[str]) -> None:
    for f in reg.get("fields", []):
        hi, lo = f["bits"]
        name = f"{prefix}_{reg['name']}_{f['name']}"
        if hi == lo:
            out.append(f"#define {name:<36} (1u << {lo}u)   /* {f['desc']} */")
        else:
            out.append(f"#define {name + '_SHIFT':<36} {lo}u")
            out.append(f"#define {name + '_MASK':<36} 0x{mask(hi, lo):08X}u   /* {f['desc']} */")


def gen_header(m: dict) -> str:
    fab = m["fabric"]
    ip = m["a429ip"]
    o: list[str] = []
    o.append("/*")
    o.append(" * AIEB FPGA register map. GENERATED FILE - DO NOT EDIT.")
    o.append(" * Source: fpga/regmap/aieb_fpga_regmap.yaml  Generator: scripts/gen_regmap.py")
    o.append(f" * Register map version {m['document']['version']}.")
    o.append(" */")
    o.append("#ifndef AIEB_FPGA_MAP_H")
    o.append("#define AIEB_FPGA_MAP_H")
    o.append("")
    o.append(f"#define AIEB_FPGA_REGMAP_VERSION \"{m['document']['version']}\"")
    o.append(f"#define AIEB_FPGA_PCLK_HZ                    {fab['pclk_hz']}u   /* {fab['apb_bus']} */")
    o.append("")
    o.append("/* ---- FIC_0 APB slots (byte base addresses) */")
    for s in fab["slots"]:
        o.append(f"#define AIEB_FPGA_{s['block'] + '_BASE':<32} 0x{s['base']:08X}u   /* slot {s['slot']}: {s['core']} */")
    o.append("")
    o.append("/* ---- Fabric interrupt lines: MSS_INT_F2M[n] -> FabricIrq<n> */")
    for s in fab["slots"]:
        for key, suffix in (("irq_rx", "RX"), ("irq_tx", "TX"), ("irq", "")):
            if key in s:
                name = f"AIEB_FPGA_IRQ_{s['block']}" + (f"_{suffix}" if suffix else "")
                o.append(f"#define {name:<36} {s[key]}u")
    o.append("")
    o.append("/* ---- ARINC 429 IP core (entity a429_apb) */")
    o.append(f"#define A429IP_ID_VALUE                      0x{ip['id_value']:08X}u")
    o.append(f"#define A429IP_WINDOW_BYTES                  {ip['window_bytes']}u")
    o.append(f"#define A429IP_MAX_CH                        {ip['max_channels']}u")
    inst = ip["instance"]
    o.append(f"#define A429IP_AIEB_NUM_TX                   {inst['num_tx']}u   /* AIEB instance (a429_ip_aieb.vhd) */")
    o.append(f"#define A429IP_AIEB_NUM_RX                   {inst['num_rx']}u")
    o.append("")
    o.append("/* Global registers (byte offsets) */")
    for r in ip["global"]:
        o.append(f"#define A429IP_REG_{r['name']:<25} 0x{r['offset']:03X}u   /* {r['access']}: {r['desc']} */")
    for r in ip["global"]:
        c_fields("A429IP", r, o)
    for kind, key in (("TX", "tx_channel"), ("RX", "rx_channel")):
        blk = ip[key]
        o.append("")
        o.append(f"/* {kind} channel n: base + n * stride (byte offsets) */")
        o.append(f"#define A429IP_{kind}_BASE                       0x{blk['base']:03X}u")
        o.append(f"#define A429IP_{kind}_STRIDE                     0x{blk['stride']:03X}u")
        for r in blk["registers"]:
            o.append(f"#define A429IP_{kind}_{r['name']:<29} 0x{r['offset']:02X}u   /* {r['access']}: {r['desc']} */")
        for r in blk["registers"]:
            c_fields(f"A429IP_{kind}", r, o)
    o.append("#define A429IP_RX_LBL_COUNT                  8u")
    o.append("")
    o.append("/* IRQSTAT / IRQEN bits for channel n */")
    for b in ip["irq_bits"]:
        o.append(f"#define A429IP_IRQ_{b['name'] + '(n)':<24} (1u << ({b['first_bit']}u + (n)))   /* {b['desc']} */")
    o.append("")
    o.append("#endif /* AIEB_FPGA_MAP_H */")
    return "\n".join(o) + "\n"


def tex_escape(s: str) -> str:
    return (s.replace("\\", r"\textbackslash{}").replace("_", r"\_").replace("&", r"\&")
             .replace("%", r"\%").replace("#", r"\#").replace("^", r"\^{}"))


def gen_tex(m: dict) -> str:
    fab = m["fabric"]
    ip = m["a429ip"]
    o = ["% GENERATED FILE - DO NOT EDIT. Source: fpga/regmap/aieb_fpga_regmap.yaml",
         r"\subsection{FIC\_0 APB address map}",
         r"\begin{longtable}{@{}llll@{}}\toprule",
         r"Slot & Base address & Block & Core \\ \midrule"]
    for s in fab["slots"]:
        o.append(f"{s['slot']} & \\texttt{{0x{s['base']:08X}}} & {tex_escape(s['block'])} & {tex_escape(s['core'])} \\\\")
    o += [r"\bottomrule\end{longtable}", r"\subsection{Fabric interrupt lines}",
          r"\begin{longtable}{@{}lp{0.75\linewidth}@{}}\toprule", r"MSS\_INT\_F2M & Source \\ \midrule"]
    for i in fab["interrupts"]:
        o.append(f"{i['line']} & {tex_escape(i['source'])} \\\\")
    o += [r"\bottomrule\end{longtable}"]

    def table(title: str, base: str, regs: list[dict]) -> None:
        o.append(f"\\subsection{{{tex_escape(title)}}}")
        o.append(base)
        o.append(r"\begin{longtable}{@{}llllp{0.48\linewidth}@{}}\toprule")
        o.append(r"Offset & Register & Access & Reset & Fields / description \\ \midrule")
        for r in regs:
            reset = "--" if r.get("reset") is None else f"\\texttt{{0x{r['reset']:08X}}}"
            desc = tex_escape(r["desc"])
            for f in r.get("fields", []):
                hi, lo = f["bits"]
                bits = f"{hi}" if hi == lo else f"{hi}:{lo}"
                acc = f" ({f['access']})" if "access" in f else ""
                desc += f"\\newline [{bits}] {tex_escape(f['name'])}{acc}: {tex_escape(f['desc'])}"
            o.append(f"\\texttt{{+0x{r['offset']:03X}}} & {tex_escape(r['name'])} & {r['access']} & {reset} & {desc} \\\\")
        o.append(r"\bottomrule\end{longtable}")

    table("A429 IP global registers", f"Window: {ip['window_bytes']} bytes, ID = \\texttt{{0x{ip['id_value']:08X}}}.", ip["global"])
    for kind, key in (("transmitter", "tx_channel"), ("receiver", "rx_channel")):
        blk = ip[key]
        table(f"A429 IP {kind} channel registers",
              f"Channel n base address: \\texttt{{0x{blk['base']:03X}}} + n $\\times$ \\texttt{{0x{blk['stride']:02X}}}.",
              blk["registers"])
    o += [r"\subsection{A429 IP interrupt status bits}", r"\begin{longtable}{@{}llp{0.6\linewidth}@{}}\toprule",
          r"Bit & Name & Description \\ \midrule"]
    for b in ip["irq_bits"]:
        o.append(f"{b['first_bit']} + n & {tex_escape(b['name'])} & {tex_escape(b['desc'])} \\\\")
    o += [r"\bottomrule\end{longtable}"]
    return "\n".join(o) + "\n"


# ----------------------------------------------------------------------------- HDL checks
def check_hdl(m: dict) -> list[str]:
    errs: list[str] = []
    ip = m["a429ip"]
    v = VHDL_CORE.read_text(encoding="utf-8")

    def const(name: str) -> str | None:
        mm = re.search(rf"constant\s+{name}\s*:[^:]*:=\s*([^;]+);", v)
        return mm.group(1).strip() if mm else None

    idv = const("IP_ID")
    if idv is None or int(idv.strip('x"'), 16) != ip["id_value"]:
        errs.append(f"IP_ID in VHDL ({idv}) != YAML 0x{ip['id_value']:08X}")
    for blk, key in (("BLK_TX", "tx_channel"), ("BLK_RX", "rx_channel")):
        val = const(blk)
        if val is None or int(val.strip('"'), 2) << 8 != ip[key]["base"]:
            errs.append(f"{blk} decode ({val}) != YAML base 0x{ip[key]['base']:03X}")
    if not re.search(r"ch\s*<=\s*to_integer\(unsigned\(paddr\(7 downto 6\)\)\)", v) or ip["tx_channel"]["stride"] != 0x40:
        errs.append("channel decode is not paddr(7 downto 6) with stride 0x40")
    gmap = {"ID": "G_ID", "CTRL": "G_CTRL", "IRQSTAT": "G_IRQSTAT", "IRQEN": "G_IRQEN", "SCRATCH": "G_SCRATCH", "CFG": "G_CFG"}
    for r in ip["global"]:
        val = const(gmap[r["name"]])
        if val is None or int(val) * 4 != r["offset"]:
            errs.append(f"global {r['name']}: VHDL index {val} != offset 0x{r['offset']:03X}")
    cmap = {"CTRL": "R_CTRL", "STAT": "R_STAT", "DATA": "R_DATA", "GAP": "R_GAP", "LBL0": "R_LBL0"}
    for key in ("tx_channel", "rx_channel"):
        for r in ip[key]["registers"]:
            if r["name"] in cmap:
                val = const(cmap[r["name"]])
                if val is None or int(val) * 4 != r["offset"]:
                    errs.append(f"{key} {r['name']}: VHDL index {val} != offset 0x{r['offset']:02X}")
    lbl7 = next(r for r in ip["rx_channel"]["registers"] if r["name"] == "LBL7")
    if (int(const("R_LBL0")) + 7) * 4 != lbl7["offset"]:
        errs.append("LBL7 offset inconsistent with R_LBL0 + 7")
    # Control bit positions in the write process
    sig = {"tx_channel": {"EN": "tx_en", "HS": "tx_hs", "PAR": "tx_pgen", "CLR": "tx_clr", "HIZ": "tx_hiz"},
           "rx_channel": {"EN": "rx_en", "HS": "rx_hs", "PAR": "rx_pchk", "CLR": "rx_clr", "LFLT": "rx_lflt"}}
    for key, names in sig.items():
        ctrl = next(r for r in ip[key]["registers"] if r["name"] == "CTRL")
        for f in ctrl["fields"]:
            mm = re.search(rf"{names[f['name']]}\(i\)\s*<=\s*pwdata\((\d+)\)", v)
            if not mm or int(mm.group(1)) != f["bits"][0]:
                errs.append(f"{key} CTRL.{f['name']}: VHDL bit {mm.group(1) if mm else '?'} != YAML {f['bits'][0]}")
    # Status bit positions in the read process
    stat_sig = {"tx_channel": {"EMPTY": "tx_empty", "FULL": "tx_full", "BUSY": "tx_busy", "OVF": "tx_ovf"},
                "rx_channel": {"EMPTY": "rx_empty", "FULL": "rx_full", "OVF": "rx_ovf", "PERR": "rx_perr", "FERR": "rx_ferr"}}
    for key, names in stat_sig.items():
        stat = next(r for r in ip[key]["registers"] if r["name"] == "STAT")
        for f in stat["fields"]:
            if f["name"] == "COUNT":
                if not re.search(r"d\(31 downto 16\)\s*:=\s*std_logic_vector\(" + key[:2] + r"_cnt\(i\)\)", v):
                    errs.append(f"{key} STAT.COUNT is not d(31 downto 16)")
                continue
            mm = re.search(rf"d\((\d+)\)\s*:=\s*{names[f['name']]}\(i\);", v)
            if not mm or int(mm.group(1)) != f["bits"][0]:
                errs.append(f"{key} STAT.{f['name']}: VHDL bit {mm.group(1) if mm else '?'} != YAML {f['bits'][0]}")
    # IRQ bit positions
    irq = {"RX_DATA": r"irq_stat\(i\)\s*<=\s*not rx_empty", "RX_ERR": r"irq_stat\(8 \+ i\)",
           "TX_IDLE": r"irq_stat\(16 \+ i\)", "TX_OVF": r"irq_stat\(24 \+ i\)"}
    expected = {"RX_DATA": 0, "RX_ERR": 8, "TX_IDLE": 16, "TX_OVF": 24}
    for b in ip["irq_bits"]:
        if not re.search(irq[b["name"]], v) or expected[b["name"]] != b["first_bit"]:
            errs.append(f"IRQ bit {b['name']} first bit {b['first_bit']} not found in VHDL")
    if not re.search(r"G_CTRL\s*=>\s*loopback\s*<=\s*pwdata\(0\)", v):
        errs.append("CTRL.LOOPBACK is not pwdata(0)")
    # Wrapper generics
    w = VHDL_WRAP.read_text(encoding="utf-8")
    inst = ip["instance"]
    for g, key in (("CLK_HZ", "clk_hz"), ("NUM_TX", "num_tx"), ("NUM_RX", "num_rx"),
                   ("TX_AW", "tx_aw"), ("RX_AW", "rx_aw"), ("FILT", "filt_clocks")):
        mm = re.search(rf"{g}\s*=>\s*([\d_]+)", w)
        if not mm or int(mm.group(1).replace("_", "")) != inst[key]:
            errs.append(f"wrapper generic {g} ({mm.group(1) if mm else '?'}) != YAML {inst[key]}")
    if inst["clk_hz"] != m["fabric"]["pclk_hz"]:
        errs.append("A429 IP CLK_HZ differs from the fabric PCLK")
    return errs


def check_tcl(m: dict) -> list[str]:
    errs: list[str] = []
    t = TCL_PRJ.read_text(encoding="utf-8")
    for s in m["fabric"]["slots"]:
        tag = f"slot {s['slot']}:"
        line = next((ln for ln in t.splitlines() if tag in ln and "0x5000" in ln), None)
        addr = f"0x{s['base'] >> 16:04X}_{s['base'] & 0xFFFF:04X}"
        if line is None or addr not in line:
            errs.append(f"create_project.tcl: slot {s['slot']} at {addr} not documented/connected")
    if not re.search(r'"APB_0:APBmslave5"\s+"A429_IP:APB_bif"', t):
        errs.append("create_project.tcl: A429_IP is not on APBmslave5")
    for i, blk in ((0, "UART_RS422_2"), (1, "UART_RS422_3")):
        if f'"APB_0:APBmslave{i}" "{blk}:APB_bif"' not in t:
            errs.append(f"create_project.tcl: {blk} is not on APBmslave{i}")
    if not re.search(r'A429_IP:IRQ"\s+"\$I:MSS_INT_F2M\\\[4:4\\\]"', t):
        errs.append("create_project.tcl: A429_IP:IRQ is not connected to MSS_INT_F2M[4]")
    return errs


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true", help="verify instead of writing")
    args = ap.parse_args()
    m = load()
    outputs = {HDR_PATH: gen_header(m), TEX_PATH: gen_tex(m)}
    errs = check_hdl(m) + check_tcl(m)
    if args.check:
        for p, text in outputs.items():
            if not p.exists() or p.read_text(encoding="utf-8") != text:
                errs.append(f"stale generated file: {p.relative_to(ROOT).as_posix()} (run scripts/gen_regmap.py)")
    else:
        for p, text in outputs.items():
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(text, encoding="utf-8", newline="\n")
            print(f"generated {p.relative_to(ROOT).as_posix()}")
    for e in errs:
        print(f"REGMAP ERROR: {e}")
    print(f"Register map check: {'PASS' if not errs else 'FAIL'} ({len(errs)} error(s))")
    return 1 if errs else 0


if __name__ == "__main__":
    sys.exit(main())
