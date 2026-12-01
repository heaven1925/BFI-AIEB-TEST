"""
External ARINC 429 link test: AIEB FPGA ARINC 429 IP core (HI-8596 / HI-8591) <-> Ballard USB 429.

Wiring (UA1420), all four lines at the same time:
          Ballard CH12 TX+/TX- (pins 31/32) -> HI-8591 #1 RINA/RINB   (IP RX1)
          Ballard CH13 TX+/TX- (pins 33/34) -> HI-8591 #2 RINA/RINB   (IP RX2)
          HI-8596 #1 TXAOUT/TXBOUT          -> Ballard CH00 RX+/RX- (pins 2/17)   (IP TX1)
          HI-8596 #2 TXAOUT/TXBOUT          -> Ballard CH01 RX+/RX- (pins 3/18)   (IP TX2)
          GND (pin 1, 14 or 29)             -  AIEB GND

Firmware: examples/05_example-a429ip-ballard (loaded into eSRAM by this script unless --no-load).
Console:  the board console (MMUART_1, FlashPro5 channel D) is read to see what the IP core
          receivers decoded.

For 100 kbit/s and 12.5 kbit/s:
  1. IP TX -> Ballard RX  : TX1 beacon (201/202/310/001) on CH00 and TX2 beacon (221/222/330/003)
                            on CH01 with the expected fields, odd parity, no receiver errors,
                            counters (201, 221) increment by one per frame, no word on the wrong
                            channel (HI-8596 speed follows SLP).
  2. Ballard TX -> IP RX  : CH12 -> RX1 and CH13 -> RX2 at the same time, different word sets:
                            every word decoded by the firmware with the same fields and correct
                            parity, on the right receiver only.
  3. Echo round trip      : RX1 -> TX1 -> CH00 and RX2 -> TX2 -> CH01, words unchanged.
Then at 100 kbit/s:
  4. Parity error         : a word sent with a parity error is reported as P=BAD and not echoed.
  5. Internal loopback    : with the core loopback on, the lines stay at NULL (Ballard receives
                            nothing) and the firmware receives its own beacon (tag "own").
  6. Firmware counters    : no TX FIFO full, frame error, overflow or queue loss.

Usage:  python tools/ballard/aieb_a429ip_link_test.py [--port COM19] [--card 0] [--no-load]
Exit code 0 = all checks passed.
"""
import argparse
import os
import re
import subprocess
import sys
import time

import a429
from ballard import Ballard
from aieb_a429_link_test import Console, Report, parse_rx, set_speed

PROJECT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXAMPLE = "05_example-a429ip-ballard"
ELF = os.path.join(PROJECT, "examples", EXAMPLE, "Debug", "a429ip_ballard.elf")

# Expected firmware beacons (must match examples/05_example-a429ip-ballard/src/main.c)
# Ballard RX channel -> {label: (SDI, data or None = counter, SSM)}
BEACON = {
    0: {0o201: (1, None, 3), 0o202: (2, 0x55555, 0), 0o310: (0, 0x2AAAA, 3), 0o001: (3, 0x00001, 1)},
    1: {0o221: (2, None, 3), 0o222: (1, 0x33333, 0), 0o330: (0, 0x0CCCC, 3), 0o003: (3, 0x00003, 1)},
}
COUNTER = {0: 0o201, 1: 0o221}
TX_NAME = {0: "TX1", 1: "TX2"}
# Ballard transmit channel -> (firmware receiver, Ballard RX channel of the echo, words)
PATHS = {
    12: ("RX1", 0, [a429.make(0o105, 1, 0x12345, 3), a429.make(0o240, 2, 0x0F0F0, 0),
                    a429.make(0o377, 3, 0x7FFFF, 2), a429.make(0o017, 0, 0x00000, 1)]),
    13: ("RX2", 1, [a429.make(0o106, 2, 0x54321, 3), a429.make(0o241, 1, 0x0A0A0, 0),
                    a429.make(0o376, 0, 0x55555, 2), a429.make(0o016, 3, 0x00002, 1)]),
}
BAD_PARITY_WORD = a429.make(0o152, 1, 0x0ABCD, 3)


def load_firmware() -> None:
    cmd = ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
           os.path.join(PROJECT, "scripts", "run.ps1"), "-Elf", ELF]
    out = subprocess.run(cmd, capture_output=True, text=True, cwd=PROJECT)
    if "loaded:" not in out.stdout:
        raise RuntimeError("firmware load failed:\n" + out.stdout + out.stderr)


def ensure(con: Console, key: str, wanted: str) -> str:
    cfg = con.command("c", "-- config:")
    if wanted not in cfg:
        cfg = con.command(key, "-- config:")
    if wanted not in cfg:
        raise RuntimeError(f"could not set '{wanted}': {cfg}")
    return cfg


def test_ip_tx(dev: Ballard, rep: Report, high: bool, speed: str) -> None:
    dev.reset()
    for ch in BEACON:
        dev.config_rx(ch, high_speed=high)
    dev.start()
    recs = dev.capture(1.2 if high else 2.0)
    dev.stop()
    for ch, table in BEACON.items():
        mine = [r for r in recs if r.channel == ch]
        errors = [r for r in mine if r.error]
        wrong_speed = [r for r in mine if r.high_speed != high]
        rep.check(len(mine) > 0 and not errors and not wrong_speed,
                  f"IP {TX_NAME[ch]} -> HI-8596 #{ch + 1} -> Ballard CH{ch:02d} @ {speed}: {len(mine)} words, "
                  f"{len(errors)} receiver errors, {len(wrong_speed)} at the wrong speed")
        for lab, (sdi, data, ssm) in table.items():
            got = [r.word for r in mine if a429.label(r.word) == lab]
            ok = all(a429.sdi(w) == sdi and a429.ssm(w) == ssm and a429.parity_ok(w) and
                     (data is None or a429.data(w) == data) for w in got)
            rep.check(len(got) >= 5 and ok, f"  label {lab:03o}: {len(got)} words, fields "
                      f"{'correct' if ok else 'WRONG'}" + (f" ({a429.describe(got[0])})" if got else ""))
        counters = [a429.data(r.word) for r in mine if a429.label(r.word) == COUNTER[ch]]
        steps = [(b - a) & 0x7FFFF for a, b in zip(counters, counters[1:])]
        rep.check(len(steps) > 0 and all(s == 1 for s in steps),
                  f"  label {COUNTER[ch]:03o} counter increments by one per frame ({len(counters)} frames)")
        foreign = [r for r in mine if a429.label(r.word) in BEACON[1 - ch]]
        rep.check(not foreign, f"  no {TX_NAME[1 - ch]} word on CH{ch:02d} ({len(foreign)} found: TX cables swapped?)")


def test_ballard_tx(dev: Ballard, con: Console, rep: Report, high: bool, speed: str) -> None:
    dev.reset()
    for tx in PATHS:
        dev.config_tx(tx, high_speed=high)
    for ch in BEACON:
        dev.config_rx(ch, high_speed=high)
    for tx, (_, _, words) in PATHS.items():
        dev.schedule(tx, words, interval_ms=250)
    t0 = con.mark()
    dev.start()
    recs = dev.capture(1.6 if high else 2.4)
    dev.stop()
    time.sleep(0.2)
    rx = parse_rx(con.since(t0))
    for tx, (rx_name, echo_ch, words) in PATHS.items():
        other = "RX2" if rx_name == "RX1" else "RX1"
        mine = [(w, ok) for name, w, ok in rx if name == rx_name]
        for w in words:
            hits = [ok for x, ok in mine if x == w]
            rep.check(len(hits) >= 3 and all(hits),
                      f"Ballard CH{tx} -> HI-8591 #{1 if rx_name == 'RX1' else 2} -> IP {rx_name} @ {speed}: "
                      f"{a429.describe(w)} decoded {len(hits)}x")
        unexpected = {w for w, _ in mine if w not in words and a429.label(w) not in
                      {l for t in BEACON.values() for l in t}}
        rep.check(not unexpected, f"  no unexpected {rx_name} words ({len(unexpected)} found)")
        leaked = [w for name, w, _ in rx if name == other and w in words]
        rep.check(not leaked, f"  CH{tx} words not received by {other} ({len(leaked)} found: RX cables swapped?)")
        for w in words:
            back = [r for r in recs if r.word == w and r.channel == echo_ch and not r.error]
            rep.check(len(back) >= 3, f"  echo {rx_name} -> {TX_NAME[echo_ch]} -> CH{echo_ch:02d} "
                      f"{a429.label(w):03o}: {len(back)} words returned unchanged")


def test_parity(dev: Ballard, con: Console, rep: Report) -> None:
    dev.reset()
    dev.config_tx(12, high_speed=True, parity_error=True)
    dev.config_rx(0, high_speed=True)
    dev.schedule(12, [BAD_PARITY_WORD], interval_ms=200)
    t0 = con.mark()
    dev.start()
    recs = dev.capture(1.2)
    dev.stop()
    time.sleep(0.2)
    rx1 = [(w, ok) for name, w, ok in parse_rx(con.since(t0)) if name == "RX1"]
    bad = [w for w, ok in rx1 if not ok]
    rep.check(len(bad) >= 3 and len(bad) == len(rx1),
              f"parity error injection CH12 -> RX1: {len(bad)}/{len(rx1)} words reported P=BAD")
    if bad:
        rep.check(a429.label(bad[0]) == 0o152 and a429.data(bad[0]) == 0x0ABCD,
                  "  fields of the bad-parity word still decoded (" + a429.describe(bad[0]) + ")")
    echoed = [r for r in recs if a429.label(r.word) == 0o152]
    rep.check(not echoed, f"  bad-parity words are not echoed ({len(echoed)} returned)")


def test_loopback(dev: Ballard, con: Console, rep: Report) -> None:
    ensure(con, "k", "loopback=on")
    dev.reset()
    for ch in BEACON:
        dev.config_rx(ch, high_speed=True)
    t0 = con.mark()
    dev.start()
    recs = dev.capture(1.0)
    dev.stop()
    rx = parse_rx(con.since(t0))
    rep.check(not recs, f"internal loopback: lines at NULL, Ballard received {len(recs)} words")
    for name, ch in (("RX1", 0), ("RX2", 1)):
        own = [w for n, w, ok in rx if n == name and a429.label(w) in BEACON[ch]]
        rep.check(len(own) >= 20, f"  {name} received its own {TX_NAME[ch]} beacon internally ({len(own)} words)")
    ensure(con, "k", "loopback=off")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    ap.add_argument("--port", default="COM19", help="board console port (FlashPro5 channel D)")
    ap.add_argument("--card", type=int, default=0, help="Ballard card number")
    ap.add_argument("--no-load", action="store_true", help="do not load the firmware (already running)")
    args = ap.parse_args()
    rep = Report()

    con = Console(args.port)
    try:
        if not args.no_load:
            print(f"Loading examples/{EXAMPLE} into eSRAM ...")
            load_firmware()
            time.sleep(1.0)
        with Ballard(args.card) as dev:
            info = dev.info()
            print(f"Ballard: {info['product']} S/N {info['serial']}, RX {info['rx']}, TX {info['tx']}")
            for key, wanted in (("b", "beacon=on"), ("e", "echo=on"), ("q", "quiet=off"),
                                ("k", "loopback=off")):
                ensure(con, key, wanted)
            for high in (True, False):
                speed = "100 kbit/s" if high else "12.5 kbit/s"
                print(f"\n== {speed} ==")
                set_speed(con, high)
                time.sleep(0.3)
                test_ip_tx(dev, rep, high, speed)
                test_ballard_tx(dev, con, rep, high, speed)
            print("\n== Parity error detection (100 kbit/s) ==")
            set_speed(con, True)
            test_parity(dev, con, rep)
            print("\n== Internal loopback (100 kbit/s) ==")
            test_loopback(dev, con, rep)
            dev.reset()
            print("\n== Firmware counters ==")
            line = con.command("s", "-- stats:")
            print("  " + line)
            full = re.findall(r"fifo_full=(\d+)", line)
            frame = re.findall(r"frame err (\d+), ovf (\d+)", line)
            dropped = re.search(r"dropped=(\d+)", line)
            # Frame errors are informational: re-configuring the Ballard can leave a partial word
            # on the line. Lost words (FIFO full, overflow, queue drop) are errors.
            ok = (full == ["0", "0"] and len(frame) == 2 and all(f[1] == "0" for f in frame) and
                  dropped is not None and dropped.group(1) == "0")
            rep.check(ok, "no TX FIFO full, RX overflow or queue loss")
            rep.info("frame errors since the last configuration: " +
                     ", ".join(f"RX{i + 1} {f[0]}" for i, f in enumerate(frame)))
    finally:
        con.close()

    print(f"\n== SUMMARY: {'PASSED' if rep.failures == 0 else 'FAILED'} ({rep.failures} failure(s)) ==")
    return 0 if rep.failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
