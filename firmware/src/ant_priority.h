#pragma once
#include <stdint.h>

// Category bits in HR, speed, cadence, power order.
struct AntPriority {
  uint8_t targets = 0;
  bool riding = false;
  uint32_t start = 0;
  bool fast = false;

  static bool needsBle(int category, bool pairedAnt, uint8_t fresh, bool active, bool foot) {
    if (active && foot && category != 0) return false;
    return !pairedAnt || !(fresh & (1<<category));
  }

  bool update(uint32_t now, uint8_t bound, uint8_t fresh, bool active, bool foot) {
    const uint8_t wanted = active && foot ? (bound & 1) : bound;
    if (wanted != targets || active != riding) {
      targets = wanted;
      riding = active;
      start = now;
      fast = wanted != 0;
    }
    if (!(wanted & ~fresh) || now - start >= 4000U) fast = false;
    return fast;
  }
};
