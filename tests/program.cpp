#include "bench.h"

int main()
{
	DayPlan plan;
	for (auto s : {"", "06:00", "25:00-26:00", "10:00-09:00", "12:01-14:00",
				   "05:00-15:00,14:00-17:00", "00:00-24:10", "00:00-01:00,"})
		assert(!plan.parse(s));
	const char* desired = "06:00-10:00,15:30-24:00";
	assert(plan.parse(desired));
	char out[64];
	plan.format(out, sizeof(out));
	assert(!strcmp(desired, out));
	Bytes old{48, 176, 255, 255, 255, 255, 255, 255}, target{48, 80, 123, 192, 255, 255, 255, 255};
	assert(!memcmp(plan.bytes, target.data(), 8));
	for (int scenario = 0; scenario < 7; scenario++)
	{
		Bench b;
		b.start();
		assert(!b.r.read_day(b.now, 3, 0) && !b.r.read_day(b.now, 0, 7));
		assert(!b.r.write_day(b.now, 0, 1, desired));
		assert(b.r.read_day(b.now, 0, 1));
		b.step(210);
		assert(b.tx[4] == 0x20 && b.tx[5] == 8 && b.tx[6] == 8);
		b.block(old);
		assert(b.r.enable(b.now));
		assert(!b.r.write_day(b.now, 1, 1, desired));
		assert(!b.r.write_day(b.now, 0, 1, "12:00-11:00"));
		assert(b.r.write_day(b.now, 0, 1, desired));
		assert(!b.r.request(13, 19, b.now));
		b.step(210);
		if (scenario == 1)
			b.r.lock();
		b.block(scenario == 2 ? target : old);
		if (scenario == 3)
			b.r.lock();
		b.step(210);
		if (scenario >= 1 && scenario <= 3)
		{
			assert(!b.writes && !b.r.unlocked());
			continue;
		}
		assert(b.writes == 1 && b.tx.size() == 16 && b.tx[3] == 2);
		assert(!memcmp(b.tx.data() + 7, target.data(), 8));
		if (scenario == 4)
		{
			b.step(2100);
			assert(!b.r.unlocked() && b.r.failures() == 1);
			b.step(6000);
			assert(b.writes == 1);
			continue;
		}
		b.block({});
		if (scenario == 5)
			b.r.lock();
		b.step(650);
		assert(b.tx.size() == 8 && b.tx[3] == 1 && b.tx[5] == 8);
		b.block(scenario == 6 ? old : target);
		assert(!b.r.unlocked() && b.writes == 1);
		const auto* expected = scenario == 6 ? i18n::status_readback_mismatch
											 : i18n::status_readback_confirmed_locked;
		assert(strstr(b.r.notification(), expected));
	}
	Bench b;
	b.start();
	assert(!b.r.read_fault(b.now, 10));
	assert(b.r.read_fault(b.now, 9));
	b.step(210);
	assert(b.tx[4] == 0x75 && b.tx[5] == 0x58);
	b.block({1, 32, 38, 1, 1, 3, 16, 16, 16});
	assert(b.r.read_power(b.now));
	b.step(210);
	assert(b.tx[4] == 0x92 && b.tx[5] == 0x68);
	b.block({42, 0, 0, 0});
	assert(b.writes == 0 && b.r.payload()[0] == 42);
	assert(!strcmp(mode_name(0), i18n::mode_standby));
	assert(!strcmp(mode_name(1), i18n::mode_dhw));
	assert(mode_name(3) == nullptr);
	assert(!strcmp(mode_name(2), i18n::mode_heating_dhw));
	puts("PASS: block reads, draft parser, stale state, locking, verification and timeout");
}
