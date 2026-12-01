"""
Ballard USB 429 self verification (no external wiring used).

  1. Device information (card number, product, serial number, channels)
  2. BTICard_CardTest levels 0..3 (I/O, memory, communication process, encoders/decoders)
  3. Internal self-test bus loopback: each transmit channel -> all receive channels, at 100 and
     12.5 kbit/s, words built with the a429 library; every word must arrive unchanged and
     without errors on every receiver
  4. Error detection: the transmitter injects parity errors; every receiver must flag them

The self-test bus is internal to the device; the external lines stay idle, so this test can run
while the adapter is connected to the AIEB.

Usage:  python tools/ballard/ballard_selftest.py [--card 0]
Exit code 0 = all checks passed.
"""
import argparse
import sys

from btidriver import DriverError, bticard

import a429
from ballard import Ballard

# Test words (wire order): distinct labels, SDI, data patterns, SSM; odd parity
WORDS = [
    a429.make(0o001, 0, 0x00000, 0),
    a429.make(0o201, 1, 0x7FFFF, 3),
    a429.make(0o377, 2, 0x55555, 1),
    a429.make(0o310, 3, 0x2AAAA, 2),
    a429.make(0o206, 0, 0x12345, 3),
    a429.make(0o102, 1, 0x6DB6D, 0),
    a429.make(0o017, 2, 0x00001, 3),
    a429.make(0o360, 3, 0x40000, 1),
]


class Report:
    def __init__(self):
        self.failures = 0

    def check(self, cond: bool, text: str) -> bool:
        print(("  [PASS] " if cond else "  [FAIL] ") + text)
        if not cond:
            self.failures += 1
        return cond

    def info(self, text: str) -> None:
        print("         " + text)


def loopback(dev: Ballard, rep: Report, tx: int, rxs: list, high: bool) -> None:
    speed = "100 kbit/s" if high else "12.5 kbit/s"
    dev.reset()
    dev.config_tx(tx, high_speed=high, selftest=True)
    for ch in rxs:
        dev.config_rx(ch, high_speed=None, selftest=True)
    dev.schedule(tx, WORDS, interval_ms=20 if high else 60)
    dev.start()
    recs = dev.capture(0.6 if high else 1.5)
    dev.stop()
    expected = set(WORDS)
    for ch in rxs:
        got = [r for r in recs if r.channel == ch]
        words = {r.word for r in got}
        missing = expected - words
        unexpected = words - expected
        errors = [r for r in got if r.error]
        wrong_speed = [r for r in got if r.high_speed != high]
        ok = rep.check(len(got) > 0 and not missing and not unexpected and not errors and not wrong_speed,
                       f"self-test bus CH{tx} -> CH{ch} @ {speed}: {len(got)} words, "
                       f"{len(expected) - len(missing)}/{len(expected)} labels, {len(errors)} errors")
        if not ok:
            for w in sorted(missing):
                rep.info("missing    " + a429.describe(w))
            for w in sorted(unexpected):
                rep.info("unexpected " + a429.describe(w))
            for r in errors[:3]:
                rep.info(f"error ({r.error_text()}) " + a429.describe(r.word))


def parity_injection(dev: Ballard, rep: Report, tx: int, rxs: list) -> None:
    dev.reset()
    dev.config_tx(tx, high_speed=True, selftest=True, parity_error=True)
    for ch in rxs:
        dev.config_rx(ch, high_speed=None, selftest=True)
    dev.schedule(tx, WORDS[:2], interval_ms=20)
    dev.start()
    recs = dev.capture(0.4)
    dev.stop()
    for ch in rxs:
        got = [r for r in recs if r.channel == ch]
        flagged = [r for r in got if r.activity & 0x0010]   # MSGACT429_PAR
        rep.check(len(got) > 0 and len(flagged) == len(got),
                  f"parity error injection CH{tx} -> CH{ch}: {len(flagged)}/{len(got)} words flagged")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    ap.add_argument("--card", type=int, default=0, help="Ballard card number (default 0)")
    args = ap.parse_args()
    rep = Report()

    print("== a429 helper library ==")
    try:
        a429.self_test()
        rep.check(True, "a429.py unit checks (mirror of lib_test_a429_word)")
    except AssertionError as e:
        rep.check(False, f"a429.py unit checks: {e}")

    try:
        dev = Ballard(args.card)
    except DriverError as e:
        print(f"Cannot open Ballard card {args.card}: {e}")
        return 1
    with dev:
        info = dev.info()
        print(f"\n== Device ==\n  card {args.card}: {info['type']} {info['product']}, S/N {info['serial']}, "
              f"429 RX {info['rx']}, TX {info['tx']}")
        rep.check(bool(info["rx"]) and bool(info["tx"]), "ARINC 429 receive and transmit channels present")

        print("\n== BTICard_CardTest ==")
        for level, name in ((bticard.TEST_LEVEL_0, "I/O interface"), (bticard.TEST_LEVEL_1, "memory"),
                            (bticard.TEST_LEVEL_2, "communication process"),
                            (bticard.TEST_LEVEL_3, "encoders/decoders")):
            try:
                dev.card_test(level)
                rep.check(True, f"level {level}: {name}")
            except DriverError as e:
                rep.check(False, f"level {level}: {name}: {e}")

        print("\n== Internal self-test bus loopback ==")
        for tx in info["tx"]:
            for high in (True, False):
                loopback(dev, rep, tx, info["rx"], high)

        print("\n== Error detection ==")
        parity_injection(dev, rep, info["tx"][0], info["rx"])
        dev.reset()

    print(f"\n== SUMMARY: {'PASSED' if rep.failures == 0 else 'FAILED'} ({rep.failures} failure(s)) ==")
    return 0 if rep.failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
