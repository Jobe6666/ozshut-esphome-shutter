# OzShut / Emsteel roller-shutter controller (ESP32 + CC1101)

Control **OzShut roller shutters** — the ones driven by the **Emsteel / Enjoy R4** 433.92 MHz
rolling-code remote (e.g. the `EMSTEEL 1` handset) — from **Home Assistant**, using an ESP32
and a CC1101 radio running [ESPHome](https://esphome.io).

The Enjoy R4 RF protocol is not published; it was reverse-engineered from captures of a remote
(see [`PROTOCOL.md`](PROTOCOL.md)). The good news for OzShut owners: the rolling code is
**keyless** — the ESP can reconstruct valid frames, so no cloud, bridge, or vendor hardware is
needed.

**Status: working.** Up / Down / Stop all actuate the motor from a single Home Assistant
command, and the physical remote keeps working alongside it.

> You need to own the OzShut shutters you control, and you must capture **your own** remote to
> get it working (see *Find your remote's serial*). Nothing vendor-specific is distributed, and
> no remote identity is included in this repo.

---

## How it works

- The ESP **clones your remote's identity** (its 21-bit serial, which you supply) and transmits
  the same rolling-code frames. The checksum is a keyless `GF(2^8)` function of an 8-bit,
  **per-button** counter — full detail in [`PROTOCOL.md`](PROTOCOL.md).
- It **eavesdrops** on your physical remote and keeps its own per-button counters matched, so it
  always knows the motor's current state.
- Each command sends a short **burst of consecutive codes**, which forces the motor's resync and
  makes a single press land every time.

### Known caveat
Because the ESP shares your remote's identity, after the ESP sends a command your **physical
remote may need a quick double-press** to resync (normal rolling-code behaviour of a shared ID).
It's a non-issue when Home Assistant is your main control and the remote is a backup. Pairing the
ESP as its *own* remote would avoid this, but needs the motor's learn mode — not always
accessible (no programming stick / motor sealed under warranty).

---

## Bill of materials

| Part | Notes |
|------|-------|
| ESP32 dev board | e.g. NodeMCU-32S / ESP32-DevKitC (38-pin) |
| CC1101 433 MHz module | **Ebyte E07-M1101D-SMA** recommended (SMA antenna); generic blue boards work too |
| 433 MHz antenna | SMA whip, or a 17.3 cm wire tuned to 433 MHz |
| Dupont jumper wires | female–female, 8 of them |
| USB cable | to power/flash the ESP32 |
| 3D-printed case | optional — see [`case/`](case/) |

---

## Wiring (3.3 V only)

| CC1101 | ESP32 | Role |
|--------|-------|------|
| VCC    | 3V3   | power — **never 5 V** |
| GND    | GND   | |
| SCK    | GPIO18 | SPI clock |
| MOSI   | GPIO23 | SPI MOSI |
| MISO   | GPIO19 | SPI MISO |
| CSN    | GPIO5  | SPI chip-select |
| GDO0   | GPIO4  | TX data |
| GDO2   | GPIO16 | RX data |

> **Gotcha:** do **not** set `gdo0_pin:` on the ESPHome `cc1101:` block — it breaks OOK transmit
> in this dual-pin wiring ([ESPHome #16876](https://github.com/esphome/issues/issues/16876)).
> If the module reads back a chip ID of `0x0000`, re-check 3.3 V and the MISO/GDO2 pins.

---

## Software setup

Requires ESPHome 2025.12+ (for the native `cc1101` component).

1. **Install ESPHome** (`pip install esphome`, or the Home Assistant add-on).
2. **Create your secrets file:**
   ```sh
   cd esphome
   cp secrets.yaml.example secrets.yaml
   ```
   Fill in your Wi-Fi, generate keys (`openssl rand -base64 32` for `api_key`), and set
   `remote_serial` — you'll get that value in the next section. `secrets.yaml` is git-ignored so
   none of this is ever published.
3. **Flash** (USB the first time, OTA after):
   ```sh
   esphome run shutter.yaml
   ```

---

## Find your remote's serial

The firmware needs **your** remote's 21-bit serial (in decimal). Capture it once:

1. Flash the capture firmware and start logging:
   ```sh
   esphome run shutter-capture.yaml           # RX-only; dumps raw pulses
   esphome logs  shutter-capture.yaml > capture.log
   ```
2. Hold your remote ~1 m from the antenna and press **Up** a few times, then stop logging.
3. Decode it:
   ```sh
   python captures/decode.py capture.log
   ```
   Each decoded line prints the button, the **serial** (decimal) and the counter. The serial is
   constant across presses — that's your value.
4. Put it in `secrets.yaml` as `remote_serial:` and re-flash `shutter.yaml`.

(You can also just run the main `shutter.yaml`, which keeps RX on, and read the decoded lines in
its log.)

---

## First on-air test — do it safely

**Read [`TEST_PLAN.md`](TEST_PLAN.md) before pressing anything.** Short version:

- **Never blind-sweep the counter** (0→255) to find the right one — it drives the motor ahead and
  locks out both the ESP *and* your real remote. The firmware's eavesdrop + burst handles sync;
  trust it.
- Prove the radio keys (watch for `TX button=…` in the log), let the ESP hear your remote once to
  learn the counter, then press a button in Home Assistant.

---

## Home Assistant

The device uses the ESPHome API. Add it under **Settings → Devices & Services → ESPHome** with the
`api_key` from your `secrets.yaml`. You get **Shutter Up / Down / Stop** buttons and a **Shutter**
cover entity.

> The cover's `open_duration` / `close_duration` in `shutter.yaml` start uncalibrated — set them to
> your shutter's real travel time for an accurate position slider.

---

## Multiple shutters from one unit

One ESP + CC1101 can drive several shutters on the same 433.92 MHz Enjoy R4 system — each is a
**channel** (one remote serial + its own per-button counters). `shutter.yaml` ships with channel 1
active and channel 2 as a ready-to-enable commented block. To add a second shutter:

1. Capture the second remote (~3 **STOP** presses — doesn't move the shutter) and get its serial.
2. Put it in `secrets.yaml` as `remote_serial_2: "<serial>"`.
3. Uncomment the channel-2 buttons and cover block in `shutter.yaml`, then re-flash.

The single radio transmits one frame at a time (presses are milliseconds apart, so that's fine).
The only real limit is **RF range**: one unit must be close enough to reach every motor *and* hear
every remote. Shutters at opposite ends of a house may need a second unit — for coverage, not
capability. Add more channels by copying the pattern.

---

## 3D-printed case

[`case/`](case/) has a parametric OpenSCAD design plus ready-to-print STLs (base + friction-fit
lid), sized with generous room for the Dupont jumpers, a USB cutout and an antenna hole. Prints
without supports. Edit the dimensions at the top of `emsteel_case.scad` to match your boards and
re-render. ~84 × 73 × 40 mm with the defaults.

---

## Repo layout

| Path | What |
|------|------|
| `esphome/shutter.yaml`        | Main firmware: CC1101, TX buttons, cover, eavesdrop-sync, per-button counters, burst send |
| `esphome/emsteel_tx.h`        | Frame builder (GF checksum, 65-bit frame, Manchester encode) |
| `esphome/emsteel_rx.h`        | Frame decoder used by the eavesdrop sync |
| `esphome/shutter-capture.yaml`| RX-only capture firmware (find your serial) |
| `esphome/cc1101-diag.yaml` + `cc1101_diag.h` | Bit-banged SPI diagnostic for CC1101 bring-up |
| `esphome/secrets.yaml.example`| Template — copy to `secrets.yaml` and fill in |
| `captures/decode.py`          | Decoder for captured logs (serial / button / counter) |
| `case/`                       | 3D-printable enclosure (OpenSCAD + STLs) |
| `PROTOCOL.md`                 | The decoded protocol (frame layout, checksum, per-button counters) |
| `RESEARCH.md`                 | Background on Emsteel / Enjoy R4 / OzShut |
| `TEST_PLAN.md`                | Safe first-transmit procedure |

---

## Safety / legal

Use only on **your own** OzShut shutters. This transmits on 433.92 MHz — comply with your local RF
regulations. The protocol here was reverse-engineered for interoperability with equipment the
author owns; no remote identity or credentials are included — you supply your own.

## License

[MIT](LICENSE).
