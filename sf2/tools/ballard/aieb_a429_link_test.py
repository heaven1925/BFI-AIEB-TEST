"""
External ARINC 429 link test: AIEB HI-3593 #N (--ic, default 1) <-> Ballard USB 429 (UA1420).

Wiring:   Ballard CH12 TX+/TX- (pins 31/32) -> HI-3593 #N RIN1A/RIN1B  (RX1)
          Ballard CH13 TX+/TX- (pins 33/34) -> HI-3593 #N RIN2A/RIN2B  (RX2)
          HI-3593 #N TXAOUT/TXBOUT          -> Ballard CH00 RX+/RX- (pins 2/17)
          The Ballard channels are the same for every HI-3593; only the AIEB end moves.
          GND (pin 1, 14 or 29)             -  AIEB GND

Firmware: the example of the selected IC (EXAMPLES below; loaded into eSRAM unless --no-load).
Console:  the board console (MMUART_1, FlashPro5 channel D) is read to see what the HI-3593
          receiver decoded.

For 100 kbit/s and 12.5 kbit/s:
  1. HI-3593 TX -> Ballard RX : the firmware beacon (labels 201/202/310/001) arrives with the
                                expected fields, odd parity, no receiver errors, the counter in
                                label 201 increments by one per frame.
  2. Ballard TX -> HI-3593 RX : CH12 -> RX1 and CH13 -> RX2, one at a time: every word sent by
                                the Ballard is decoded by the firmware with the same
                                label/SDI/data/SSM (lib/a429) and correct parity; the other
                                receiver stays silent.
  3. Echo round trip          : the words sent by the Ballard come back unchanged on CH00.
  4. Parity error detection   : a word sent with a parity error is reported as P=BAD and is not
                                echoed.
  5. Own-label echo guard     : a word carrying one of the firmware beacon labels is reported
                                with the tag "own" and is not echoed (no echo ping-pong).
Label bit order: labels 001/201/202/105/240 are not bit-symmetric, so a correct decode in both
directions proves that TFLIP=0 / RFLIP=0 matches the lib/a429 word convention.

Usage:  python tools/ballard/aieb_a429_link_test.py [--port COM19] [--card 0] [--no-load]
Exit code 0 = all checks passed.
"""
import argparse
import os
import re
import subprocess
import sys
import threading
import time

import serial

import a429
from ballard import Ballard

PROJECT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# Firmware example per HI-3593 (same application, different device)
EXAMPLES = {1: "02_example-a429-ic1-ballard", 2: "03_example-a429-ic2-ballard",
            3: "04_example-a429-ic3-ballard"}
IC = 1                                  # selected with --ic


def elf_path(ic: int) -> str:
    return os.path.join(PROJECT, "examples", EXAMPLES[ic], "Debug", f"a429_ic{ic}_ballard.elf")
BALLARD_TX, BALLARD_RX = 12, 0
BALLARD_TX_PATHS = ((12, "RX1", "RX2"), (13, "RX2", "RX1"))   # (channel, receiver, other)

# Expected firmware beacon (must match examples/02_example-a429-ic1-ballard/src/main.c)
BEACON = {
    0o201: (1, None, 3),          # label: (SDI, data or None = counter, SSM)
    0o202: (2, 0x55555, 0),
    0o310: (0, 0x2AAAA, 3),
    0o001: (3, 0x00001, 1),
}
# Words sent by the Ballard (wire order); labels differ from the beacon labels
TEST_WORDS = [
    a429.make(0o105, 1, 0x12345, 3),
    a429.make(0o240, 2, 0x0F0F0, 0),
    a429.make(0o377, 3, 0x7FFFF, 2),
    a429.make(0o017, 0, 0x00000, 1),
]
BAD_PARITY_WORD = a429.make(0o152, 1, 0x0ABCD, 3)
# Carries beacon label 202 with data the firmware beacon never sends
OWN_LABEL_WORD = a429.make(0o202, 1, 0x12121, 2)

LINE_RE = re.compile(r"^(RX[12]) W=([0-9A-F]{8}) L=([0-7]{3}) SDI=(\d) D=([0-9A-F]{5}) SSM=(\d) P=(ok|BAD)")


class Console:
    """Background reader of the board console; collects complete lines."""

    def __init__(self, port: str):
        self.sp = serial.Serial(port, 115200, timeout=0.05)
        self.lines = []
        self._lock = threading.Lock()
        self._run = True
        self._buf = b""
        self._t = threading.Thread(target=self._reader, daemon=True)
        self._t.start()

    def _reader(self):
        while self._run:
            data = self.sp.read(4096)
            if not data:
                continue
            self._buf += data
            while b"\n" in self._buf:
                line, self._buf = self._buf.split(b"\n", 1)
                text = line.decode(errors="replace").strip()
                if text:
                    with self._lock:
                        self.lines.append((time.monotonic(), text))

    def mark(self) -> float:
        return time.monotonic()

    def since(self, t0: float) -> list:
        with self._lock:
            return [s for t, s in self.lines if t >= t0]

    def command(self, key: str, expect: str, timeout: float = 2.0) -> str:
        t0 = self.mark()
        self.sp.write(key.encode())
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            for s in self.since(t0):
                if expect in s:
                    return s
            time.sleep(0.02)
        raise TimeoutError(f"no '{expect}' after key '{key}'")

    def close(self):
        self._run = False
        self._t.join(1)
        self.sp.close()


class Report:
    def __init__(self):
        self.failures = 0

    def check(self, cond: bool, text: str) -> bool:
        print(("  [PASS] " if cond else "  [FAIL] ") + text)
        self.failures += 0 if cond else 1
        return cond

    def info(self, text: str) -> None:
        print("         " + text)


def load_firmware() -> None:
    cmd = ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
           os.path.join(PROJECT, "scripts", "run.ps1"), "-Elf", elf_path(IC)]
    out = subprocess.run(cmd, capture_output=True, text=True, cwd=PROJECT)
    if "loaded:" not in out.stdout:
        raise RuntimeError("firmware load failed:\n" + out.stdout + out.stderr)


def parse_rx(lines: list) -> list:
    out = []
    for s in lines:
        m = LINE_RE.match(s)
        if m:
            out.append((m.group(1), int(m.group(2), 16), m.group(7) == "ok"))
    return out


def set_speed(con: Console, high: bool) -> None:
    line = con.command("h" if high else "l", "-- config:")
    if ("speed=high" if high else "speed=low") not in line:
        raise RuntimeError("unexpected config line: " + line)


def test_hi3593_tx(dev: Ballard, rep: Report, high: bool, speed: str) -> None:
    dev.reset()
    dev.config_rx(BALLARD_RX, high_speed=high)
    dev.start()
    recs = dev.capture(1.2 if high else 2.0)
    dev.stop()
    errors = [r for r in recs if r.error]
    wrong_speed = [r for r in recs if r.high_speed != high]
    rep.check(len(recs) > 0 and not errors and not wrong_speed,
              f"HI-3593 #{IC} TX -> Ballard CH{BALLARD_RX} @ {speed}: {len(recs)} words, {len(errors)} receiver errors")
    for lab, (sdi, data, ssm) in BEACON.items():
        got = [r.word for r in recs if a429.label(r.word) == lab]
        ok_fields = all(a429.sdi(w) == sdi and a429.ssm(w) == ssm and a429.parity_ok(w) and
                        (data is None or a429.data(w) == data) for w in got)
        rep.check(len(got) >= 5 and ok_fields, f"  beacon label {lab:03o}: {len(got)} words, fields "
                  f"{'correct' if ok_fields else 'WRONG'}" + (f" ({a429.describe(got[0])})" if got else ""))
    counters = [a429.data(r.word) for r in recs if a429.label(r.word) == 0o201]
    steps = [(b - a) & 0x7FFFF for a, b in zip(counters, counters[1:])]
    rep.check(len(steps) > 0 and all(s == 1 for s in steps),
              f"  label 201 counter increments by one per frame ({len(counters)} frames, no loss)")


def test_ballard_tx(dev: Ballard, con: Console, rep: Report, high: bool, speed: str,
                    tx_ch: int = BALLARD_TX, rx_name: str = "RX1", other: str = "RX2") -> None:
    dev.reset()
    dev.config_tx(tx_ch, high_speed=high)
    dev.config_rx(BALLARD_RX, high_speed=high)
    dev.schedule(tx_ch, TEST_WORDS, interval_ms=250)
    t0 = con.mark()
    dev.start()
    recs = dev.capture(1.6 if high else 2.4)
    dev.stop()
    time.sleep(0.2)
    rx = parse_rx(con.since(t0))
    rx_main = [(w, ok) for ch, w, ok in rx if ch == rx_name]
    rx_other = [w for ch, w, ok in rx if ch == other]
    for w in TEST_WORDS:
        hits = [ok for x, ok in rx_main if x == w]
        rep.check(len(hits) >= 3 and all(hits),
                  f"Ballard CH{tx_ch} -> HI-3593 #{IC} {rx_name} @ {speed}: {a429.describe(w)} decoded {len(hits)}x")
    unexpected = {w for w, _ in rx_main if w not in TEST_WORDS}
    rep.check(not unexpected, f"  no unexpected {rx_name} words ({len(unexpected)} found)")
    for w in sorted(unexpected)[:3]:
        rep.info("unexpected " + a429.describe(w))
    rep.check(not rx_other, f"  {other} silent while only CH{tx_ch} transmits ({len(rx_other)} words)")
    for w in TEST_WORDS:
        back = [r for r in recs if r.word == w and not r.error]
        rep.check(len(back) >= 3, f"  echo round trip {a429.label(w):03o}: {len(back)} words returned unchanged")


def test_parity(dev: Ballard, con: Console, rep: Report) -> None:
    dev.reset()
    dev.config_tx(BALLARD_TX, high_speed=True, parity_error=True)
    dev.config_rx(BALLARD_RX, high_speed=True)
    dev.schedule(BALLARD_TX, [BAD_PARITY_WORD], interval_ms=200)
    t0 = con.mark()
    dev.start()
    recs = dev.capture(1.2)
    dev.stop()
    time.sleep(0.2)
    rx1 = [(w, ok) for ch, w, ok in parse_rx(con.since(t0)) if ch == "RX1"]
    bad = [w for w, ok in rx1 if not ok]
    rep.check(len(bad) >= 3 and len(bad) == len(rx1),
              f"parity error injection: {len(bad)}/{len(rx1)} words reported P=BAD by the firmware")
    if bad:
        rep.check(a429.label(bad[0]) == 0o152 and a429.data(bad[0]) == 0x0ABCD,
                  "  fields of the bad-parity word still decoded (" + a429.describe(bad[0]) + ")")
    echoed = [r for r in recs if a429.label(r.word) == 0o152]
    rep.check(not echoed, f"  bad-parity words are not echoed ({len(echoed)} returned)")


def test_own_label(dev: Ballard, con: Console, rep: Report) -> None:
    dev.reset()
    dev.config_tx(BALLARD_TX, high_speed=True)
    dev.config_rx(BALLARD_RX, high_speed=True)
    dev.schedule(BALLARD_TX, [OWN_LABEL_WORD], interval_ms=200)
    t0 = con.mark()
    dev.start()
    recs = dev.capture(1.2)
    dev.stop()
    time.sleep(0.2)
    hits = [s for s in con.since(t0) if s.startswith(f"RX1 W={OWN_LABEL_WORD:08X}")]
    tagged = [s for s in hits if s.endswith(" own")]
    rep.check(len(hits) >= 3 and len(tagged) == len(hits),
              f"own beacon label 202 received: {len(tagged)}/{len(hits)} lines tagged 'own'")
    echoed = [r for r in recs if r.word == OWN_LABEL_WORD]
    rep.check(not echoed, f"  words with an own beacon label are not echoed ({len(echoed)} returned)")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    ap.add_argument("--ic", type=int, choices=sorted(EXAMPLES), default=1,
                    help="HI-3593 under test (1 = example 02, 2 = example 03, 3 = example 04)")
    ap.add_argument("--port", default="COM19", help="board console port (FlashPro5 channel D)")
    ap.add_argument("--card", type=int, default=0, help="Ballard card number")
    ap.add_argument("--no-load", action="store_true", help="do not load the firmware (already running)")
    args = ap.parse_args()
    global IC
    IC = args.ic
    rep = Report()

    con = Console(args.port)
    try:
        if not args.no_load:
            print(f"Loading examples/{EXAMPLES[IC]} into eSRAM ...")
            load_firmware()
            time.sleep(1.0)
        with Ballard(args.card) as dev:
            info = dev.info()
            print(f"Ballard: {info['product']} S/N {info['serial']}, RX {info['rx']}, TX {info['tx']}")
            # Known state: beacon on, echo on, quiet off, label flips off
            cfg = con.command("c", "-- config:")
            for key, wanted in (("b", "beacon=on"), ("e", "echo=on"), ("q", "quiet=off"),
                                ("t", "TFLIP=0"), ("r", "RFLIP=0")):
                if wanted not in cfg:
                    cfg = con.command(key, "-- config:")
            if not all(x in cfg for x in ("beacon=on", "echo=on", "quiet=off", "TFLIP=0", "RFLIP=0")):
                raise RuntimeError("could not set the firmware configuration: " + cfg)
            for high in (True, False):
                speed = "100 kbit/s" if high else "12.5 kbit/s"
                print(f"\n== {speed} ==")
                set_speed(con, high)
                time.sleep(0.3)
                test_hi3593_tx(dev, rep, high, speed)
                for tx_ch, rx_name, other in BALLARD_TX_PATHS:
                    test_ballard_tx(dev, con, rep, high, speed, tx_ch, rx_name, other)
            print("\n== Parity error detection (100 kbit/s) ==")
            set_speed(con, True)
            test_parity(dev, con, rep)
            print("\n== Own-label echo guard (100 kbit/s) ==")
            test_own_label(dev, con, rep)
            dev.reset()
            print("\n== Firmware counters ==")
            line = con.command("s", "-- stats:")
            print("  " + line)
            m = re.search(r"fifo_full=(\d+) spi_err=(\d+).*dropped=(\d+)", line)
            rep.check(m is not None and m.groups() == ("0", "0", "0"), "no TX FIFO overflow, SPI error or queue loss")
    finally:
        con.close()

    print("\nLabel bit order: TFLIP=0 / RFLIP=0 with lib/a429 wire-order words "
          + ("verified in both directions." if rep.failures == 0 else "NOT verified (see failures)."))
    print(f"\n== SUMMARY: {'PASSED' if rep.failures == 0 else 'FAILED'} ({rep.failures} failure(s)) ==")
    return 0 if rep.failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
