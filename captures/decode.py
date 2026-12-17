#!/usr/bin/env python3
"""Decode Emsteel/Enjoy R4 433.92 MHz OOK frames from an ESPHome remote_receiver
`dump: raw` log. See ../PROTOCOL.md for the frame layout and the tail-byte formula.

Usage:  python -I decode.py capture-*.log
"""
import re, sys

SYMBOL = 400  # microseconds, base Manchester symbol
BUTTONS = {"1100": "UP", "1001": "DOWN", "1010": "STOP"}
K_BUTTON = {"UP": 0xBA, "DOWN": 0x49, "STOP": 0xE5}  # STOP still from only 8 samples


def gf_mul(a, b=0x07, poly=0x07):
    """Carry-less GF(2^8) multiply with reduction polynomial `poly`."""
    r = 0
    for _ in range(8):
        if b & 1:
            r ^= a
        hi = a & 0x80
        a = (a << 1) & 0xFF
        if hi:
            a ^= poly
        b >>= 1
    return r


def tail_for(counter, button):
    """Predicted tail byte. NOTE: only verified for counter < 256 (see PROTOCOL.md)."""
    return gf_mul(counter & 0xFF) ^ K_BUTTON[button]


def _frames(path):
    lines = open(path, encoding="utf-8").read().splitlines()
    frames, cur = [], None
    for ln in lines:
        _, _, rest = ln.strip().partition(" ")
        if "Received Raw:" in rest:
            if cur:
                frames.append(cur)
            cur = [int(x) for x in re.findall(r"-?\d+", rest.split("Raw:")[1])]
        elif cur is not None and re.search(r"\[remote.raw.*\]:\s+-?\d", rest):
            cur += [int(x) for x in re.findall(r"-?\d+", rest.split("]:", 1)[1])]
        else:
            if cur:
                frames.append(cur)
            cur = None
    if cur:
        frames.append(cur)
    return frames


def decode_bits(pulses):
    """Quantize to symbols and Manchester-decode. Returns the 65-bit string or None."""
    if not (100 < len(pulses) < 130 and abs(pulses[0] - SYMBOL) < 60):
        return None
    units = "".join(("H" if v > 0 else "L") * max(1, round(abs(v) / SYMBOL)) for v in pulses)
    units += "LLLL"
    pairs = [units[i:i + 2] for i in range(0, len(units) - 1, 2)]
    bits = ""
    for p in pairs:
        if p == "HL":
            bits += "1"
        elif p == "LH":
            bits += "0"
        else:
            break
    return bits if len(bits) == 65 else None


def parse(bits):
    return {
        "prefix": bits[:16],
        "button": BUTTONS.get(bits[16:20], bits[16:20]),
        "serial": bits[20:41],
        "counter": int(bits[41:57], 2),
        "tail": int(bits[57:], 2),
    }


if __name__ == "__main__":
    good = bad = 0
    for path in sys.argv[1:]:
        for pulses in _frames(path):
            bits = decode_bits(pulses)
            if not bits:
                continue
            f = parse(bits)
            if f["button"] not in K_BUTTON:
                continue
            pred = tail_for(f["counter"], f["button"])
            ok = pred == f["tail"]
            good += ok
            bad += not ok
            flag = "" if ok else f"  <-- tail mismatch (predicted 0x{pred:02X})"
            print(f"{f['button']:5} serial={f['serial']} cnt={f['counter']:5d} "
                  f"tail=0x{f['tail']:02X}{flag}")
    print(f"\ntail formula: {good} ok, {bad} mismatch")
