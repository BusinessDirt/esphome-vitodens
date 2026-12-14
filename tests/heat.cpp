#include <cassert>

#include "../components/vitodens/vitodens.h"
int main() {
  vitodens::HeatEstimate h;
  auto read = [&](uint32_t t, float flow) {
    assert(!h.sample(2, 42, t));
    assert(!h.sample(5, 34, t + 1000));
    assert(h.sample(21, flow, t + 2000));
  };
  read(0, 250);
  assert(std::fabs(h.kw - 2.326) < 1e-5 && h.kwh == 0);
  read(15000, 250);
  assert(std::fabs(h.kwh - 2.326 / 240) < 1e-7);
  double before = h.kwh;
  read(90000, 250);
  assert(h.kwh == before);
  assert(h.reset() && !h.reset());
  read(105000, 0);
  assert(h.kw == 0 && h.kwh == before);
  h.reset();
  assert(!h.sample(2, 40, 1000));
  assert(!h.sample(5, 42, 30000));
  assert(!h.sample(21, 100, 31000));
  assert(h.sample(2, 40, 32000) && h.kw == 0);
  h.reset();
  read(UINT32_MAX - 9000, 250);
  read(5999, 250);
  assert(std::fabs(h.kwh - before * 2) < 1e-7);
  puts("PASS: heat estimate, time gaps, reset, no flow, reverse delta and rollover");
}
