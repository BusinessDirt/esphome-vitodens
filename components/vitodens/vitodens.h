#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "analysis.h"
#include "program.h"

namespace vitodens {
inline bool english = false;
inline const char* tr(const char* de, const char* en) { return english ? en : de; }

// Estimate water-side heat only. Never count a disconnected interval.
struct HeatEstimate {
  float kw = NAN;
  double kwh = 0;
  bool reset() {
    bool had_sample = std::isfinite(kw);
    kw = NAN;
    mask = 0;
    return had_sample;
  }
  bool stale(uint32_t now) const {
    return (std::isfinite(kw) && now - last > 35000u) || (mask && now - first > 25000u);
  }
  bool sample(unsigned index, float value, uint32_t now) {
    if (stale(now))
      reset();
    if (!mask)
      first = now;
    switch (index) {
      case 2:
        boiler = value;
        mask |= 1;
        break;
      case 5:
        return_temp = value;
        mask |= 2;
        break;
      case 21:
        flow = value;
        mask |= 4;
        break;
      default:
        return false;
    }
    if (mask != 7)
      return false;
    mask = 0;
    const float next = 0.001163f * flow * std::fmax(0.f, boiler - return_temp);
    if (std::isfinite(kw))
      kwh += (kw + next) * 0.5 * (now - last) / 3600000.0;
    last = now;
    kw = next;
    return true;
  }

 private:
  uint32_t first = 0, last = 0;
  unsigned mask = 0;
  float boiler = 0, return_temp = 0, flow = 0;
};

struct Point {
  uint16_t address;
  uint8_t bytes;
  float scale, low, high;
};
inline constexpr Point points[] = {{0x00F8, 2, 1, 0, 0},  // Kennung, Big Endian
                                   {0x0800, 2, .1f, -60, 70},
                                   {0x0802, 2, .1f, 0, 130},
                                   {0x0804, 2, .1f, 0, 110},
                                   {0x0808, 2, .1f, 0, 250},
                                   {0x0C20, 2, .01f, 0, 130},
                                   {0x55D3, 1, 1, 0, 100},
                                   {0x0A3C, 1, 1, 0, 100},
                                   {0x6513, 1, 1, 0, 1},
                                   {0x6515, 1, 1, 0, 1},
                                   {0x088A, 4, 1, 0, 1e9f},
                                   {0x08A7, 4, 1.f / 3600, 0, 500000},
                                   {0x6300, 1, 1, 0, 100},
                                   {0x2306, 1, 1, 3, 37},
                                   {0x2307, 1, 1, 3, 37},
                                   {0x27D3, 1, .1f, .2f, 3.5f},
                                   {0x27D4, 1, 1, -13, 40},
                                   {0x2323, 1, 1, 0, 255},
                                   {0x2331, 1, 1, 0, 1},
                                   {0x2330, 1, 1, 0, 1},
                                   {0x555A, 2, .1f, 0, 130},
                                   {0x0C24, 2, 1, 0, 65534},
                                   {0x0884, 1, 1, 0, 1},
                                   {0x5738, 1, 1, 0, 255},
                                   {0x7700, 1, 1, 0, 255},
                                   {0x7700, 2, 1, 0, 65535},
                                   // HO2B daily gas in kWh. Yesterday first, then today.
                                   {0x9004, 4, 1, 0, 4294967296.f},
                                   {0x9138, 4, 1, 0, 4294967296.f},
                                   {0x9000, 4, 1, 0, 4294967296.f},
                                   {0x9134, 4, 1, 0, 4294967296.f}};
inline constexpr unsigned count = sizeof(points) / sizeof(Point);

inline constexpr unsigned gas_start = count - 4;
inline constexpr unsigned gas_today = gas_start + 2;

// Require two consistent samples on startup and after a decrease. Never
// publish a partial pair or mix old and new values across a failed read.
struct GasDay {
  uint32_t heating = 0, water = 0;
  bool pending = false, started = false;
  uint32_t total() const { return heating + water; }
  bool update(uint32_t h, uint32_t w) {
    // Sanity ceiling for this residential boiler, including all-ones markers.
    if (h > 1000 || w > 1000 || h + w > 1000) {
      pending = false;
      return false;
    }
    if (!started || h < heating || w < water) {
      if (!pending || h != candidate_h || w != candidate_w) {
        candidate_h = h;
        candidate_w = w;
        pending = true;
        return false;
      }
    }
    pending = false;
    started = true;
    heating = h;
    water = w;
    return true;
  }

 private:
  uint32_t candidate_h = 0, candidate_w = 0;
};
inline constexpr unsigned schema = gas_start - 2;
inline constexpr const char* layout(unsigned code) {
  switch (code) {
    case 1:
    case 2:
      return tr("1 Heizkreis | HK1 (A1)", "1 heating circuit | HC1 (A1)");
    case 3:
    case 4:
      return tr("1 Heizkreis | HK2 (M2)", "1 heating circuit | HC2 (M2)");
    case 5:
    case 6:
      return tr("2 Heizkreise | HK1 (A1) + HK2 (M2)", "2 heating circuits | HC1 (A1) + HC2 (M2)");
    case 7:
    case 8:
      return tr("2 Heizkreise | HK2 (M2) + HK3 (M3)", "2 heating circuits | HC2 (M2) + HC3 (M3)");
    case 9:
    case 10:
      return tr("3 Heizkreise | HK1 (A1) + HK2 (M2) + HK3 (M3)",
                "3 heating circuits | HC1 (A1) + HC2 (M2) + HC3 (M3)");
    default:
      return nullptr;
  }
}
class Detection {
  unsigned previous = 0;

 public:
  const char* observe(unsigned code) {
    const char* name = layout(code);
    bool confirmed = name && code == previous;
    previous = name ? code : 0;
    return confirmed ? name : nullptr;
  }
};

inline constexpr unsigned periods[] = {0,  15, 15, 15,  15,  15, 5,  5,  5,  5,  60, 60,
                                       30, 30, 30, 300, 300, 30, 30, 30, 30, 15, 30, 30};
static_assert(sizeof(periods) / sizeof(periods[0]) == schema);
inline const char* mode_name(unsigned code) {
  switch (code) {
    case 0:
      return tr("Abschaltbetrieb", "Standby");
    case 1:
      return tr("Nur Warmwasser", "Hot water only");
    case 2:
      return tr("Heizen und Warmwasser", "Heating and hot water");
    default:
      return nullptr;
  }
}
class Schedule {
  uint32_t last[schema]{}, pause[schema]{};
  unsigned probe = schema, previous = 0;
  bool enabled = false;

 public:
  void disconnect() {
    if (previous == 2) {
      previous = 0;
      pause[0] = 0;
    }
    enabled = false;
  }
  bool hk1() const { return enabled; }
  unsigned select(uint32_t now) const {
    // Index zero in this array schedules the shared schema probe.
    if (uint32_t(now - last[0]) >= pause[0])
      return probe;
    unsigned best = 0;
    uint32_t overdue = 0;
    for (unsigned i = 1; i < schema; i++) {
      if (i >= 13 && i <= 19 && !enabled)
        continue;
      const uint32_t age = now - last[i];
      if (age >= pause[i] && (!best || age - pause[i] > overdue)) {
        best = i;
        overdue = age - pause[i];
      }
    }
    return best;
  }
  void finish(unsigned i, uint32_t now, bool ok, unsigned code = 0) {
    if (i >= schema) {
      last[0] = now;
      if (!ok) {
        pause[0] = probe == schema ? 5000 : 300000;
        probe = probe == schema ? schema + 1 : schema;
        previous = 0;
        enabled = false;
        return;
      }
      enabled = (code == 2 && previous == 2);
      pause[0] = (previous == code && layout(code)) ? 300000 : layout(code) ? 3000 : 60000;
      previous = layout(code) ? code : 0;
    } else if (i) {
      last[i] = now;
      pause[i] = ok ? periods[i] * 1000u : (i >= 13 ? 300000u : 30000u);
    }
  }
};

// A command must match index, address, width, limits and grid.
inline bool encode(unsigned i, float v, uint8_t& raw) {
  if (!std::isfinite(v) || i < 12 || i > 19 || points[i].bytes != 1)
    return false;
  constexpr uint16_t allowed[] = {0x6300, 0x2306, 0x2307, 0x27D3, 0x27D4, 0x2323, 0x2331, 0x2330};
  constexpr float low[] = {50, 3, 3, .2f, -13, 0, 0, 0};
  constexpr float high[] = {60, 37, 37, 3.5f, 40, 2, 1, 1};
  unsigned k = i - 12;
  if (points[i].address != allowed[k] || v < low[k] || v > high[k])
    return false;
  float n = (i == 15 ? 10.f * v : v);
  if (std::fabs(n - std::round(n)) > 0.0001f)
    return false;
  raw = static_cast<uint8_t>(int(std::round(n)));
  return true;
}

class Reader {
  enum class Phase { rest, ready, init, request, receive };
  Phase phase = Phase::rest;
  uint32_t since = 0, delay_ms = 4000;
  unsigned index = 0, used = 0;
  Schedule schedule;
  using Task = Extra::Task;
  Extra extra;
  uint32_t errors = 0, success = 0;
  // A controller may support one daily register but not the other. Suspend
  // only the failing automatic query until a manual read succeeds or reboot.
  bool electricity_paused[2]{};
  bool begin_extra(uint32_t now, uint16_t address, uint8_t length) {
    if (index == count || !address || !ready(now) || job != Job::none || gas_next || extra.busy())
      return false;
    extra.task = Task::read;
    extra.address = address;
    extra.length = length;
    extra.started = now;
    return true;
  }
  // An eight-byte write is allowed only after a recent, valid read of this
  // exact day and a second matching read. No writes to diagnostic registers.
  void extra_reply(uint32_t now) {
    DayPlan actual;
    memcpy(actual.bytes, buf + 7, 8);
    if (!actual.valid()) {
      extra.snapshot = 0;
      if (extra.writing())
        armed = false;
      note(tr("Ungültiges Zeitprogramm", "Invalid schedule"));
    } else if (extra.task == Task::compare) {
      if (memcmp(actual.bytes, extra.before.bytes, 8)) {
        armed = false;
        note(tr("Zeitprogramm geändert, erneut lesen", "Schedule changed, read again"));
      } else if (!memcmp(actual.bytes, extra.desired.bytes, 8))
        note(tr("Bereits eingestellt", "Already set"));
      else {
        extra.task = Task::send;
        return;
      }
      extra.snapshot = 0;
    } else if (extra.task == Task::read || extra.task == Task::verify) {
      if (extra.task == Task::verify) {
        armed = false;
        note(!memcmp(actual.bytes, extra.desired.bytes, 8)
                 ? tr("Rücklesung bestätigt, gesperrt", "Readback confirmed, locked")
                 : tr("Rücklesung weicht ab. Anzeige prüfen. Gesperrt",
                      "Readback mismatch. Check display. Locked"));
      }
      extra.snapshot = extra.address;
      extra.before = actual;
      extra.captured = now;
    }
    extra.task = Task::idle;
  }
  unsigned gas_next = 0;
  uint32_t gas_raw = 0;
  enum class Job { none, queued, pre, send, sent, verify, check };
  Job job = Job::none;
  unsigned target = 0;
  uint8_t wanted = 0;
  bool armed = false, connected = false;
  uint32_t opened = 0, ordered = 0, last_good = 0;
  char status_[150] = {};
  bool dirty = true;
  void note(const char* msg, unsigned i = 0) {
    if (i > 0 && i < schema)
      std::snprintf(status_, sizeof(status_), "0x%04X | %s", unsigned(points[i].address), msg);
    else
      std::snprintf(status_, sizeof(status_), "%s", msg);
    dirty = true;
  }
  void stop_job(const char* why) {
    note(why, target);
    armed = false;
    job = Job::none;
  }
  bool in_flight() const { return job == Job::sent || job == Job::verify || job == Job::check; }
  uint8_t buf[32]{};
  void wait(Phase p, uint32_t now, uint32_t ms) {
    phase = p;
    since = now;
    delay_ms = ms;
    used = 0;
  }
  static uint8_t sum(const uint8_t* b, unsigned n) {
    uint8_t s = 0;
    for (unsigned i = 1; i + 1 < n; i++)
      s += b[i];
    return s;
  }

 public:
  uint32_t failures() const { return errors; }
  uint32_t responses() const { return success; }
  uint16_t extra_address() const { return extra.address; }
  const uint8_t* payload() const { return buf + 7; }
  bool read_day(uint32_t now, unsigned group, unsigned day) {
    if (!begin_extra(now, Extra::timer(group, day), 8))
      return false;
    extra.snapshot = 0;
    return true;
  }
  bool read_fault(uint32_t now, unsigned slot) {
    return slot < 10 && begin_extra(now, 0x7507 + slot * 9, 9);
  }
  bool read_power(uint32_t now, bool yesterday, bool automatic = false) {
    if (automatic && (armed || electricity_paused[yesterday]))
      return false;
    return begin_extra(now, yesterday ? 0x926C : 0x9268, 4);
  }
  bool write_day(uint32_t now, unsigned group, unsigned day, const char* text) {
    const uint16_t a = Extra::timer(group, day);
    DayPlan desired;
    if (!armed || now - opened >= 300000 || !a || a != extra.snapshot ||
        now - extra.captured >= 300000 || !desired.parse(text) || !begin_extra(now, a, 8))
      return false;
    extra.task = Task::compare;
    extra.desired = desired;
    note(tr("Prüfe aktuellen Wert", "Checking current value"));
    return true;
  }
  const char* notification() {
    if (!dirty)
      return nullptr;
    dirty = false;
    return *status_ ? status_ : tr("Schreibzugriff gesperrt", "Writes locked");
  }
  bool unlocked() const { return armed; }
  bool ready(uint32_t now) const {
    return connected && schedule.hk1() && uint32_t(now - last_good) < 10000;
  }
  void lock() {
    armed = false;
    if (extra.writing() && !extra.committed())
      extra.task = Task::idle;
    if (in_flight() || extra.committed()) {
      note(tr("Gesperrt, Rücklesung läuft", "Locked, verifying"), target);
      return;
    }
    job = Job::none;
    note(tr("Schreibzugriff gesperrt", "Writes locked"));
  }
  uint32_t gas_value() const { return gas_raw; }
  bool probe_gas(uint32_t now, bool today_only = false) {
    if (index == count || !ready(now) || armed || job != Job::none || gas_next || extra.busy())
      return false;
    gas_next = today_only ? gas_today : gas_start;
    return true;
  }
  bool enable(uint32_t now) {
    if (index == count || gas_next || extra.busy())
      return false;
    if (!ready(now) || job != Job::none) {
      note(tr("Freigabe abgelehnt: Verbindung, Schema oder Auftrag prüfen",
              "Unlock rejected. Check link, layout and pending requests"));
      return false;
    }
    armed = true;
    opened = now;
    note(tr("Freigegeben für 5 Minuten", "Unlocked for 5 minutes"));
    return true;
  }
  bool request(unsigned i, float v, uint32_t now) {
    if (job != Job::none || extra.busy()) {
      note(tr("Abgelehnt: Auftrag läuft bereits", "Rejected. Request in progress"));
      return false;
    }
    if (!armed || !ready(now) || uint32_t(now - opened) >= 300000) {
      armed = false;
      note(tr("Abgelehnt: Schreibzugriff gesperrt", "Rejected. Writes locked"));
      return false;
    }
    if (!encode(i, v, wanted)) {
      note(tr("Abgelehnt: Wert oder Register ungültig", "Rejected. Invalid value or register"));
      return false;
    }
    target = i;
    ordered = now;
    job = Job::queued;
    note(tr("Prüfe aktuellen Wert", "Checking current value"), target);
    return true;
  }
  // report(index, value, status). Index 0 is the link and device ID.
  template <class Port, class Report>
  void tick(uint32_t now, Port& port, Report report) {
    if (armed && (uint32_t(now - opened) >= 300000 || !ready(now)))
      lock();
    if (job != Job::none && !in_flight() && uint32_t(now - ordered) > 4000)
      stop_job(tr("Auftrag abgelaufen", "Request expired"));
    if (extra.writing() && !extra.committed() && now - extra.started > 4000)
      lock();
    auto lost = [&](const char* why) {
      ++errors;
      if (extra.committed())
        stop_job(tr("Ergebnis unklar. Anzeige prüfen. Gesperrt",
                    "Unknown result. Check display. Locked"));
      if (phase == Phase::receive && index == count &&
          (extra.address == 0x9268 || extra.address == 0x926C))
        electricity_paused[extra.address == 0x926C] = true;
      extra = Extra{};
      gas_next = 0;
      connected = false;
      schedule.disconnect();
      if (in_flight())
        stop_job(tr("Ergebnis unklar. Anzeige prüfen. Gesperrt",
                    "Unknown result. Check display. Locked"));
      else if (armed || job != Job::none)
        stop_job(tr("Verbindung unterbrochen. Gesperrt", "Disconnected. Locked"));
      if (phase == Phase::receive && index != 0 && index < count) {
        if (index < gas_start)
          schedule.finish(index, now, false);
        report(index, NAN, why);
      }
      report(0, NAN, why);
      wait(Phase::rest, now, 5000);
    };
    for (int budget = 64; budget > 0 && port.available(); --budget) {
      uint8_t b;
      if (!port.read_byte(&b))
        break;
      if (phase == Phase::ready && b == 5) {
        const uint8_t init[] = {0x16, 0, 0};
        port.write_array(init, 3);
        wait(Phase::init, now, 1500);
      } else if (phase == Phase::init && b == 6) {
        index = 0;
        wait(Phase::request, now, 10);
      } else if (phase == Phase::receive) {
        if (!used && b != 0x41) {
          if (b == 0x15 || b == 5) {
            lost("NAK/ENQ");
            return;
          }
          continue;  // includes command ACK
        }
        buf[used++] = b;
        if (used < 2)
          continue;
        const unsigned total = buf[1] + 3u;
        if (total < 4 || total > sizeof(buf)) {
          lost(tr("Rahmenlänge", "Frame length"));
          return;
        }
        if (used < total)
          continue;
        if (sum(buf, total) != buf[total - 1]) {
          lost(tr("Prüfsumme", "Checksum"));
          return;
        }
        port.write_byte(6);
        // Longer timer and history payloads never enter the 32-bit decoder.
        if (index == count) {
          const bool ack = extra.task == Task::sent;
          if (total != (ack ? 8u : 8u + extra.length) || buf[2] != 1 || buf[3] != (ack ? 2 : 1) ||
              buf[4] * 256 + buf[5] != extra.address || buf[6] != extra.length) {
            lost(tr("Unerwartete Antwort", "Unexpected response"));
            return;
          }
          ++success;
          last_good = now;
          if (ack)
            extra.task = Task::verify;
          else if (extra.busy()) {
            if (extra.length == 8)
              extra_reply(now);
            else
              extra.task = Task::idle;
            if (extra.address == 0x9268 || extra.address == 0x926C)
              electricity_paused[extra.address == 0x926C] = false;
            report(count, 0, "OK");
          }
          index = schema;
          wait(Phase::request, now, ack ? 600 : 200);
          return;
        }
        const auto& p = points[index];
        if (job == Job::sent) {
          if (total != 8 || buf[2] != 1 || buf[3] != 2 || (buf[4] * 256 + buf[5]) != p.address ||
              buf[6] != 1) {
            lost(tr("Ungültige Schreibantwort", "Invalid write response"));
            return;
          }
          ++success;
          job = Job::verify;
          wait(Phase::request, now, 600);
          return;
        }
        if (total != 8u + p.bytes || buf[2] != 1 || buf[3] != 1 ||
            (buf[4] * 256 + buf[5]) != p.address || buf[6] != p.bytes) {
          lost(tr("Unerwartete Antwort", "Unexpected response"));
          return;
        }
        ++success;
        if (index == 0) {
          if (buf[7] != 0x20 || buf[8] != 0xCB) {
            report(0, NAN, tr("Kennung ungleich 20CB", "Controller ID differs from 20CB"));
            wait(Phase::rest, now, 60000);
            return;
          }
          connected = true;
          last_good = now;
          report(0, 0x20CB, tr("P300 bereit", "P300 ready"));
        } else {
          uint32_t raw = 0;
          for (unsigned i = 0; i < p.bytes; i++)
            raw |= uint32_t(buf[7 + i]) << (8 * i);
          float val = float(raw);
          if (index == 1 && raw >= 32768)
            val -= 65536.f;
          if (index == 16 && raw >= 128)
            val -= 256.f;
          val *= p.scale;
          last_good = now;
          if (index >= gas_start) {
            gas_raw = raw;
            gas_next = index + 1 < count ? index + 1 : 0;
          } else
            schedule.finish(index, now, val >= p.low && val <= p.high, raw & 255u);
          if (val < p.low || val > p.high)
            report(index, NAN, tr("Wert außerhalb des Bereichs", "Value out of range"));
          else
            report(index, val, "OK");
          if (index >= schema && index < gas_start && !schedule.hk1() && armed)
            lock();
          if (job == Job::pre) {
            uint8_t old = 0;
            if (index != target || !encode(index, val, old))
              stop_job(tr("Ausgangswert außerhalb der Freigabe", "Original value out of range"));
            else if (old == wanted) {
              job = Job::none;
              note(tr("Bereits eingestellt", "Already set"), target);
            } else
              job = Job::send;
          } else if (job == Job::check) {
            if (index == target && raw == wanted) {
              job = Job::none;
              note(armed ? tr("Rücklesung bestätigt", "Readback confirmed")
                         : tr("Rücklesung bestätigt, gesperrt", "Readback confirmed, locked"),
                   target);
            } else
              stop_job(tr("Rücklesung weicht ab. Anzeige prüfen. Gesperrt",
                          "Readback mismatch. Check display. Locked"));
          }
        }
        index = schema;
        wait(Phase::request, now, 200);
      }
    }
    if (uint32_t(now - since) < delay_ms)
      return;
    if (phase == Phase::rest) {
      port.write_byte(4);
      wait(Phase::ready, now, 5500);
    } else if (phase == Phase::request) {
      if (index != 0) {
        if (extra.busy()) {
          if (!ready(now) && !extra.committed()) {
            extra = Extra{};
            lock();
            return;
          }
          const uint16_t a = extra.address;
          const bool send = extra.task == Task::send;
          if (send && (!armed || !ready(now) || a != extra.snapshot || extra.length != 8)) {
            lock();
            return;
          }
          index = count;
          uint8_t frame[16] = {65,
                               uint8_t(send ? 13 : 5),
                               0,
                               uint8_t(send ? 2 : 1),
                               uint8_t(a >> 8),
                               uint8_t(a),
                               extra.length};
          const unsigned len = send ? 16 : 8;
          if (send) {
            memcpy(frame + 7, extra.desired.bytes, 8);
            extra.task = Task::sent;
          }
          frame[len - 1] = sum(frame, len);
          port.write_array(frame, len);
          wait(Phase::receive, now, 1800);
          return;
        }
        if (job == Job::send && armed && ready(now)) {
          const uint16_t a = points[target].address;
          uint8_t w[] = {0x41, 6, 0, 2, uint8_t(a >> 8), uint8_t(a), 1, wanted, 0};
          w[8] = sum(w, 9);
          index = target;
          job = Job::sent;
          note(tr("Gesendet, warte auf Bestätigung", "Sent, waiting for confirmation"), target);
          port.write_array(w, 9);
          wait(Phase::receive, now, 1800);
          return;
        }
        if (job == Job::queued) {
          index = target;
          job = Job::pre;
        } else if (job == Job::verify) {
          index = target;
          job = Job::check;
        } else if (gas_next && ready(now)) {
          index = gas_next;
        } else {
          gas_next = 0;
          index = schedule.select(now);
        }
        if (!index) {
          index = schema;
          return;
        }
      }
      const auto& p = points[index];
      uint8_t q[] = {0x41, 5, 0, 1, uint8_t(p.address >> 8), uint8_t(p.address), p.bytes, 0};
      q[7] = sum(q, 8);
      port.write_array(q, 8);
      wait(Phase::receive, now, 1800);
    } else
      lost(tr("Zeitüberschreitung", "Timeout"));
  }
};
}  // namespace vitodens

namespace vitodens {
Reader& controller();
}
