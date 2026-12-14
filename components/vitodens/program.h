#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace vitodens {
// The timer format uses five hour bits and three ten-minute bits.
// Each day contains up to four pairs. FF marks unused slots.
struct DayPlan {
  uint8_t bytes[8]{};
  static int minute(uint8_t b) {
    if (b > 192 || (b & 7) > 5)
      return -1;
    return 60 * (b >> 3) + 10 * (b & 7);
  }
  bool valid() const {
    int end = 0;
    bool empty = false;
    for (unsigned i = 0; i < 8; i += 2) {
      if (bytes[i] == 255 && bytes[i + 1] == 255) {
        empty = true;
        continue;
      }
      int from = minute(bytes[i]), to = minute(bytes[i + 1]);
      if (empty || from < end || to <= from)
        return false;
      end = to;
    }
    return true;
  }
  bool parse(const char* s) {
    memset(bytes, 255, 8);
    const auto len = strlen(s);
    if (!len || len > 47 || (len + 1) % 12)
      return false;
    for (unsigned i = 0; i < len; i += 6) {
      for (unsigned j : {0u, 1u, 3u})
        if (s[i + j] < '0' || s[i + j] > '9')
          return false;
      if (s[i + 2] != ':' || s[i + 4] != '0' || s[i + 3] > '5')
        return false;
      if (i + 5 < len && s[i + 5] != (i % 12 == 0 ? '-' : ','))
        return false;
      unsigned hour = 10 * (s[i] - '0') + s[i + 1] - '0';
      if (hour > 24)
        return false;
      bytes[i / 6] = 8 * hour + s[i + 3] - '0';
    }
    return valid();
  }
  void format(char* out, size_t size) const {
    size_t used = 0;
    out[0] = 0;
    for (unsigned i = 0; i < 8 && bytes[i] != 255 && used < size; i++) {
      const int m = minute(bytes[i]);
      used += snprintf(out + used, size - used, "%s%02d:%02d",
                       i == 0  ? ""
                       : i % 2 ? "-"
                               : ",",
                       m / 60, m % 60);
    }
    if (!used)
      snprintf(out, size, "--");
  }
};

struct Extra {
  enum class Task { idle, read, compare, send, sent, verify };
  Task task = Task::idle;
  uint16_t address = 0, snapshot = 0;
  uint8_t length = 0;
  uint32_t started = 0, captured = 0;
  DayPlan before{}, desired{};
  bool busy() const { return task != Task::idle; }
  bool writing() const { return busy() && task != Task::read; }
  bool committed() const { return task == Task::sent || task == Task::verify; }
  static uint16_t timer(unsigned group, unsigned day) {
    return group < 3 && day < 7 ? 0x2000 + group * 256 + day * 8 : 0;
  }
};
}  // namespace vitodens
