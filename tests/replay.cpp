#include <cassert>
#include <cstdio>
#include <deque>
#include <vector>

#include "../components/vitodens/vitodens.h"
using Bytes = std::vector<uint8_t>;
struct Fake {
  std::deque<uint8_t> in;
  Bytes tx;
  bool available() { return !in.empty(); }
  bool read_byte(uint8_t* b) {
    *b = in.front();
    in.pop_front();
    return true;
  }
  void write_array(const uint8_t* d, unsigned len) { tx.assign(d, d + len); }
  void write_byte(uint8_t b) { tx = {b}; }
};
int main() {
  vitodens::Reader reader;
  Fake f;
  float results[vitodens::count] = {};
  uint32_t t = 0;
  auto step = [&](unsigned dt, Bytes b = {}) {
    t += dt;
    f.in.insert(f.in.end(), b.begin(), b.end());
    reader.tick(t, f, [&](unsigned i, float v, const char*) { results[i] = v; });
  };
  auto handshake = [&]() {
    assert(f.tx == Bytes{4});
    step(2000, {5});
    assert(f.tx == Bytes({22, 0, 0}));
    step(20, {6});
    step(10);
    assert(f.tx == Bytes({65, 5, 0, 1, 0, 248, 2, 0}));
    for (auto b : Bytes{6, 65, 7, 1, 1, 0, 248, 2, 32, 203, 238})
      step(5, {b});
    assert(f.tx == Bytes{6} && results[0] == 0x20cb);
  };
  step(4000);
  handshake();
  vitodens::Detection d;
  for (unsigned code = 1; code <= 10; code++) {
    assert(!d.observe(code));
    assert(d.observe(code));
  }
  assert(!d.observe(0) && !d.observe(255) && !d.observe(11));
  using namespace vitodens;
  assert(!mode_name(9) && mode_name(0) && mode_name(1) && mode_name(2));
  Schedule sched;
  assert(sched.select(4000) == schema);
  sched.finish(schema, 4000, false);
  assert(sched.select(9000) == schema + 1);
  sched.finish(schema + 1, 9000, true, 2);
  assert(!sched.hk1());
  sched.finish(schema + 1, 12000, true, 2);
  assert(sched.hk1());
  sched.finish(schema + 1, 312000, true, 6);
  assert(!sched.hk1());
  // Synthetic measurements; handshake based on the recorded 20CB trace.
  unsigned data[] = {0,  0xff85, 400, 510,  370, 3100, 25, 48,  0,   1, 1234, 3600000, 53,
                     21, 17,     14,  0xfd, 2,   1,    0,  430, 715, 0, 0xe1, 2};
  static_assert(sizeof(data) / sizeof(data[0]) == schema + 1);
  unsigned seen[count] = {}, last[count] = {}, worst[count] = {};
  const unsigned start = t;
  while (t - start < 620000) {
    step(10);
    if (f.tx.size() != 8)
      continue;
    assert(f.tx[0] == 65 && f.tx[1] == 5 && !f.tx[2] && f.tx[3] == 1);
    uint8_t sum = 0;
    for (int j = 1; j < 7; j++)
      sum += f.tx[j];
    assert(sum == f.tx[7]);
    unsigned i = 1;
    while (i <= schema && points[i].address != (f.tx[4] * 256 + f.tx[5]))
      ++i;
    assert(i <= schema && points[i].bytes == f.tx[6]);
    if (i >= 13 && i <= 19)
      assert(seen[schema] >= 2);
    if (!seen[i])
      assert(t - start < 12000);
    if (seen[i] && i < schema) {
      auto delta = t - last[i];
      assert(delta >= periods[i] * 1000 && delta < periods[i] * 1000 + 3000);
      if (delta > worst[i])
        worst[i] = delta;
    }
    last[i] = t;
    ++seen[i];
    auto n = points[i].bytes;
    Bytes r{65, uint8_t(n + 5), 1, 1, f.tx[4], f.tx[5], n};
    for (unsigned j = 0; j < n; j++)
      r.push_back(uint8_t(data[i] >> (8 * j)));
    sum = 0;
    for (unsigned j = 1; j < r.size(); j++)
      sum += r[j];
    r.push_back(sum);
    step(20, {6});
    for (auto b : r)
      step(5, {b});
    assert(f.tx == Bytes{6} && std::isfinite(results[i]));
  }
  for (unsigned i = 1; i <= schema; i++) {
    assert(seen[i] >= 3);
    printf("%04X read %u, max interval %u ms\n", points[i].address, seen[i], worst[i]);
  }
  assert(results[16] == -3 && results[21] == 715 && results[23] == 225);
  assert(std::abs(results[1] + 12.3) < 0.001 && results[11] == 1000.f);
  assert(f.tx.size() != 8);
  assert(reader.probe_gas(t));
  assert(!reader.probe_gas(t) && !reader.enable(t));
  for (unsigned i = gas_start; i < count; ++i) {
    step(250);
    assert(f.tx.size() == 8 && f.tx[3] == 1 && f.tx[6] == 4);
    assert(f.tx[4] * 256 + f.tx[5] == points[i].address);
    Bytes r{65, 9, 1, 1, f.tx[4], f.tx[5], 4, 1, 2, 3, 4};
    uint8_t sum = 0;
    for (unsigned j = 1; j < r.size(); j++)
      sum += r[j];
    r.push_back(sum);
    step(20, r);
    assert(f.tx == Bytes{6} && reader.gas_value() == 0x04030201);
  }
  assert(reader.probe_gas(t, true));
  step(250);
  assert(f.tx.size() == 8 && f.tx[3] == 1 && f.tx[4] == 0x90 && f.tx[5] == 0);
  step(20, {65, 9, 1, 1, 0x90, 0, 4, 17, 0, 0, 0, 0xB0});
  assert(f.tx == Bytes{6} && reader.gas_value() == 17);
  step(250);
  assert(f.tx.size() == 8 && f.tx[3] == 1 && f.tx[4] == 0x91 && f.tx[5] == 0x34);
  step(1900);
  assert(std::isnan(results[gas_today + 1]) && std::isnan(results[0]));
  assert(!reader.probe_gas(t, true));
  step(5000);
  handshake();
  // Schema must be confirmed again after a timeout.
  for (int j = 0; j < 2; ++j) {
    step(3500);
    assert(f.tx.size() == 8 && f.tx[4] == 0x77);
    step(20, {65, 6, 1, 1, 0x77, 0, 1, 2, 0x82});
  }
  assert(reader.enable(t) && !reader.probe_gas(t));
  reader.lock();
  for (int j = 0; j < 3; j++) {
    for (int k = 0; k < 700 && f.tx.size() != 8; k++)
      step(10);
    assert(f.tx.size() == 8);
    if (j == 0)
      step(20, {65, 7, 1, 1, 8, 0, 2, 0, 0, 0});
    if (j == 1)
      step(1900);
    if (j == 2)
      step(20, {0x15});
    assert(std::isnan(results[0]));
    step(5000);
    handshake();
  }
  puts("PASS: schema, 23 data points, timing, errors and reconnect");
}
