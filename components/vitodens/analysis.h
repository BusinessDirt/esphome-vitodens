#pragma once
#include <cmath>
#include <cstdint>

namespace vitodens {
// Store one cumulative snapshot per minute. A missing interval is not a
// zero-start interval. Restart the window after an outage or counter reset.
struct BurnerWindow {
  struct Sample {
    uint32_t at, starts;
    float hours;
  };
  static constexpr unsigned capacity = 1442;
  Sample history[capacity]{};
  unsigned next = 0, size = 0;
  float hour = NAN, day = NAN, minutes = NAN;
  const Sample& ago(unsigned n) const { return history[(next + capacity - 1 - n) % capacity]; }
  void add(uint32_t now, uint32_t starts, float hours) {
    if (size && (now - ago(0).at > 150000 || starts < ago(0).starts || hours < ago(0).hours))
      size = 0;
    if (size && now - ago(0).at < 60000)
      return;
    history[next] = {now, starts, hours};
    next = (next + 1) % capacity;
    if (size < capacity)
      ++size;
    hour = day = minutes = NAN;
    for (unsigned i = 1; i < size; ++i) {
      auto& past = ago(i);
      if (now - past.at >= 3600000 && std::isnan(hour))
        hour = starts - past.starts;
      if (now - past.at >= 86400000) {
        day = starts - past.starts;
        if (day > 0)
          minutes = 60.f * (hours - past.hours) / day;
        break;
      }
    }
  }
};

// Pair energy deltas over the same observation period. Ignore partial
// kWh at startup by waiting for the first gas counter transition.
struct Efficiency {
  bool seen = false, measuring = false;
  unsigned previous = 0, base = 0;
  double initial = 0;
  uint32_t last = 0;
  float sample(uint32_t now, unsigned gas, double heat) {
    if (!seen || gas < previous || now - last > 150000)
      measuring = false;
    else if (!measuring && gas > previous) {
      base = gas;
      initial = heat;
      measuring = true;
    }
    last = now;
    previous = gas;
    seen = true;
    return measuring && gas - base >= 5 ? float(100 * (heat - initial) / (gas - base)) : NAN;
  }
};
}  // namespace vitodens
