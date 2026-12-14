#include "../components/vitodens/analysis.h"

#include <cassert>
#include <cstdio>

int main() {
  vitodens::BurnerWindow w;
  for (unsigned i = 0; i < 1600; i++) {
    w.add(0xffff0000u + 60000 * i, 100 + i / 10, i / 120.f);
    if (i < 60)
      assert(std::isnan(w.hour));
    else
      assert(w.hour == 6);
    if (i < 1440)
      assert(std::isnan(w.day));
    else
      assert(w.day == 144 && std::abs(w.minutes - 5.f) < 0.001f);
  }
  w.add(0xffff0000u + 60000 * 1610, 300, 15);
  assert(std::isnan(w.hour));
  vitodens::Efficiency e;
  assert(std::isnan(e.sample(0, 20, 0)));
  assert(std::isnan(e.sample(60000, 21, 0.5)));
  assert(std::abs(e.sample(120000, 26, 5) - 90) < 0.01);
  assert(std::isnan(e.sample(180000, 0, 6)));
  assert(std::isnan(e.sample(240000, 1, 7)));
  assert(std::isnan(e.sample(600000, 7, 10)));
  puts("PASS: rolling windows, clock rollover, gaps and efficiency");
}
