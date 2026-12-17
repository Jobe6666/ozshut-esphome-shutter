# Bringing it up safely (first on-air transmit)

The firmware clones your remote's identity and shares the motor's rolling counter with your
physical remote. Done carelessly this can **temporarily desync your real remote**, so bring it
up in this order. (Background and the protocol are in `PROTOCOL.md`.)

## 0. Golden rule — never blind-sweep the counter
Do **not** transmit a long sweep of counter values (e.g. 0→255) to "find" the right one. A
rolling-code motor only accepts counters ahead of the last one it saw, so a sweep drives the
motor's counter far ahead and locks out **both** the ESP and your physical remote until you
walk it back. The firmware avoids this by **eavesdropping** your remote and matching its
counter, then sending a short burst of consecutive codes. Trust that; don't sweep.

## 1. Prove the radio transmits (no motor involved)
1. `esphome logs shutter.yaml`.
2. Press **Shutter Up** in Home Assistant / the dashboard.
3. Expect `TX button=0 counter=N` in the log. Because RX stays on, the ESP may even hear its
   own burst as `Received Raw`.
   - No `TX` line → the button entity isn't reaching the device (check the HA link).
   - `TX` line but the motor never reacts later → the CC1101 isn't keying; check the
     `gdo0_pin` note in the README (do **not** set `gdo0_pin:` on the `cc1101:` block).

## 2. Let the ESP learn your remote's counter
With the ESP powered and listening, press **Up** on your physical remote once or twice near
the antenna. The log shows `aligned btn=.. counter=..` — the ESP now knows the motor's state.

## 3. Move the shutter from Home Assistant
Press **Shutter Up** (or Down/Stop). The ESP sends a burst of consecutive codes and the motor
should act. If it doesn't on the first press, press once more — a single burst occasionally
needs a second to force the motor's resync.

## 4. If your physical remote stops responding
Stand near the motor and press the same button on the **physical remote** 2–3 times. Two valid
presses in a row re-sync the motor to the remote. (This is the shared-counter trade-off of
clone mode — see the README caveat.)

## 5. Once it works reliably
- Set the cover travel times (`open_duration` / `close_duration` in `shutter.yaml`) to your
  shutter's real runtime so the Home Assistant position slider is accurate.

## Tuning knobs (in `shutter.yaml`)
- Burst length — the `repeat: count:` in the `send_cmd` script (default 4 consecutive codes).
- `send_times` / `send_wait` — on-air repeats and gap per code.
- `output_power` — raise toward 11 dBm if range is poor.
