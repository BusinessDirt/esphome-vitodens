#include "bench.h"

static void reconnect(Bench& b) {
  b.step(5100);
  b.step(2100, {5});
  b.step(15, {6});
  b.step(10);
  b.reply(0xcb20);
  for (unsigned j = 0; j < 2; ++j) {
    b.step(3500);
    assert(b.tx.size() == 8 && b.tx[4] == 0x77);
    b.reply(2);
  }
  assert(b.r.ready(b.now));
}

int main() {
  ElectricityDay day;
  assert(std::fabs(day.update(320) - 0.320) < 1e-6);
  assert(std::isnan(day.update(0)));
  assert(std::fabs(day.update(321) - 0.321) < 1e-6);
  assert(std::isnan(day.update(UINT32_MAX)));
  assert(std::isnan(day.update(0)));
  assert(std::fabs(day.update(1) - 0.001) < 1e-6);
  assert(std::isnan(electricity_kwh(24001)));

  Bench b;
  b.start();
  assert(b.r.enable(b.now) && !b.r.read_power(b.now, false, true));
  b.r.lock();
  assert(b.r.read_power(b.now, false, true));
  b.step(210);
  assert(b.tx[3] == 1 && b.tx[4] == 0x92 && b.tx[5] == 0x68 && b.tx[6] == 4);
  b.block({0x34, 0x01, 0, 0});
  assert(electricity_wh(b.r.payload()) == 308);
  assert(b.r.read_power(b.now, true, true));
  b.step(210);
  assert(b.tx[4] == 0x92 && b.tx[5] == 0x6C);
  b.step(1900);
  reconnect(b);
  assert(!b.r.read_power(b.now, true, true));
  assert(b.r.read_power(b.now, false, true));
  b.step(210);
  b.block({0x35, 0x01, 0, 0});
  assert(b.r.read_power(b.now, true));
  b.step(210);
  b.block({0x09, 0x03, 0, 0});
  assert(electricity_wh(b.r.payload()) == 777);
  assert(b.r.read_power(b.now, true, true));
  assert(b.writes == 0);
  puts("PASS: electricity polling, units, midnight reset, timeouts and manual recovery");
}
