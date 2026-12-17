// Emsteel / Enjoy R4 frame builder for ESPHome. Pure logic, no ESPHome deps.
// Protocol fully described in ../PROTOCOL.md. Verified: the bits this produces match
// real captured frames exactly (see captures/, scratch enctest).
#pragma once
#include <vector>
#include <cstdint>

namespace emsteel {

// GF(2^8) carry-less multiply, reduction polynomial 0x07. Matches the remote's checksum.
inline uint8_t gf_mul(uint8_t a, uint8_t b = 0x07, uint8_t poly = 0x07) {
  uint8_t r = 0;
  for (int i = 0; i < 8; i++) {
    if (b & 1) r ^= a;
    uint8_t hi = a & 0x80;
    a <<= 1;
    if (hi) a ^= poly;
    b >>= 1;
  }
  return r;
}

// button: 0=UP, 1=DOWN, 2=STOP
inline uint8_t k_for(int button) {
  static const uint8_t K[3] = {0xBA, 0x49, 0xE5};
  return K[button];
}
inline uint8_t tail_for(uint8_t counter, int button) {
  return gf_mul(counter) ^ k_for(button);
}

// Fill a 65-bool array (MSB first) with the frame for (button, counter, serial).
inline void build_bits(int button, uint8_t counter, uint32_t serial21, bool bits[65]) {
  for (int i = 0; i < 65; i++) bits[i] = false;
  bits[0] = true;                                   // prefix 1000000000000000
  static const uint8_t BTN[3] = {0b1100, 0b1001, 0b1010};
  uint8_t b = BTN[button];
  for (int i = 0; i < 4; i++) bits[16 + i] = (b >> (3 - i)) & 1;      // button 16..19
  for (int i = 0; i < 21; i++) bits[20 + i] = (serial21 >> (20 - i)) & 1;  // serial 20..40
  for (int i = 0; i < 16; i++) bits[41 + i] = (counter >> (15 - i)) & 1;   // counter 41..56 (8-bit value, high byte 0)
  uint8_t t = tail_for(counter, button);
  for (int i = 0; i < 8; i++) bits[57 + i] = (t >> (7 - i)) & 1;      // tail 57..64
}

// Manchester-encode (bit 1 => HIGH then LOW; bit 0 => LOW then HIGH) at Tsym microseconds,
// run-length-merged into signed durations (+ = mark/high, - = space/low).
inline std::vector<int> build_timings(int button, uint8_t counter, uint32_t serial21,
                                      int t_sym = 400) {
  bool bits[65];
  build_bits(button, counter, serial21, bits);
  std::vector<int8_t> lv;
  lv.reserve(130);
  for (int i = 0; i < 65; i++) {
    if (bits[i]) { lv.push_back(1); lv.push_back(-1); }
    else         { lv.push_back(-1); lv.push_back(1); }
  }
  std::vector<int> out;
  int i = 0, n = (int) lv.size();
  while (i < n) {
    int j = i;
    while (j < n && lv[j] == lv[i]) j++;
    int dur = (j - i) * t_sym;
    out.push_back(lv[i] > 0 ? dur : -dur);
    i = j;
  }
  return out;
}

}  // namespace emsteel
