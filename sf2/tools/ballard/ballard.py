"""
Thin wrapper around the Ballard BTIDriver Python API (btidriver package) for ARINC 429 tests.

All words exchanged with this module are in wire order (see a429.py); the conversion to and from
the BTIDriver "reversed label" format happens here, so test code never has to think about it.

Install the API once:
    pip install "<...>/USB5G/API/EXAMPLES/PYTHON/btidriver-1.0.1+eb6ee42-py3-none-win_amd64.whl"
"""
import time
from dataclasses import dataclass

from btidriver import DriverError, bti429, bticard

import a429

SEQ_BUF_WORDS = 8192


@dataclass
class RxRecord:
    channel: int
    word: int          # wire order
    activity: int      # MSGACT429_* bits
    timestamp: int     # 1 us ticks (low 32 bits)

    @property
    def error(self) -> bool:
        return bool(self.activity & bti429.MSGACT429_ERR)

    def error_text(self) -> str:
        bits = [(bti429.MSGACT429_PAR, "parity"), (bti429.MSGACT429_GAP, "gap"),
                (bti429.MSGACT429_LONG, "long word"), (bti429.MSGACT429_BIT, "bit time"),
                (bti429.MSGACT429_TO, "timeout")]
        names = [n for b, n in bits if self.activity & b]
        return ", ".join(names) if names else "none"

    @property
    def high_speed(self) -> bool:
        return bool(self.activity & bti429.MSGACT429_SPD)


class Ballard:
    """One ARINC 429 core of a Ballard device (card number, core number)."""

    def __init__(self, cardnum: int = 0, corenum: int = 0):
        self.hcard = bticard.CardOpen(cardnum)
        self.hcore = bticard.CoreOpen(corenum, self.hcard)
        self.cardnum = cardnum
        bticard.CardReset(self.hcore)
        self._seq = None

    # ---------------------------------------------------------------- information
    def info(self) -> dict:
        return {
            "type": bticard.CardTypeStr(self.hcard),
            "product": bticard.CardProductStr(self.hcard),
            "serial": bticard.CardGetInfo(bticard.INFOTYPE_SERIALNUM, 0, self.hcard),
            "rx": [c for c in range(32) if bti429.ChIsRcv(c, self.hcore)],
            "tx": [c for c in range(32) if bti429.ChIsXmt(c, self.hcore)],
        }

    def card_test(self, level: int) -> None:
        """BTICard_CardTest; raises DriverError on failure. Leaves the core reset."""
        bticard.CardTest(level, self.hcore)

    # ---------------------------------------------------------------- configuration
    def reset(self) -> None:
        bticard.CardReset(self.hcore)
        self._seq = None

    def config_tx(self, ch: int, high_speed: bool = True, selftest: bool = False,
                  parity_error: bool = False) -> None:
        flags = bti429.CHCFG429_HIGHSPEED if high_speed else bti429.CHCFG429_LOWSPEED
        if selftest:
            flags |= bti429.CHCFG429_SELFTEST
        if parity_error:
            flags |= bti429.CHCFG429_PARERR
        bti429.ChConfig(flags, ch, self.hcore)

    def config_rx(self, ch: int, high_speed=None, selftest: bool = False) -> None:
        """high_speed: True / False, or None for automatic speed detection. All words are
        recorded in the sequential monitor."""
        if high_speed is None:
            flags = bti429.CHCFG429_AUTOSPEED
        else:
            flags = bti429.CHCFG429_HIGHSPEED if high_speed else bti429.CHCFG429_LOWSPEED
        flags |= bti429.CHCFG429_SEQALL
        if selftest:
            flags |= bti429.CHCFG429_SELFTEST
        bti429.ChConfig(flags, ch, self.hcore)
        bti429.FilterDefault(bti429.MSGCRT429_DEFAULT, ch, self.hcore)

    def schedule(self, ch: int, words, interval_ms: int, max_interval_ms: int = 0) -> list:
        """Transmits every word (wire order) periodically on ch: each word once per interval.
        The scheduler may stretch the interval up to max_interval_ms (default: twice the
        interval). Returns the message addresses (for update() and transmitted())."""
        addrs = [bti429.MsgCreate(bti429.MSGCRT429_DEFAULT, self.hcore) for _ in words]
        lo = max(1, interval_ms)
        hi = max(lo, max_interval_ms) if max_interval_ms else lo * 2
        bti429.SchedBuild(addrs, [lo] * len(addrs), [hi] * len(addrs), ch, self.hcore)
        for addr, w in zip(addrs, words):
            bti429.MsgDataWr(a429.to_ballard(w), addr, self.hcore)
        return addrs

    def update(self, addr, word: int) -> None:
        bti429.MsgDataWr(a429.to_ballard(word), addr, self.hcore)

    def transmitted(self, addr) -> bool:
        """True if the scheduled message was transmitted since the previous call."""
        return bool(bti429.MsgIsAccessed(addr, self.hcore))

    def set_skip(self, addrs, skip: bool) -> None:
        """Pauses (skip=True) or resumes scheduled messages without stopping the channel."""
        for addr in addrs:
            bti429.MsgSkipWr(skip, addr, self.hcore)

    def async_list(self, ch: int, depth: int = 64):
        """Creates an asynchronous transmit FIFO on ch for on-demand words (send()). Must be
        called BEFORE schedule() on the same channel: the schedule gaps are then used to send the
        queued words. Returns the list address."""
        return bti429.ListAsyncCreate(bti429.LISTCRT429_FIFO, depth, ch, self.hcore)

    def send(self, listaddr, word: int) -> bool:
        """Queues one wire-order word for asynchronous transmission. False if the list is full."""
        return bool(bti429.ListDataWr(a429.to_ballard(word), listaddr, self.hcore))

    # ---------------------------------------------------------------- run
    def start(self) -> None:
        bticard.SeqConfig(bticard.SEQCFG_DEFAULT, self.hcore)
        self._seq = bticard.uint16_buffer(SEQ_BUF_WORDS)
        bticard.CardStart(self.hcore)

    def stop(self) -> None:
        bticard.CardStop(self.hcore)

    def read_records(self) -> list:
        """Reads the records collected by the sequential monitor since the last call."""
        out = []
        count, _ = bticard.SeqBlkRd(self._seq, SEQ_BUF_WORDS, self.hcore)
        if count:
            info = bticard.SeqFindInit(self._seq, count)
            while True:
                rec = bticard.SeqFindNext429(info)
                if not rec:
                    break
                ch = (rec.activity & bti429.MSGACT429_CHMASK) >> bti429.MSGACT429_CHSHIFT
                out.append(RxRecord(ch, a429.from_ballard(rec.data & 0xFFFFFFFF), rec.activity,
                                    rec.timestamp))
        return out

    def capture(self, seconds: float, poll_s: float = 0.02) -> list:
        """Collects sequential monitor records for the given time."""
        out = []
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            out += self.read_records()
            time.sleep(poll_s)
        return out + self.read_records()

    def close(self) -> None:
        try:
            bticard.CardStop(self.hcore)
        except DriverError:
            pass
        bticard.CardClose(self.hcard)

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()
