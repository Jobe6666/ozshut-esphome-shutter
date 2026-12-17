// Bit-banged CC1101 probe. Talks to the chip by hand (no SPI driver) and samples
// BOTH candidate MISO lines (GPIO19 and GPIO16) on every clock, so one run tells us
// which wire really carries the chip's replies.
#pragma once
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "esphome/core/log.h"

namespace cc1101diag {

static const char *const TAG = "diag";
static const gpio_num_t SCK = GPIO_NUM_18, MOSI = GPIO_NUM_23, CS = GPIO_NUM_5;
static const gpio_num_t MISO_A = GPIO_NUM_19, MISO_B = GPIO_NUM_16, GDO0 = GPIO_NUM_4;

inline void setup_pins() {
  gpio_num_t outs[] = {SCK, MOSI, CS};
  for (auto p : outs) { gpio_reset_pin(p); gpio_set_direction(p, GPIO_MODE_OUTPUT); }
  gpio_num_t ins[] = {MISO_A, MISO_B, GDO0};
  for (auto p : ins) {
    gpio_reset_pin(p);
    gpio_set_direction(p, GPIO_MODE_INPUT);
    gpio_set_pull_mode(p, GPIO_FLOATING);
  }
  gpio_set_level(CS, 1);
  gpio_set_level(SCK, 0);
}

// One byte, SPI mode 0. Returns what came back on MISO_A and MISO_B.
inline void xfer(uint8_t out, uint8_t &a, uint8_t &b) {
  a = b = 0;
  for (int i = 7; i >= 0; i--) {
    gpio_set_level(MOSI, (out >> i) & 1);
    esp_rom_delay_us(5);
    gpio_set_level(SCK, 1);
    esp_rom_delay_us(2);
    a |= gpio_get_level(MISO_A) << i;
    b |= gpio_get_level(MISO_B) << i;
    esp_rom_delay_us(3);
    gpio_set_level(SCK, 0);
  }
}

// Pull CS low and report whether each MISO candidate dropped low (the CC1101 holds
// SO low once its crystal is running: "chip ready").
inline void select(bool &ready_a, bool &ready_b) {
  gpio_set_level(CS, 0);
  ready_a = ready_b = false;
  for (int i = 0; i < 1000 && !(ready_a && ready_b); i++) {
    if (!gpio_get_level(MISO_A)) ready_a = true;
    if (!gpio_get_level(MISO_B)) ready_b = true;
    esp_rom_delay_us(1);
  }
}

inline void read_reg(const char *name, uint8_t addr, uint8_t expect) {
  bool ra, rb;
  uint8_t sa, sb, da, db;
  select(ra, rb);
  xfer(addr | 0xC0, sa, sb);  // read + burst (burst is needed for status regs 0x30+)
  xfer(0x00, da, db);
  gpio_set_level(CS, 1);
  esp_rom_delay_us(20);
  ESP_LOGI(TAG, "%-8s expect 0x%02X | GPIO19: 0x%02X (status 0x%02X, ready %s) | GPIO16: 0x%02X (status 0x%02X, ready %s)",
           name, expect, da, sa, ra ? "yes" : "no", db, sb, rb ? "yes" : "no");
}

inline void run() {
  setup_pins();

  // Idle levels with CS high.
  ESP_LOGI(TAG, "Idle, CS high: GPIO19=%d GPIO16=%d GPIO4=%d", gpio_get_level(MISO_A),
           gpio_get_level(MISO_B), gpio_get_level(GDO0));

  // GDO0 outputs a ~135 kHz clock after power-up, if the chip is alive and wired to GPIO4.
  int edges = 0, last = gpio_get_level(GDO0);
  for (int i = 0; i < 20000; i++) {  // ~20 ms
    int v = gpio_get_level(GDO0);
    if (v != last) { edges++; last = v; }
    esp_rom_delay_us(1);
  }
  ESP_LOGI(TAG, "GPIO4 (GDO0) edges in ~20 ms: %d  (alive chip: hundreds or more; 0 = no clock)", edges);

  // Reset strobe (SRES = 0x30).
  bool ra, rb;
  uint8_t a, b;
  select(ra, rb);
  xfer(0x30, a, b);
  gpio_set_level(CS, 1);
  esp_rom_delay_us(2000);

  read_reg("PARTNUM", 0x30, 0x00);
  read_reg("VERSION", 0x31, 0x14);
  read_reg("IOCFG2", 0x00, 0x29);
  read_reg("IOCFG1", 0x01, 0x2E);
  read_reg("IOCFG0", 0x02, 0x3F);
  read_reg("FIFOTHR", 0x03, 0x07);
  read_reg("SYNC1", 0x04, 0xD3);
  read_reg("SYNC0", 0x05, 0x91);
}

}  // namespace cc1101diag
