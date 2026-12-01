"""
Interactive ARINC 429 terminal for the Ballard USB 429 - host-side counterpart of the AIEB
ARINC 429 examples. Two profiles:

  HI-3593 (default, --ic N): examples 02 / 03 / 04 (HI-3593 #1 / #2 / #3)
      Ballard CH12 TX+/TX- (HD44 31/32) -> HI-3593 #N RIN1A/RIN1B  (RX1)
      Ballard CH13 TX+/TX- (HD44 33/34) -> HI-3593 #N RIN2A/RIN2B  (RX2)
      HI-3593 #N TXAOUT/TXBOUT          -> Ballard CH00 RX+/RX- (2/17)
      The HI-3593 has a single transmitter: everything arrives on CH00; echo goes out on CH12.

  IP (--ip): example 05 (FPGA ARINC 429 IP core, HI-8596 line drivers, HI-8591 line receivers)
      Ballard CH12 TX+/TX- (HD44 31/32) -> HI-8591 #1 RINA/RINB    (IP RX1)
      Ballard CH13 TX+/TX- (HD44 33/34) -> HI-8591 #2 RINA/RINB    (IP RX2)
      HI-8596 #1 TXAOUT/TXBOUT          -> Ballard CH00 RX+/RX- (2/17)   (IP TX1)
      HI-8596 #2 TXAOUT/TXBOUT          -> Ballard CH01 RX+/RX- (3/18)   (IP TX2)
      Echo: CH00 -> CH12, CH01 -> CH13 (each loop closes on its own pair of lines).

  Ballard GND (pin 1, 14 or 29) - AIEB GND in both profiles.

  BEACON (TX):  every --period ms each transmit channel sends four words built with a429.py:
                  CH12: labels 105 (data = running counter), 240, 377, 017 (octal)
                  CH13: labels 106 (data = running counter), 241, 376, 016 (octal)
                Every transmitted frame is printed:  "CH12 TX hs W=E00001A2 L=105 ... P=ok beacon"
  RX:           every received word is decoded with a429.py and printed:
                  "CH00 RX hs W=E002E581 L=201 SDI=1 D=000B9 SSM=3 P=ok echo"
                Receiver errors reported by the Ballard (parity, gap, bit time ...) are printed
                as "ERR(...)".
  ECHO:         every received AIEB word without error is transmitted back unchanged through an
                asynchronous transmit list, except words that carry one of the Ballard beacon
                labels: those are the Ballard's own words sent back by the AIEB echo and are
                only printed (tag "own-ch12" / "own-ch13": that path works). This keeps the link
                free of an echo ping-pong while both sides echo.
  CHECK:        the AIEB beacon counters (label 201, IP profile also 221 on CH01) are followed;
                a gap is reported. IP profile: an AIEB word that arrives on the wrong Ballard
                channel is tagged "WRONG-CH" (TX cables swapped).

Tags after an RX word:  echo = sent back      aieb = AIEB word, not echoed (echo off)
                        own-ch12 / own-ch13 = Ballard beacon word returned by the AIEB echo
                        echo-full = transmit list full     WRONG-CH = see CHECK

Keys:  h / l = high (100 kbit/s) / low (12.5 kbit/s) transmit speed (the receivers detect the
       speed automatically)   b = CH12 beacon on/off   2 = CH13 beacon on/off
       e = echo on/off   v = TX lines on/off   q = quiet (no TX/RX lines)   s = counters
       c = configuration   ? = help   x or Esc = exit (Ctrl+C also works)
Set the same speed on the AIEB console (h / l) as here.

Usage:  python tools/ballard/ballard_a429_terminal.py [--ic 1 | --ip] [--card 0] [--low]
                     [--period 100] [--no-beacon] [--no-ch13] [--no-echo] [--no-tx-lines]
                     [--quiet] [--duration SECONDS]
--duration runs without the keyboard for the given time, prints the counters and exits.
"""
import argparse
import sys
import time
from dataclasses import dataclass, field

import a429
from ballard import Ballard, DriverError

ASYNC_DEPTH = 64
POLL_S = 0.005

# Beacon tables per Ballard transmit channel; the first word carries the running counter.
BEACONS = {
    12: [a429.make(0o105, 1, 0x00000, a429.SSM_BNR_NORMAL),   # same words as the link tests
         a429.make(0o240, 2, 0x0F0F0, 0),
         a429.make(0o377, 3, 0x7FFFF, 2),
         a429.make(0o017, 0, 0x00000, 1)],
    13: [a429.make(0o106, 2, 0x00000, a429.SSM_BNR_NORMAL),
         a429.make(0o241, 1, 0x0A0A0, 0),
         a429.make(0o376, 0, 0x55555, 2),
         a429.make(0o016, 3, 0x00002, 1)],
}
OWNER = {a429.label(w): ch for ch, words in BEACONS.items() for w in words}  # label -> channel


@dataclass
class Profile:
    title: str
    rx_channels: list            # Ballard receive channels
    echo_tx: dict                # receive channel -> transmit channel for the echo
    aieb_labels: dict            # receive channel -> AIEB beacon labels expected there
    counter_label: dict          # receive channel -> AIEB counter label
    wiring: list                 # text lines


def hi3593_profile(ic: int) -> Profile:
    return Profile(
        title=f"AIEB HI-3593 #{ic}",
        rx_channels=[0],
        echo_tx={0: 12},
        aieb_labels={0: {0o201, 0o202, 0o310, 0o001}},
        counter_label={0: 0o201},
        wiring=[f"TX CH12 -> IC{ic} RX1 (RIN1A/RIN1B), TX CH13 -> IC{ic} RX2 (RIN2A/RIN2B)",
                f"IC{ic} TX (TXAOUT/TXBOUT) -> RX CH0: AIEB beacon labels 201 (counter) 202 310 001"])


def ip_profile() -> Profile:
    return Profile(
        title="AIEB ARINC 429 IP core (HI-8596 / HI-8591)",
        rx_channels=[0, 1],
        echo_tx={0: 12, 1: 13},
        aieb_labels={0: {0o201, 0o202, 0o310, 0o001}, 1: {0o221, 0o222, 0o330, 0o003}},
        counter_label={0: 0o201, 1: 0o221},
        wiring=["TX CH12 -> HI-8591 #1 -> IP RX1, TX CH13 -> HI-8591 #2 -> IP RX2",
                "IP TX1 -> HI-8596 #1 -> RX CH0: AIEB labels 201 (counter) 202 310 001",
                "IP TX2 -> HI-8596 #2 -> RX CH1: AIEB labels 221 (counter) 222 330 003"])


def word_text(w: int) -> str:
    return (f"W={w:08X} L={a429.label(w):03o} SDI={a429.sdi(w)} D={a429.data(w):05X} "
            f"SSM={a429.ssm(w)} P={'ok' if a429.parity_ok(w) else 'BAD'}")


class Beacon:
    """Periodic table of words on one transmit channel; word 0 carries a counter that advances
    once per transmitted frame."""

    def __init__(self, ch: int, enabled: bool):
        self.ch = ch
        self.base = BEACONS[ch]
        self.enabled = enabled
        self.counter = 0
        self.frames = 0
        self.addrs = []

    def words(self) -> list:
        w0 = a429.set_parity(a429.set_data(self.base[0], self.counter & 0x7FFFF))
        return [w0] + self.base[1:]

    def install(self, dev: Ballard, period_ms: int) -> None:
        self.addrs = dev.schedule(self.ch, self.words(), period_ms,
                                  period_ms + max(1, period_ms // 10))
        dev.set_skip(self.addrs, not self.enabled)

    def poll(self, dev: Ballard):
        """Returns the words of the frame just transmitted, or None."""
        if not self.enabled or not dev.transmitted(self.addrs[0]):
            return None
        sent = self.words()
        self.counter += 1
        self.frames += 1
        dev.update(self.addrs[0], self.words()[0])
        return sent


@dataclass
class Stats:
    rx: dict = field(default_factory=dict)          # channel -> words
    rx_errors: int = 0
    aieb: int = 0
    wrong_channel: int = 0
    own: dict = field(default_factory=lambda: {12: 0, 13: 0})
    echoed: int = 0
    echo_full: int = 0
    counter_frames: dict = field(default_factory=dict)
    counter_gaps: dict = field(default_factory=dict)
    by_label: dict = field(default_factory=dict)


class Terminal:
    def __init__(self, dev: Ballard, profile: Profile, high: bool, period_ms: int, beacon: bool,
                 ch13: bool, echo: bool, tx_lines: bool, quiet: bool):
        self.dev = dev
        self.p = profile
        self.high = high
        self.period_ms = period_ms
        self.echo = echo
        self.tx_lines = tx_lines
        self.quiet = quiet
        self.beacons = {12: Beacon(12, beacon), 13: Beacon(13, ch13)}
        self.stats = Stats()
        self.t0 = time.monotonic()
        self._last_counter = {}
        self._async = {}

    # ------------------------------------------------------------------ setup
    def start(self) -> None:
        """(Re)configures the Ballard core and starts it."""
        dev = self.dev
        dev.stop()
        dev.reset()
        for ch in self.beacons:
            dev.config_tx(ch, high_speed=self.high)
        for ch in self.p.rx_channels:
            dev.config_rx(ch, high_speed=None)                 # automatic speed detection
        # asynchronous lists for the echo: before the schedules of their channels
        self._async = {tx: dev.async_list(tx, ASYNC_DEPTH) for tx in set(self.p.echo_tx.values())}
        for b in self.beacons.values():
            b.install(dev, self.period_ms)
        dev.start()
        self._last_counter = {}

    # ------------------------------------------------------------------ run
    def _stamp(self) -> str:
        return f"{time.monotonic() - self.t0:9.3f}"

    def poll(self) -> None:
        for b in self.beacons.values():
            sent = b.poll(self.dev)
            if sent and self.tx_lines and not self.quiet:
                for w in sent:
                    print(f"{self._stamp()} CH{b.ch:02d} TX {'hs' if self.high else 'ls'} "
                          f"{word_text(w)} beacon")
        for rec in self.dev.read_records():
            if rec.channel in self.p.rx_channels:
                self._on_word(rec)

    def _on_word(self, rec) -> None:
        st = self.stats
        w = rec.word
        ch = rec.channel
        lab = a429.label(w)
        st.rx[ch] = st.rx.get(ch, 0) + 1
        st.by_label[lab] = st.by_label.get(lab, 0) + 1
        if rec.error:
            st.rx_errors += 1
            tag = f"ERR({rec.error_text()})"
        elif lab in OWNER:
            st.own[OWNER[lab]] += 1
            tag = f"own-ch{OWNER[lab]}"
        else:
            st.aieb += 1
            wrong = (len(self.p.rx_channels) > 1 and lab not in self.p.aieb_labels[ch] and
                     any(lab in s for c, s in self.p.aieb_labels.items() if c != ch))
            if wrong:
                st.wrong_channel += 1
            if lab == self.p.counter_label.get(ch):
                self._follow_counter(ch, a429.data(w))
            if self.echo:
                if self.dev.send(self._async[self.p.echo_tx[ch]], w):
                    st.echoed += 1
                    tag = "echo"
                else:
                    st.echo_full += 1
                    tag = "echo-full"
            else:
                tag = "aieb"
            if wrong:
                tag += " WRONG-CH"
        if not self.quiet:
            speed = "hs" if rec.high_speed else "ls"
            print(f"{self._stamp()} CH{ch:02d} RX {speed} {word_text(w)} {tag}")

    def _follow_counter(self, ch: int, value: int) -> None:
        st = self.stats
        st.counter_frames[ch] = st.counter_frames.get(ch, 0) + 1
        last = self._last_counter.get(ch)
        if last is not None:
            step = (value - last) & 0x7FFFF
            if step != 1:
                st.counter_gaps[ch] = st.counter_gaps.get(ch, 0) + 1
                if not self.quiet:
                    print(f"  ** AIEB counter (CH{ch:02d}, label {self.p.counter_label[ch]:03o}) "
                          f"jumped from {last:05X} to {value:05X}")
        self._last_counter[ch] = value

    # ------------------------------------------------------------------ keys
    def _toggle_beacon(self, ch: int) -> None:
        b = self.beacons[ch]
        b.enabled = not b.enabled
        self.dev.set_skip(b.addrs, not b.enabled)

    def key(self, c: str) -> bool:
        """Handles one key; returns False to exit."""
        if c in ("x", "\x1b"):
            return False
        if c in ("h", "l"):
            self.high = (c == "h")
            self.start()
        elif c == "b":
            self._toggle_beacon(12)
        elif c == "2":
            self._toggle_beacon(13)
        elif c == "e":
            self.echo = not self.echo
        elif c == "v":
            self.tx_lines = not self.tx_lines
        elif c == "q":
            self.quiet = not self.quiet
        elif c == "s":
            self.print_stats()
            return True
        elif c == "?":
            print(__doc__.split("Keys:")[1].split("Usage:")[0].rstrip())
            return True
        elif c != "c":
            return True
        self.print_config()
        return True

    # ------------------------------------------------------------------ output
    def print_config(self) -> None:
        onoff = lambda v: "on" if v else "off"
        rx = " ".join(f"CH{c:02d}" for c in self.p.rx_channels)
        echo = " ".join(f"CH{r:02d}->CH{t}" for r, t in self.p.echo_tx.items())
        print(f"-- config: TX speed={'high' if self.high else 'low'} "
              f"CH12 beacon={onoff(self.beacons[12].enabled)} "
              f"CH13 beacon={onoff(self.beacons[13].enabled)} period={self.period_ms} ms | "
              f"RX {rx} speed=auto | echo={onoff(self.echo)} ({echo}) "
              f"tx_lines={onoff(self.tx_lines)} quiet={onoff(self.quiet)} --")

    def print_stats(self) -> None:
        st = self.stats
        labels = " ".join(f"{lab:03o}:{n}" for lab, n in sorted(st.by_label.items()))
        rx = " ".join(f"CH{c:02d}={st.rx.get(c, 0)}" for c in self.p.rx_channels)
        cnt = " ".join(f"CH{c:02d} frames={st.counter_frames.get(c, 0)} gaps={st.counter_gaps.get(c, 0)}"
                       for c in self.p.rx_channels)
        print(f"-- stats: TX CH12 frames={self.beacons[12].frames} CH13 frames={self.beacons[13].frames} | "
              f"RX {rx} errors={st.rx_errors} aieb={st.aieb} wrong_ch={st.wrong_channel} "
              f"own-ch12={st.own[12]} own-ch13={st.own[13]} | echoed={st.echoed} "
              f"echo_full={st.echo_full} | AIEB counter {cnt} --")
        print(f"   RX per label: {labels if labels else '(none)'}")


def read_key():
    """Returns one pressed key or None (Windows console, non-blocking)."""
    import msvcrt
    if not msvcrt.kbhit():
        return None
    c = msvcrt.getwch()
    if c in ("\x00", "\xe0"):          # function / arrow key prefix: ignore the key
        msvcrt.getwch()
        return None
    return c.lower()


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    grp = ap.add_mutually_exclusive_group()
    grp.add_argument("--ic", type=int, choices=(1, 2, 3), default=1,
                     help="HI-3593 profile: the AIEB HI-3593 connected to the Ballard (default 1)")
    grp.add_argument("--ip", action="store_true",
                     help="ARINC 429 IP core profile (example 05): RX CH0 + CH1, echo CH0->12, CH1->13")
    ap.add_argument("--card", type=int, default=0, help="Ballard card number (default 0)")
    ap.add_argument("--low", action="store_true", help="start at 12.5 kbit/s (default 100 kbit/s)")
    ap.add_argument("--period", type=int, default=100, help="beacon period in ms (default 100)")
    ap.add_argument("--no-beacon", action="store_true", help="start with the CH12 beacon off")
    ap.add_argument("--no-ch13", action="store_true", help="start with the CH13 beacon off")
    ap.add_argument("--no-echo", action="store_true", help="start with the echo off")
    ap.add_argument("--no-tx-lines", action="store_true", help="do not print transmitted frames")
    ap.add_argument("--quiet", action="store_true", help="start without TX/RX lines")
    ap.add_argument("--duration", type=float, default=0.0,
                    help="run for this many seconds without the keyboard, then print the counters")
    args = ap.parse_args()
    profile = ip_profile() if args.ip else hi3593_profile(args.ic)

    try:
        dev = Ballard(args.card)
    except DriverError as exc:
        print(f"ERROR: Ballard card {args.card} cannot be opened: {exc}")
        print("       Check the USB cable and that no other program (BTITST64, a test script) "
              "has the card open.")
        return 1

    with dev:
        info = dev.info()
        print(f"Ballard {info['product']} S/N {info['serial']} (card {args.card}) - "
              f"ARINC 429 terminal for {profile.title}")
        for line in profile.wiring:
            print("  " + line)
        print("  Ballard beacon labels: CH12 105 (counter) 240 377 017, CH13 106 (counter) 241 376 016")
        term = Terminal(dev, profile, high=not args.low, period_ms=args.period,
                        beacon=not args.no_beacon, ch13=not args.no_ch13, echo=not args.no_echo,
                        tx_lines=not args.no_tx_lines, quiet=args.quiet)
        term.start()
        term.print_config()
        interactive = args.duration <= 0
        if interactive:
            print("  Keys: h/l speed, b CH12 beacon, 2 CH13 beacon, e echo, v TX lines, q quiet, "
                  "s stats, c config, ? help, x exit")
        end = time.monotonic() + args.duration
        try:
            while True:
                term.poll()
                if interactive:
                    c = read_key()
                    if c is not None and not term.key(c):
                        break
                elif time.monotonic() >= end:
                    break
                time.sleep(POLL_S)
        except KeyboardInterrupt:
            pass
        term.poll()
        term.print_stats()
    print("Ballard closed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
