/**
 * @file
 * @brief P300 communication, register polling and verified controller updates.
 */
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "analysis.h"
#include "program.h"

#include "i18n.h"

/// Controller protocol, schedule handling and energy statistics for Vitodens boilers.
namespace vitodens
{
	/// Estimate water-side heat by trapezoidal integration of successive power readings.
	struct HeatEstimate
	{
		/// Latest thermal power in kW, or NaN without a complete sample.
		float kw = NAN;
		/// Accumulated delivered heat in kWh, excluding gaps.
		double kwh = 0;

		/**
		 * @brief Discard the partial sample and integration baseline while keeping accumulated energy.
		 * @return True if a finite power reading was invalidated.
		 */
		bool reset()
		{
			bool had_sample = std::isfinite(kw);
			kw = NAN;
			mask = 0;
			return had_sample;
		}

		/**
		 * @brief Check the 35-second power and 25-second partial sample timeouts.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @return True if either timeout has elapsed.
		 */
		bool stale(uint32_t now) const
		{
			return (std::isfinite(kw) && now - last > 35000u) || (mask && now - first > 25000u);
		}

		/**
		 * @brief Collect one reading and integrate when all three inputs are available.
		 * @param index Point index for boiler temperature (2), return temperature (5) or flow (21).
		 * @param value Temperature in degrees Celsius or flow in litres per hour.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @return True when a complete sample updates power.
		 */
		bool sample(unsigned index, float value, uint32_t now)
		{
			if (stale(now))
				reset();
			if (!mask)
				first = now;
			switch (index)
			{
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
		uint32_t first = 0; ///< Start of the partial sample in milliseconds.
		uint32_t last = 0; ///< Time of the last complete sample in milliseconds.
		/// Bits indicating which of the three inputs have arrived.
		unsigned mask = 0;
		float boiler = 0; ///< Boiler temperature in degrees Celsius.
		float return_temp = 0; ///< Calculated return temperature in degrees Celsius.
		float flow = 0; ///< Water flow in litres per hour.
	};

	/// Read specification for one P300 data point.
	struct Point
	{
		/// Controller register address.
		uint16_t address;
		/// Payload width in bytes.
		uint8_t bytes;
		float scale; ///< Multiplier applied after decoding the raw value.
		float low; ///< Inclusive lower bound after scaling.
		float high; ///< Inclusive upper bound after scaling.
	};

	/// Register map indexed by the scheduler, command encoder and ESPHome callbacks.
	inline constexpr Point points[] = {{0x00F8, 2, 1, 0, 0}, // Kennung, Big Endian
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
									   {0x9000, 4, 1, 0, 4294967296.f},
									   {0x9134, 4, 1, 0, 4294967296.f}};
	/// Number of point descriptors. The same index identifies auxiliary reports.
	inline constexpr unsigned count = sizeof(points) / sizeof(Point);

	/// First of two optional gas counters, heating followed by hot water.
	inline constexpr unsigned gas_start = count - 2;

	/// Confirm matching gas counter pairs at startup and after either counter decreases.
	struct GasDay
	{
		uint32_t heating = 0; ///< Accepted daily gas use for space heating in kWh.
		uint32_t water = 0; ///< Accepted daily gas use for hot water in kWh.
		bool pending = false; ///< Whether a pair awaits confirmation.
		bool started = false; ///< Whether a gas baseline exists.

		/// @return Sum of the last accepted pair in kWh.
		uint32_t total() const
		{
			return heating + water;
		}

		/**
		 * @brief Check both counters together before publishing a daily total.
		 * @param h Heating gas energy in kWh.
		 * @param w Hot water gas energy in kWh.
		 * @return True when the pair is accepted, false for implausible or unconfirmed readings.
		 */
		bool update(uint32_t h, uint32_t w)
		{
			// Sanity ceiling for this residential boiler, including all-ones markers.
			if (h > 1000 || w > 1000 || h + w > 1000)
			{
				pending = false;
				return false;
			}
			if (!started || h < heating || w < water)
			{
				if (!pending || h != candidate_h || w != candidate_w)
				{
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
		uint32_t candidate_h = 0; ///< Heating reading awaiting confirmation.
		uint32_t candidate_w = 0; ///< Hot water reading awaiting confirmation.
	};

	/// First of the two system layout probes.
	inline constexpr unsigned schema = gas_start - 2;

	/// @return Localized description of layout @p code, or nullptr for an unknown layout.
	/// @param code System layout identifier.
	inline constexpr const char* layout(unsigned code)
	{
		switch (code)
		{
		case 1:
		case 2:
			return i18n::status_layout_hc1;
		case 3:
		case 4:
			return i18n::status_layout_hc2;
		case 5:
		case 6:
			return i18n::status_layout_hc1_hc2;
		case 7:
		case 8:
			return i18n::status_layout_hc2_hc3;
		case 9:
		case 10:
			return i18n::status_layout_hc1_hc2_hc3;
		default:
			return nullptr;
		}
	}

	/// Require consecutive matching system layout readings before reporting a circuit description.
	class Detection
	{
		/// Last observed layout code.
		unsigned previous = 0;

	public:
		/// @return The description if @p code repeats a known layout, otherwise nullptr.
		/// @param code Latest observed layout identifier.
		const char* observe(unsigned code)
		{
			const char* name = layout(code);
			bool confirmed = name && code == previous;
			previous = name ? code : 0;
			return confirmed ? name : nullptr;
		}
	};

	/// Nominal polling intervals in seconds by point index. Layout probes use separate delays.
	inline constexpr unsigned periods[] = {0, 15, 15, 15, 15, 15, 5, 5, 5, 5, 60, 60,
										   30, 30, 30, 300, 300, 30, 30, 30, 30, 15, 30, 30};
	static_assert(sizeof(periods) / sizeof(periods[0]) == schema);

	/// @return Localized operating mode for controller value @p code, or nullptr if unknown.
	/// @param code Operating mode index from the controller.
	inline const char* mode_name(unsigned code)
	{
		switch (code)
		{
		case 0:
			return i18n::mode_standby;
		case 1:
			return i18n::mode_dhw;
		case 2:
			return i18n::mode_heating_dhw;
		default:
			return nullptr;
		}
	}

	/// Schedule periodic reads and gate heating circuit polling on confirmed layout detection.
	class Schedule
	{
		uint32_t last[schema]{}; ///< Poll completion times in milliseconds. Slot zero tracks layout probes.
		uint32_t pause[schema]{}; ///< Retry intervals in milliseconds.
		unsigned probe = schema; ///< Point index for the next layout probe.
		unsigned previous = 0; ///< Previous recognized layout code.
		/// Whether consecutive layout readings confirmed HC1.
		bool enabled = false;

	public:
		/// Suspend HC1 polling and require reconfirmation after losing the connection.
		void disconnect()
		{
			if (previous == 2)
			{
				previous = 0;
				pause[0] = 0;
			}
			enabled = false;
		}

		/// @return Whether two successive layout probes confirmed layout 2.
		bool hk1() const
		{
			return enabled;
		}

		/**
		 * @brief Prioritize a due layout probe, then the most overdue eligible point.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @return Point index, or zero when no read is due.
		 */
		unsigned select(uint32_t now) const
		{
			// Index zero in this array schedules the shared schema probe.
			if (uint32_t(now - last[0]) >= pause[0])
				return probe;
			unsigned best = 0;
			uint32_t overdue = 0;
			for (unsigned i = 1; i < schema; i++)
			{
				if (i >= 13 && i <= 19 && !enabled)
					continue;
				const uint32_t age = now - last[i];
				if (age >= pause[i] && (!best || age - pause[i] > overdue))
				{
					best = i;
					overdue = age - pause[i];
				}
			}
			return best;
		}

		/**
		 * @brief Record a poll result and choose the next interval or retry delay.
		 * @param i Index returned by select().
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @param ok Whether the reply passed validation.
		 * @param code Layout code for a successful system probe, ignored for ordinary points.
		 */
		void finish(unsigned i, uint32_t now, bool ok, unsigned code = 0)
		{
			if (i >= schema)
			{
				last[0] = now;
				if (!ok)
				{
					pause[0] = probe == schema ? 5000 : 300000;
					probe = probe == schema ? schema + 1 : schema;
					previous = 0;
					enabled = false;
					return;
				}
				enabled = (code == 2 && previous == 2);
				pause[0] = (previous == code && layout(code)) ? 300000 : layout(code) ? 3000
																					  : 60000;
				previous = layout(code) ? code : 0;
			}
			else if (i)
			{
				last[i] = now;
				pause[i] = ok ? periods[i] * 1000u : (i >= 13 ? 300000u : 30000u);
			}
		}
	};

	/**
	 * @brief Validate a single-register command against the address, width, range and step size.
	 * @param i Index in the point table.
	 * @param v Requested value in engineering units.
	 * @param[out] raw Encoded byte, unchanged on failure.
	 * @return True if the requested value is representable and allowed.
	 */
	inline bool encode(unsigned i, float v, uint8_t& raw)
	{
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

	/**
	 * @brief Drive the P300 session, reads and verified writes from a single polling loop.
	 * @details Requests enqueue work. Call tick() repeatedly to exchange frames and process replies.
	 * Use notification() for command progress and the report callback for measured values.
	 */
	class Reader
	{
		/// Transport states from initial delay through handshake, request and reception.
		enum class Phase
		{
			rest, ///< Delay before starting or retrying the handshake.
			ready, ///< Wait for the controller readiness byte.
			init, ///< Wait for acknowledgement of session initialization.
			request, ///< Observe the inter-frame delay before selecting a request.
			receive ///< Collect and validate a response frame.
		};
		/// Current transport state.
		Phase phase = Phase::rest;
		uint32_t since = 0; ///< Phase entry time in milliseconds.
		uint32_t delay_ms = 4000; ///< Phase timeout in milliseconds.
		unsigned index = 0; ///< Current point index, or count for auxiliary requests.
		unsigned used = 0; ///< Bytes received in the current phase.
		/// Periodic polling and layout detection state.
		Schedule schedule;
		/// Auxiliary request stage.
		using Task = Extra::Task;
		/// Outstanding block transfer and retained schedule snapshot.
		Extra extra;
		uint32_t errors = 0; ///< Cumulative protocol failures.
		uint32_t success = 0; ///< Cumulative accepted replies.
		/// Suspend automatic electricity queries after failure until a successful read or restart.
		bool electricity_paused = false;

		/**
		 * @brief Reserve the auxiliary transfer slot for a block read.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @param address Nonzero register address.
		 * @param length Expected number of payload bytes.
		 * @return True if the session is ready and the request was queued.
		 */
		bool begin_extra(uint32_t now, uint16_t address, uint8_t length)
		{
			if (index == count || !address || !ready(now) || job != Job::none || gas_next || extra.busy())
				return false;
			extra.task = Task::read;
			extra.address = address;
			extra.length = length;
			extra.started = now;
			return true;
		}

		/**
		 * @brief Validate an eight-byte schedule reply and advance comparison or verification.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @note A changed snapshot cancels the write. A matching draft needs no transmission.
		 */
		void extra_reply(uint32_t now)
		{
			DayPlan actual;
			memcpy(actual.bytes, buf + 7, 8);
			if (!actual.valid())
			{
				extra.snapshot = 0;
				if (extra.writing())
					armed = false;
				note(i18n::status_invalid_schedule);
			}
			else if (extra.task == Task::compare)
			{
				if (memcmp(actual.bytes, extra.before.bytes, 8))
				{
					armed = false;
					note(i18n::status_schedule_changed_read_again);
				}
				else if (!memcmp(actual.bytes, extra.desired.bytes, 8))
					note(i18n::status_already_set);
				else
				{
					extra.task = Task::send;
					return;
				}
				extra.snapshot = 0;
			}
			else if (extra.task == Task::read || extra.task == Task::verify)
			{
				if (extra.task == Task::verify)
				{
					armed = false;
					note(!memcmp(actual.bytes, extra.desired.bytes, 8)
							 ? i18n::status_readback_confirmed_locked
							 : i18n::status_readback_mismatch);
				}
				extra.snapshot = extra.address;
				extra.before = actual;
				extra.captured = now;
			}
			extra.task = Task::idle;
		}

		/// Next gas point to query, or zero when idle.
		unsigned gas_next = 0;
		/// Most recently decoded gas counter before scaling.
		uint32_t gas_raw = 0;
		/// Single-register transaction stages from enqueueing through readback.
		enum class Job
		{
			none, ///< No register update pending.
			queued, ///< Waiting to read the original register.
			pre, ///< Awaiting the original value before deciding whether to write.
			send, ///< Ready to transmit the validated change.
			sent, ///< Write transmitted, awaiting acknowledgement.
			verify, ///< Read the register again after acknowledgement.
			check ///< Awaiting readback for comparison with the requested byte.
		};
		/// Active single-register transaction stage.
		Job job = Job::none;
		/// Point index for the requested change.
		unsigned target = 0;
		/// Validated target byte.
		uint8_t wanted = 0;
		bool armed = false; ///< Shared write permission.
		bool connected = false; ///< Whether the expected controller has identified itself.
		uint32_t opened = 0; ///< Unlock time in milliseconds.
		uint32_t ordered = 0; ///< Time of command submission in milliseconds.
		uint32_t last_good = 0; ///< Time of last good reply in milliseconds.
		/// Latest localized write status, optionally prefixed by the register address.
		char status_[150] = {};
		/// Whether notification() has an unread status.
		bool dirty = true;

		/**
		 * @brief Queue a status for the next notification() call.
		 * @param msg Null-terminated status text copied into the reader.
		 * @param i Point index for the address prefix, or zero to omit it.
		 */
		void note(const char* msg, unsigned i = 0)
		{
			if (i > 0 && i < schema)
				std::snprintf(status_, sizeof(status_), "0x%04X | %s", unsigned(points[i].address), msg);
			else
				std::snprintf(status_, sizeof(status_), "%s", msg);
			dirty = true;
		}

		/// Abort the single-register job, revoke write access and record @p why.
		/// @param why Localized reason for cancelling the operation.
		void stop_job(const char* why)
		{
			note(why, target);
			armed = false;
			job = Job::none;
		}

		/// @return Whether a transmitted register write still awaits acknowledgement or readback.
		bool in_flight() const
		{
			return job == Job::sent || job == Job::verify || job == Job::check;
		}

		/// Receive buffer shared by ordinary and auxiliary replies.
		uint8_t buf[32]{};

		/**
		 * @brief Enter a transport phase and reset the receive cursor.
		 * @param p Next phase.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @param ms Delay or timeout in milliseconds.
		 */
		void wait(Phase p, uint32_t now, uint32_t ms)
		{
			phase = p;
			since = now;
			delay_ms = ms;
			used = 0;
		}

		/**
		 * @brief Compute the P300 checksum excluding the start and checksum bytes.
		 * @param b Frame buffer.
		 * @param n Full frame size in bytes.
		 * @return Sum of the interior bytes modulo 256.
		 */
		static uint8_t sum(const uint8_t* b, unsigned n)
		{
			uint8_t s = 0;
			for (unsigned i = 1; i + 1 < n; i++)
				s += b[i];
			return s;
		}

	public:
		/// @return Cumulative protocol failures since reader initialization.
		uint32_t failures() const
		{
			return errors;
		}

		/// @return Number of accepted protocol responses, including out-of-range measurements.
		uint32_t responses() const
		{
			return success;
		}

		/// @return Auxiliary register address associated with the current block reply.
		uint16_t extra_address() const
		{
			return extra.address;
		}

		/**
		 * @brief Access the current auxiliary response during a successful block callback.
		 * @return Borrowed pointer into the receive buffer. Copy the data before returning from the callback.
		 */
		const uint8_t* payload() const
		{
			return buf + 7;
		}

		/**
		 * @brief Queue a schedule read and invalidate the previous snapshot on acceptance.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @param group Circuit index (0 heating, 1 hot water, 2 circulation).
		 * @param day Weekday index from Monday (0) through Sunday (6).
		 * @return True if queued. A valid reply supplies the snapshot for write_day().
		 */
		bool read_day(uint32_t now, unsigned group, unsigned day)
		{
			if (!begin_extra(now, Extra::timer(group, day), 8))
				return false;
			extra.snapshot = 0;
			return true;
		}

		/**
		 * @brief Request one nine-byte fault record without clearing it.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @param slot Zero-based history slot (0–9).
		 * @return True if the read was queued.
		 */
		bool read_fault(uint32_t now, unsigned slot)
		{
			return slot < 10 && begin_extra(now, 0x7507 + slot * 9, 9);
		}

		/**
		 * @brief Request the daily electricity counter in Wh.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @param automatic Skip background reads while unlocked or after an electricity query failure.
		 * @return True if the read was queued.
		 */
		bool read_power(uint32_t now, bool automatic = false)
		{
			if (automatic && (armed || electricity_paused))
				return false;
			return begin_extra(now, 0x9268, 4);
		}

		/**
		 * @brief Queue a replacement for one complete day after validating the draft and snapshot age.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @param group Circuit index (0 heating, 1 hot water, 2 circulation).
		 * @param day Weekday index from Monday (0) through Sunday (6).
		 * @param text Null-terminated draft accepted by DayPlan::parse().
		 * @return True if queued for comparison. Check notification() for the outcome.
		 * @pre Read the same day and unlock within the preceding five minutes.
		 */
		bool write_day(uint32_t now, unsigned group, unsigned day, const char* text)
		{
			const uint16_t a = Extra::timer(group, day);
			DayPlan desired;
			if (!armed || now - opened >= 300000 || !a || a != extra.snapshot ||
				now - extra.captured >= 300000 || !desired.parse(text) || !begin_extra(now, a, 8))
				return false;
			extra.task = Task::compare;
			extra.desired = desired;
			note(i18n::status_checking_current_value);
			return true;
		}

		/**
		 * @brief Consume the most recent unread write status.
		 * @return Borrowed text or nullptr if unchanged. Copy before the next status update.
		 */
		const char* notification()
		{
			if (!dirty)
				return nullptr;
			dirty = false;
			return *status_ ? status_ : i18n::status_writes_locked;
		}

		/// @return Current write permission flag. tick() processes expiry and connection loss.
		bool unlocked() const
		{
			return armed;
		}

		/**
		 * @brief Check session health for control and auxiliary operations.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @return True for an identified controller with confirmed HC1 and a reply less than ten seconds old.
		 */
		bool ready(uint32_t now) const
		{
			return connected && schedule.hk1() && uint32_t(now - last_good) < 10000;
		}

		/// Revoke write access and cancel unsent changes while preserving verification of sent writes.
		void lock()
		{
			armed = false;
			if (extra.writing() && !extra.committed())
				extra.task = Task::idle;
			if (in_flight() || extra.committed())
			{
				note(i18n::status_locked_verifying, target);
				return;
			}
			job = Job::none;
			note(i18n::status_writes_locked);
		}

		/// @return Raw value of the most recently decoded gas register.
		uint32_t gas_value() const
		{
			return gas_raw;
		}

		/**
		 * @brief Queue the heating and hot water gas counters as a pair.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @return True when the locked reader accepts the probe.
		 */
		bool probe_gas(uint32_t now)
		{
			if (index == count || !ready(now) || armed || job != Job::none || gas_next || extra.busy())
				return false;
			gas_next = gas_start;
			return true;
		}

		/**
		 * @brief Open a shared five-minute write window.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @return True if the reader granted write access.
		 */
		bool enable(uint32_t now)
		{
			if (index == count || gas_next || extra.busy())
				return false;
			if (!ready(now) || job != Job::none)
			{
				note(i18n::status_unlock_rejected);
				return false;
			}
			armed = true;
			opened = now;
			note(i18n::status_unlocked_for_5_minutes);
			return true;
		}

		/**
		 * @brief Queue a single-register update for comparison and readback.
		 * @param i Writable point index (12–19).
		 * @param v Target in engineering units, validated by encode().
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @return True if accepted for processing. This does not confirm a changed register.
		 */
		bool request(unsigned i, float v, uint32_t now)
		{
			if (job != Job::none || extra.busy())
			{
				note(i18n::status_rejected_request_in_progress);
				return false;
			}
			if (!armed || !ready(now) || uint32_t(now - opened) >= 300000)
			{
				armed = false;
				note(i18n::status_rejected_writes_locked);
				return false;
			}
			if (!encode(i, v, wanted))
			{
				note(i18n::status_rejected_invalid_value_or_register);
				return false;
			}
			target = i;
			ordered = now;
			job = Job::queued;
			note(i18n::status_checking_current_value, target);
			return true;
		}

		/**
		 * @brief Advance the session without blocking for the next reply.
		 * @tparam Port Byte stream providing available(), read_byte(), write_byte() and write_array().
		 * @tparam Report Callable accepting a point index, numeric value and status string.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @param[in,out] port Optolink transport. Each call processes at most 64 incoming bytes.
		 * @param report Synchronous callback. Index zero denotes the controller and count denotes an auxiliary reply.
		 * @note A NaN value signals failure. For successful auxiliary replies use extra_address() and payload().
		 */
		template <class Port, class Report>
		void tick(uint32_t now, Port& port, Report report)
		{
			if (armed && (uint32_t(now - opened) >= 300000 || !ready(now)))
				lock();
			if (job != Job::none && !in_flight() && uint32_t(now - ordered) > 4000)
				stop_job(i18n::status_request_expired);
			if (extra.writing() && !extra.committed() && now - extra.started > 4000)
				lock();
			auto lost = [&](const char* why)
			{
				++errors;
				if (extra.committed())
					stop_job(i18n::status_result_uncertain);
				if (phase == Phase::receive && index == count && extra.address == 0x9268)
					electricity_paused = true;
				extra = Extra{};
				gas_next = 0;
				connected = false;
				schedule.disconnect();
				if (in_flight())
					stop_job(i18n::status_result_uncertain);
				else if (armed || job != Job::none)
					stop_job(i18n::status_disconnected_locked);
				if (phase == Phase::receive && index != 0 && index < count)
				{
					if (index < gas_start)
						schedule.finish(index, now, false);
					report(index, NAN, why);
				}
				report(0, NAN, why);
				wait(Phase::rest, now, 5000);
			};
			for (int budget = 64; budget > 0 && port.available(); --budget)
			{
				uint8_t b;
				if (!port.read_byte(&b))
					break;
				if (phase == Phase::ready && b == 5)
				{
					const uint8_t init[] = {0x16, 0, 0};
					port.write_array(init, 3);
					wait(Phase::init, now, 1500);
				}
				else if (phase == Phase::init && b == 6)
				{
					index = 0;
					wait(Phase::request, now, 10);
				}
				else if (phase == Phase::receive)
				{
					if (!used && b != 0x41)
					{
						if (b == 0x15 || b == 5)
						{
							lost("NAK/ENQ");
							return;
						}
						continue; // includes command ACK
					}
					buf[used++] = b;
					if (used < 2)
						continue;
					const unsigned total = buf[1] + 3u;
					if (total < 4 || total > sizeof(buf))
					{
						lost(i18n::status_frame_length);
						return;
					}
					if (used < total)
						continue;
					if (sum(buf, total) != buf[total - 1])
					{
						lost(i18n::status_checksum);
						return;
					}
					port.write_byte(6);
					// Longer timer and history payloads never enter the 32-bit decoder.
					if (index == count)
					{
						const bool ack = extra.task == Task::sent;
						if (total != (ack ? 8u : 8u + extra.length) || buf[2] != 1 || buf[3] != (ack ? 2 : 1) ||
							buf[4] * 256 + buf[5] != extra.address || buf[6] != extra.length)
						{
							lost(i18n::status_unexpected_response);
							return;
						}
						++success;
						last_good = now;
						if (ack)
							extra.task = Task::verify;
						else if (extra.busy())
						{
							if (extra.length == 8)
								extra_reply(now);
							else
								extra.task = Task::idle;
							if (extra.address == 0x9268)
								electricity_paused = false;
							report(count, 0, "OK");
						}
						index = schema;
						wait(Phase::request, now, ack ? 600 : 200);
						return;
					}
					const auto& p = points[index];
					if (job == Job::sent)
					{
						if (total != 8 || buf[2] != 1 || buf[3] != 2 || (buf[4] * 256 + buf[5]) != p.address ||
							buf[6] != 1)
						{
							lost(i18n::status_invalid_write_response);
							return;
						}
						++success;
						job = Job::verify;
						wait(Phase::request, now, 600);
						return;
					}
					if (total != 8u + p.bytes || buf[2] != 1 || buf[3] != 1 ||
						(buf[4] * 256 + buf[5]) != p.address || buf[6] != p.bytes)
					{
						lost(i18n::status_unexpected_response);
						return;
					}
					++success;
					if (index == 0)
					{
						if (buf[7] != 0x20 || buf[8] != 0xCB)
						{
							report(0, NAN, i18n::status_controller_id_differs_from_20cb);
							wait(Phase::rest, now, 60000);
							return;
						}
						connected = true;
						last_good = now;
						report(0, 0x20CB, i18n::status_p300_ready);
					}
					else
					{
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
						if (index >= gas_start)
						{
							gas_raw = raw;
							gas_next = index + 1 < count ? index + 1 : 0;
						}
						else
							schedule.finish(index, now, val >= p.low && val <= p.high, raw & 255u);
						if (val < p.low || val > p.high)
							report(index, NAN, i18n::status_value_out_of_range);
						else
							report(index, val, "OK");
						if (index >= schema && index < gas_start && !schedule.hk1() && armed)
							lock();
						if (job == Job::pre)
						{
							uint8_t old = 0;
							if (index != target || !encode(index, val, old))
								stop_job(i18n::status_original_value_out_of_range);
							else if (old == wanted)
							{
								job = Job::none;
								note(i18n::status_already_set, target);
							}
							else
								job = Job::send;
						}
						else if (job == Job::check)
						{
							if (index == target && raw == wanted)
							{
								job = Job::none;
								note(armed ? i18n::status_readback_confirmed
										   : i18n::status_readback_confirmed_locked,
									 target);
							}
							else
								stop_job(i18n::status_readback_mismatch);
						}
					}
					index = schema;
					wait(Phase::request, now, 200);
				}
			}
			if (uint32_t(now - since) < delay_ms)
				return;
			if (phase == Phase::rest)
			{
				port.write_byte(4);
				wait(Phase::ready, now, 5500);
			}
			else if (phase == Phase::request)
			{
				if (index != 0)
				{
					if (extra.busy())
					{
						if (!ready(now) && !extra.committed())
						{
							extra = Extra{};
							lock();
							return;
						}
						const uint16_t a = extra.address;
						const bool send = extra.task == Task::send;
						if (send && (!armed || !ready(now) || a != extra.snapshot || extra.length != 8))
						{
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
						if (send)
						{
							memcpy(frame + 7, extra.desired.bytes, 8);
							extra.task = Task::sent;
						}
						frame[len - 1] = sum(frame, len);
						port.write_array(frame, len);
						wait(Phase::receive, now, 1800);
						return;
					}
					if (job == Job::send && armed && ready(now))
					{
						const uint16_t a = points[target].address;
						uint8_t w[] = {0x41, 6, 0, 2, uint8_t(a >> 8), uint8_t(a), 1, wanted, 0};
						w[8] = sum(w, 9);
						index = target;
						job = Job::sent;
						note(i18n::status_sent_waiting_for_confirmation, target);
						port.write_array(w, 9);
						wait(Phase::receive, now, 1800);
						return;
					}
					if (job == Job::queued)
					{
						index = target;
						job = Job::pre;
					}
					else if (job == Job::verify)
					{
						index = target;
						job = Job::check;
					}
					else if (gas_next && ready(now))
					{
						index = gas_next;
					}
					else
					{
						gas_next = 0;
						index = schedule.select(now);
					}
					if (!index)
					{
						index = schema;
						return;
					}
				}
				const auto& p = points[index];
				uint8_t q[] = {0x41, 5, 0, 1, uint8_t(p.address >> 8), uint8_t(p.address), p.bytes, 0};
				q[7] = sum(q, 8);
				port.write_array(q, 8);
				wait(Phase::receive, now, 1800);
			}
			else
				lost(i18n::status_timeout);
		}
	};
} // namespace vitodens

namespace vitodens
{
	/// @return The reader shared by the polling loop and all entities for this node.
	Reader& controller();
}
