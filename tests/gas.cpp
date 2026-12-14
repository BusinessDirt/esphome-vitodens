#include <cassert>

#include "../components/vitodens/vitodens.h"
int main() {
  using namespace vitodens;
  static_assert(points[gas_start].address == 0x9004 && points[gas_start + 1].address == 0x9138);
  static_assert(points[gas_today].address == 0x9000 && points[gas_today + 1].address == 0x9134);
  GasDay g;
  assert(!g.update(31, 8));
  assert(g.update(31, 8) && g.total() == 39);
  assert(g.update(32, 8) && g.total() == 40);
  assert(!g.update(UINT32_MAX, 0) && !g.update(800, 300));
  assert(!g.update(0, 8) && g.total() == 40);
  assert(g.update(32, 8) && g.total() == 40);
  assert(!g.update(32, 0) && !g.update(0, 0));
  assert(g.update(0, 0) && g.total() == 0);
  assert(g.update(0, 1) && g.total() == 1);
  puts("PASS: HO2B daily gas startup, invalid data, transient drop and rollover");
}
