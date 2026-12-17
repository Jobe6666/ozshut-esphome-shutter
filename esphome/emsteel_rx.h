// Decode a received Emsteel/Enjoy R4 frame from ESPHome remote_receiver on_raw timings.
// Mirrors captures/decode.py. Used for eavesdrop counter-sync (see shutter.yaml).
#pragma once
#include <vector>
#include <string>
#include <cstdint>
#include "emsteel_tx.h"   // for emsteel::tail_for / k_for

namespace emsteel {

struct RxFrame {
  bool valid = false;
  int button = -1;        // 0=UP,1=DOWN,2=STOP
  uint8_t counter = 0;
  uint32_t serial = 0;
};

// raw: positive = mark (carrier on), negative = space, microseconds. Tsym ~400us.
// Templated so it accepts ESPHome's on_raw vector (std::vector<long int>) and others.
template<typename T>
inline RxFrame decode(const std::vector<T> &raw, int t_sym = 400) {
  RxFrame f;
  if (raw.size() < 100) return f;          // a full frame is ~100-130 pulses (matches decode.py)

  // Quantize to half-symbol level units (H for mark, L for space).
  std::string u;
  u.reserve(260);
  for (T v : raw) {
    long av = (long)(v < 0 ? -v : v);
    int n = (int)((av + t_sym / 2) / t_sym);      // round to nearest symbol count
    if (n < 1) n = 1;
    if (n > 4) n = 4;   // clamp long pulses (e.g. trailing idle gap); a run >2 just ends
                        // the Manchester parse below, it must NOT reject the whole frame.
    u.append((size_t) n, v > 0 ? 'H' : 'L');
  }
  u.append(4, 'L');   // pad so the final bit's Manchester pair always completes

  // Manchester: HL=1, LH=0, stop at first invalid pair.
  std::string bits;
  bits.reserve(70);
  for (size_t i = 0; i + 1 < u.size(); i += 2) {
    char a = u[i], b = u[i + 1];
    if (a == 'H' && b == 'L') bits.push_back('1');
    else if (a == 'L' && b == 'H') bits.push_back('0');
    else break;
  }
  if (bits.size() < 65) return f;
  bits.resize(65);

  if (bits.compare(0, 16, "1000000000000000") != 0) return f;   // prefix
  std::string btn = bits.substr(16, 4);
  int b = (btn == "1100") ? 0 : (btn == "1001") ? 1 : (btn == "1010") ? 2 : -1;
  if (b < 0) return f;

  uint32_t ser = 0;
  for (int i = 0; i < 21; i++) ser = (ser << 1) | (uint32_t)(bits[20 + i] - '0');
  uint32_t cnt16 = 0;
  for (int i = 0; i < 16; i++) cnt16 = (cnt16 << 1) | (uint32_t)(bits[41 + i] - '0');
  uint8_t tail = 0;
  for (int i = 0; i < 8; i++) tail = (uint8_t)((tail << 1) | (bits[57 + i] - '0'));

  // Checksum must match — this is what rejects noise frames.
  if (tail != tail_for((uint8_t) cnt16, b)) return f;

  f.valid = true;
  f.button = b;
  f.counter = (uint8_t) cnt16;
  f.serial = ser;
  return f;
}

}  // namespace emsteel
