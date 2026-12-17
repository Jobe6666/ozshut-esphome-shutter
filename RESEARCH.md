# Research: Emsteel 1 remote / OzShut shutters (as of 2026-11-25)

> **Historical note:** this was the pre-work research. The protocol was subsequently
> reverse-engineered and the controller now works — see [`PROTOCOL.md`](PROTOCOL.md) and the
> README. Kept for background on where the project started.

**Bottom line (at the time): the over-the-air protocol is NOT publicly documented in anything I could find. No bit timings, cipher, or frame layout are known, so none are included. The firmware therefore cannot transmit yet.**

## Confirmed (from sources)
- "EMSTEEL1" is a remote model from **Enjoy Motors** (Spain) for their **R4** radio platform. EMSTEEL1-O page: "Enjoy R4 works with frequency 433.92 MHz and has the rolling code system to protect the signal." Compatible motors listed: JE50R4O, JE50R4GRAD, JE60R4O. 6 buttons (up/stop/down plus 3 position buttons), CR2032 battery, box includes a "programming manual" and "programming stick" (not online).
  - https://www.enjoy-motors.com/en/component/content/article?id=283:emsteel1o-en&Itemid=579
  - https://www.enjoy-motors.com/en/by-applications/roller-shutters-9
- Sibling R4 motor JE50R4SH is also described as rolling code, 433.92 MHz (search-result snippet of manualshive.com; page itself blocked to me).
- Australian installers (e.g. Eurotec) sell Enjoy-type "R4" motors; OzShut likely rebadges these. **Not confirmed** that your OzShut motors are R4; check the motor label.

## Not found / unverified
- Modulation (OOK/ASK presumed, not stated), encoding (KeeLoq / Nice Flor / Ellard etc. — **no source links Enjoy R4 to any of them**), code length, counter width, key derivation, button codes, repeat count.
- No rtl_433 / Flipper / Tasmota / ESPHome decoder for Enjoy R4 or EMSTEEL found. Searching the rtl_433 group and GitHub found nothing.
- Enjoy/OzShut manuals: the JE50R4SH and JE40R4 manual pages (manualshive, manualslib, libble, manuals.dk) returned 403/Anubis blocks to my fetcher; a Spanish PDF URL returned a placeholder JPEG.
- Rolling-code transmitters on a CC1101 are feasible *in principle* (async OOK, MCU generates the frame; ESPSomfy-RTS does this for Somfy RTS, which is a known protocol). Here the cipher is unknown, so this is not possible until the protocol is reverse-engineered. If it is a manufacturer-keyed scheme (e.g. KeeLoq with a secret manufacturer key), a clone may not be feasible at all.

## Pairing procedure (UNVERIFIED for your motor)
Snippets for **sibling Enjoy/Jolly R4 motors** (search-result summaries only; I could not read the manuals):
- JE40R4: add a transmitter by using an already-programmed one; alternative uses the motor's power/P3 button. If several motors share one power line, all learn the new remote.
- JE50RA-916 (different radio): power on, within ~2 s–2 min the motor does one tilt movement meaning ready to learn; press P3 four times (varies).
Verify against your own manual. Practical rule: **power only the motor you are pairing** (switch off the others at the breaker) so they don't all learn the ESP. Locate the P1/P2/P3 (learn) button on the motor head or receiver; the "programming stick" in the remote box may be required.
Note: pairing with an existing remote (method 1) needs that remote to be physically pressed, but doesn't delink it.

## CC1101 ↔ ESP32 wiring (3.3 V ONLY)
| CC1101 | ESP32 (classic) |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SCK | GPIO18 |
| MISO (SO) | GPIO19 |
| MOSI (SI) | GPIO23 |
| CSN | GPIO5 |
| GDO0 | GPIO4 (async data in TX / out RX) |
| GDO2 | GPIO16 (optional; unused) |

Sources: LSatan SmartRC-CC1101-Driver-Lib (https://github.com/LSatan/SmartRC-CC1101-Driver-Lib; its diagram uses GPIO2 for GDO0, but OpenMQTTGateway advises against GPIO2 because of boot strapping, https://docs.openmqttgateway.com/dev/setitup/rf.html). Pin choices vary between projects (ESPSomfy uses GPIO13/12). Buy a 433 MHz-tuned module and antenna (many cheap boards ship with a 315/868 matching network).

## Libraries
- LSatan SmartRC-CC1101-Driver-Lib (used here): `setCCMode(0)` async, `setModulation(2)` OOK, `setMHZ`, `setSpiPin`, `setGDO`.
- Alternatives: RadioLib, ESPSomfy-RTS (reference for an ESP32+CC1101 rolling-code TX).

## Path to a working protocol (needs the user)
1. Use `/capture/start`, press a button on **your own** remote several times, `/capture/stop`, `/capture` to dump pulse widths (RX only). Or use an RTL-SDR / Flipper Zero with Universal Radio Hacker / rtl_433 flex decoder.
2. Check whether successive presses differ (rolling) and look for fixed serial + button bits + counter + hop.
3. If it matches a known scheme, implement `emsteelBuildFrame()` and flip `EMSTEEL_PROTOCOL_VERIFIED`. Otherwise ask Enjoy Motors / OzShut for documentation, or consider a dry-contact receiver (EMDRY01/02, RECMAD) wired to a relay instead — this is the reliable alternative and works without any RF reverse engineering.
