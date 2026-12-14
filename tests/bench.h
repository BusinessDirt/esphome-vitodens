#pragma once
#include <cassert>
#include <cstring>
#include <deque>
#include <vector>

#include "../components/vitodens/vitodens.h"
using namespace vitodens;
using Bytes = std::vector<uint8_t>;
struct Bench {
  Reader r;
  uint32_t now = 0;
  Bytes tx;
  unsigned writes = 0;
  std::deque<uint8_t> in;
  bool available() { return !in.empty(); }
  bool read_byte(uint8_t* b) {
    *b = in.front();
    in.pop_front();
    return true;
  }
  void write_byte(uint8_t b) { tx = {b}; }
  void write_array(const uint8_t* d, unsigned n) {
    tx.assign(d, d + n);
    if (n == 9 || n == 16) {
      assert(d[3] == 2);
      writes++;
    }
    if (n >= 8) {
      unsigned sum = 0;
      for (unsigned i = 1; i < n - 1; i++)
        sum += d[i];
      assert(uint8_t(sum) == d[n - 1]);
    }
  }
  void step(unsigned dt, Bytes data = {}) {
    now += dt;
    in.insert(in.end(), data.begin(), data.end());
    tx.clear();
    r.tick(now, *this, [](unsigned, float, const char*) {});
  }
  void block(const Bytes& data) {
    assert(tx.size() == 8 || tx.size() == 16);
    assert(data.size() == (tx[3] == 1 ? size_t(tx[6]) : 0));
    Bytes frame{6, 65, uint8_t(5 + data.size()), 1, tx[3], tx[4], tx[5], tx[6]};
    frame.insert(frame.end(), data.begin(), data.end());
    uint8_t sum = 0;
    for (size_t i = 2; i < frame.size(); ++i)
      sum += frame[i];
    frame.push_back(sum);
    step(30, frame);
  }
  void reply(unsigned raw, bool wrong = false) {
    assert(tx.size() == 8 || tx.size() == 9);
    unsigned n = tx[3] == 1 ? tx[6] : 0;
    Bytes b{6, 65, uint8_t(5 + n), 1, tx[3], tx[4], tx[5], tx[6]};
    if (wrong)
      b[6]++;
    for (unsigned j = 0; j < n; j++)
      b.push_back(uint8_t(raw >> (8 * j)));
    uint8_t check = 0;
    for (unsigned i = 2; i < b.size(); i++)
      check += b[i];
    b.push_back(check);
    step(50, b);
  }
  void start(unsigned code = 2, unsigned model = 0xcb20) {
    assert(!r.enable(now));
    step(4000);
    step(2100, {5});
    step(15, {6});
    step(10);
    reply(model);
    if (model != 0xcb20)
      return;
    for (int k = 0; k < 20 && !r.ready(now); k++) {
      step(200);
      if (tx.empty())
        continue;
      assert(tx.size() == 8);
      reply(tx[4] == 0x77 ? code : 1);
    }
    assert(!writes && !r.unlocked());
  }
  void prepare(unsigned i, float val, unsigned old) {
    assert(r.request(i, val, now));
    assert(!r.request(i, val, now));
    step(200);
    assert(tx.size() == 8 && tx[3] == 1);
    assert(tx[4] * 256 + tx[5] == points[i].address);
    reply(old);
  }
};
