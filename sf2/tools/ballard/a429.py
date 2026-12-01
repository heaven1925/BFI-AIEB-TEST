"""
ARINC 429 word helpers - Python mirror of firmware/lib/a429/a429_word.[ch].

A word is an int in "ARINC bit order" (wire order), exactly as in the firmware library:

    ARINC bit:  32    | 31..30 | 29 ........ 11 | 10..9 | 8 ...... 1
    field    :  P     |  SSM   |  data (19 bit) |  SDI  |  label
    int bit  :  31    | 30..29 | 28 ......... 10 | 9..8  | 7 ...... 0

The label is written in octal (for example 0o310) and transmitted most significant bit first
(ARINC bit 1 = label MSB), so bits 7..0 hold the label in REVERSED bit order. label() and
set_label() convert to and from the natural octal value.

Ballard BTIDriver uses the "reversed label" format (MA132 Figure 4.1): bits 7..0 hold the label
in natural octal order, all other bits are identical. to_ballard() / from_ballard() convert
between the two formats (the operation is its own inverse).

Parity: ARINC 429 uses odd parity (the number of ones in all 32 bits is odd).
"""

SSM_BNR_FAILURE_WARNING = 0
SSM_BNR_NO_COMPUTED_DATA = 1
SSM_BNR_FUNCTIONAL_TEST = 2
SSM_BNR_NORMAL = 3

_LABEL_MASK = 0x000000FF
_SDI_SHIFT, _SDI_MASK = 8, 0x3 << 8
_DATA_SHIFT, _DATA_MASK = 10, 0x7FFFF << 10
_SSM_SHIFT, _SSM_MASK = 29, 0x3 << 29
_PARITY_BIT = 1 << 31


def reverse8(v: int) -> int:
    """Reverses the order of 8 bits."""
    v &= 0xFF
    return int(f"{v:08b}"[::-1], 2)


def label(w: int) -> int:
    """Natural (octal) label of a wire-order word."""
    return reverse8(w & _LABEL_MASK)


def set_label(w: int, label_octal: int) -> int:
    return (w & ~_LABEL_MASK & 0xFFFFFFFF) | reverse8(label_octal)


def label_raw(w: int) -> int:
    return w & _LABEL_MASK


def sdi(w: int) -> int:
    return (w & _SDI_MASK) >> _SDI_SHIFT


def set_sdi(w: int, value: int) -> int:
    return (w & ~_SDI_MASK & 0xFFFFFFFF) | ((value << _SDI_SHIFT) & _SDI_MASK)


def data(w: int) -> int:
    return (w & _DATA_MASK) >> _DATA_SHIFT


def set_data(w: int, data19: int) -> int:
    return (w & ~_DATA_MASK & 0xFFFFFFFF) | ((data19 << _DATA_SHIFT) & _DATA_MASK)


def ssm(w: int) -> int:
    return (w & _SSM_MASK) >> _SSM_SHIFT


def set_ssm(w: int, value: int) -> int:
    return (w & ~_SSM_MASK & 0xFFFFFFFF) | ((value << _SSM_SHIFT) & _SSM_MASK)


def parity_ok(w: int) -> bool:
    """True if the word has odd parity over all 32 bits."""
    return bin(w & 0xFFFFFFFF).count("1") % 2 == 1


def set_parity(w: int) -> int:
    """Sets bit 32 so that the word has odd parity."""
    w &= ~_PARITY_BIT & 0xFFFFFFFF
    return w if parity_ok(w) else (w | _PARITY_BIT)


def make(label_octal: int, sdi_value: int = 0, data19: int = 0, ssm_value: int = 0) -> int:
    """Builds a wire-order word with odd parity (same as a429_make() in C)."""
    w = set_label(0, label_octal)
    w = set_sdi(w, sdi_value)
    w = set_data(w, data19)
    w = set_ssm(w, ssm_value)
    return set_parity(w)


def bnr_get(w: int, sig_bits: int) -> int:
    """Signed BNR count: sign at ARINC bit 29, sig_bits significant bits below it."""
    if not 1 <= sig_bits <= 18:
        return 0
    width = sig_bits + 1
    lsb = 29 - sig_bits - 1
    raw = (w >> lsb) & ((1 << width) - 1)
    return raw - (1 << width) if raw & (1 << sig_bits) else raw


def bnr_set(w: int, sig_bits: int, count: int) -> int:
    if not 1 <= sig_bits <= 18:
        return w
    width = sig_bits + 1
    lsb = 29 - sig_bits - 1
    mask = ((1 << width) - 1) << lsb
    return (w & ~mask & 0xFFFFFFFF) | ((count << lsb) & mask)


def to_ballard(w: int) -> int:
    """Wire-order word -> Ballard BTIDriver "reversed label" value."""
    return (w & 0xFFFFFF00) | reverse8(w & 0xFF)


def from_ballard(b: int) -> int:
    """Ballard BTIDriver "reversed label" value -> wire-order word."""
    return to_ballard(b)


def describe(w: int) -> str:
    """Human readable summary of a wire-order word."""
    return (f"{w:08X} label {label(w):03o} SDI {sdi(w)} data {data(w):05X} SSM {ssm(w)} "
            f"parity {'ok' if parity_ok(w) else 'BAD'}")


def self_test() -> None:
    """Same checks as lib_test_a429_word() in the firmware (raises AssertionError on failure)."""
    assert reverse8(0x01) == 0x80 and reverse8(0xC8) == 0x13 and reverse8(0xA5) == 0xA5
    w = set_label(0, 0o310)
    assert w & 0xFF == 0x13 and label(w) == 0o310
    w = make(0o203, 2, 0x5A5A5, 3)
    assert (label(w), sdi(w), data(w), ssm(w)) == (0o203, 2, 0x5A5A5, 3)
    assert parity_ok(w) and not parity_ok(w ^ 0x400)
    assert set_parity(0) == 0x80000000 and set_parity(1) == 1
    b = bnr_set(0, 18, -1)
    assert b == 0x1FFFFC00 and bnr_get(b, 18) == -1
    assert bnr_get(bnr_set(0, 15, 12345), 15) == 12345
    assert bnr_get(bnr_set(0, 15, -16384), 15) == -16384
    # Ballard conversion: label 0o206 reads naturally as 0x86 in the Ballard value
    assert to_ballard(make(0o206)) & 0xFF == 0x86
    assert from_ballard(to_ballard(w)) == w


if __name__ == "__main__":
    self_test()
    print("a429.py self test: PASS")
