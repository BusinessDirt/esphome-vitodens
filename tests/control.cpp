#include "bench.h"
int main() {
  Bench bad;
  bad.start(6);
  assert(!bad.r.enable(bad.now));
  Bench model;
  model.start(2, 0xaa20);
  assert(!model.r.enable(model.now));
  const float desired[] = {51, 20, 15, 1.4f, -2, 2, 1, 1};
  const unsigned before[] = {50, 19, 12, 11, 1, 1, 0, 0};
  const unsigned after[] = {51, 20, 15, 14, 254, 2, 1, 1};
  for (unsigned i = 12; i <= 19; i++) {
    Bench b;
    b.start();
    assert(!b.r.request(i, desired[i - 12], b.now));
    assert(b.r.enable(b.now));
    b.prepare(i, desired[i - 12], before[i - 12]);
    b.step(200);
    assert(b.writes == 1 && b.tx[7] == after[i - 12] &&
           b.tx[4] * 256 + b.tx[5] == points[i].address);
    if (i == 17)
      assert(b.tx == Bytes({65, 6, 0, 2, 35, 35, 1, 2, 81}));
    b.reply(0);
    b.step(600);
    assert(b.tx.size() == 8 && b.tx[3] == 1);
    b.reply(after[i - 12]);
    assert(b.r.unlocked() && strstr(b.r.notification(), "bestätigt"));
    b.prepare(i, desired[i - 12], after[i - 12]);
    b.step(200);
    assert(b.writes == 1);
  }
  for (int fault = 0; fault < 6; fault++) {
    Bench b;
    b.start();
    assert(b.r.enable(b.now));
    for (unsigned i : {0u, 11u, 20u, 24u, 999u})
      assert(!b.r.request(i, 0, b.now));
    assert(!b.r.request(12, 49, b.now) && !b.r.request(13, NAN, b.now) &&
           !b.r.request(15, 1.25, b.now) && !b.r.request(17, 3, b.now));
    b.prepare(13, 20, 19);
    if (fault == 0)
      b.r.lock();
    if (fault == 1)
      b.step(300000);
    b.step(200);
    if (fault < 2) {
      assert(!b.writes && !b.r.unlocked());
      continue;
    }
    if (fault == 2)
      b.step(1801);
    if (fault == 3)
      b.reply(0, true);
    if (fault == 4) {
      b.reply(0);
      b.step(600);
      b.reply(19);
    }
    if (fault == 5) {
      b.r.lock();
      b.reply(0);
      b.step(600);
      b.reply(20);
    }
    assert(!b.r.unlocked());
    if (fault == 2 || fault == 3) {
      assert(strstr(b.r.notification(), "unklar"));
      b.step(5000);
      b.step(2050, {5});
      b.step(20, {6});
      b.step(10);
      b.reply(0xcb20);
      assert(!b.r.enable(b.now));
      for (int k = 0; k < 32; k++) {
        b.step(200);
        if (b.tx.empty())
          continue;
        assert(b.tx.size() == 8 && b.tx[3] == 1);
        b.reply(b.tx[4] == 0x77 ? 2 : 1);
      }
      assert(b.r.ready(b.now) && !b.r.unlocked());
    }
    assert(b.writes == 1);
  }
  puts(
      "PASS: lock, schema, model, 8 controls, signed offset, range/grid, no-op, busy, expiry, "
      "cancellation, timeout, wrong address, mismatch, no replay");
}
