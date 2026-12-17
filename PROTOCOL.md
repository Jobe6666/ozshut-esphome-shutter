# Emsteel / Enjoy R4 RF protocol — decoded (as of 2026-12-17)

Reverse-engineered from live captures of the user's own EMSTEEL1 remote with an
ESP32 + CC1101 (RX only). Raw captures are in `captures/`, the decoder is
`captures/decode.py`. **This replaces the "protocol not known" conclusion in `RESEARCH.md`.**

## Physical layer
- 433.92 MHz, OOK/ASK.
- Base symbol ~400 µs. Manchester encoded: `HL` (high-then-low) = 1, `LH` = 0.
- Each button press transmits the same frame **repeated** several times back-to-back
  (2–3 copies seen per press), preceded by a variable preamble/noise burst.
- One decoded frame = **65 bits**.

## Frame layout (65 bits, MSB first)
| Bits | Field | Value seen | Notes |
|------|-------|-----------|-------|
| 0–15  | prefix | `1000000000000000` | constant |
| 16–19 | button | UP=`1100`, DOWN=`1001`, STOP=`1010` | stable per button |
| 20–40 | serial/ID | _(21-bit, unique per remote — redacted)_ | constant — the remote's identity |
| 41–56 | counter | increments by 1 each press | 16-bit, plaintext, big-endian |
| 57–64 | tail | derived checksum | see below |

## Tail byte = computable checksum (NOT keyed)
```
tail = gf_mul(counter & 0xFF, 0x07, reduction_poly=0x07) XOR K_button
```
where `gf_mul` is GF(2^8) carry-less multiply with reduction polynomial 0x07, and
```
K_UP   = 0xBA   (confirmed, 25 data points)
K_DOWN = 0x49   (confirmed, 31 data points)
K_STOP = 0xE5   (8 points — consistent, could use more)
```
All three buttons share the same multiplier (0x07, poly 0x07); only the XOR constant
differs. Verified against every captured frame: **82 frames, 0 mismatches** (all counters
< 256). See `gf_mul` / `tail_for` in `captures/decode.py`. Re-run:
`python -I captures/decode.py captures/*.log`.

## Confirmed vs still open
Confirmed:
- Frame layout, button codes, serial, plaintext counter, and the UP tail formula
  (25 presses, exact match — not chance).
- The scheme has **no secret key**: the only non-obvious part is a deterministic
  8-bit checksum of the counter. This is the feasibility unlock.

RESOLVED:
- **Counter width = 8-bit.** Directly observed the counter wrap 255 -> 0 (last UP before
  the gap was 241, first after was 4), and the 16-bit counter field's high byte is always
  0 across all 141 frames. So `counter & 0xFF` is the whole counter and the tail formula
  is complete. Formula verified: **141/141 frames, all buttons, including across the wrap.**
- **Button constants.** UP=0xBA (93 pts), DOWN=0x49 (36 pts), STOP=0xE5 (12 pts).
- The counter is **global across buttons** — any button press advances the same 8-bit
  counter (filtering one button leaves gaps where other buttons incremented it).

Open (needed before TX can be trusted):
1. **TX timing.** Exact inter-frame gap and repeat count for transmit (readable from
   the raw pulse widths in `captures/*.log`, not yet pinned down).
2. **Counter sync with the motor.** The motor accepts a code only if its counter is
   ahead of the last-seen value and within the receive window. Two options:
   - **Pair the ESP as its own remote** (learn mode) with a fresh serial — then the
     ESP owns its own counter and never fights the real remote. Cleaner.
   - **Clone this remote's serial** — then the ESP and the physical remote share a
     counter and can desync if both are used. Avoid unless cloning is required.

## Dry-contact fallback (unchanged)
Enjoy EMDRY01/02 receiver on a relay still works with zero RF work and avoids the
sync problem entirely. See `RESEARCH.md`.
