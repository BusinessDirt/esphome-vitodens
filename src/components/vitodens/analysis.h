/**
 * @file
 * @brief Daily electricity readings and rolling burner and efficiency estimates.
 */
#pragma once
#include <cmath>
#include <cstdint>

namespace vitodens
{
	/**
	 * @brief Decode the raw daily electricity counter.
	 * @param b At least four bytes in little-endian order.
	 * @return Unsigned watt-hours before plausibility checks.
	 */
	inline uint32_t electricity_wh(const uint8_t* b)
	{
		return uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24;
	}

	/// @return Daily kWh or NaN if @p wh exceeds 24,000 Wh.
	/// @param wh Daily counter in watt-hours.
	inline float electricity_kwh(uint32_t wh)
	{
		return wh <= 24000 ? wh / 1000.0f : NAN;
	}

	/// Suppress isolated counter drops so Home Assistant does not infer a false daily reset.
	struct ElectricityDay
	{
		/// Last published daily total in kWh.
		float last = NAN;
		/// Whether the previous reading fell below the published total.
		bool pending = false;

		/**
		 * @brief Filter a daily counter reading.
		 * @param wh Raw electricity consumption in watt-hours.
		 * @return Publishable kWh, or NaN for an invalid value or an unconfirmed drop.
		 * @note A second lower reading may differ from the first as consumption continues.
		 */
		float update(uint32_t wh)
		{
			const float value = electricity_kwh(wh);

			if (!std::isfinite(value))
			{
				pending = false;
				return NAN;
			}

			if (value < last && !pending)
			{
				pending = true;
				return NAN;
			}

			pending = false;
			last = value;
			return value;
		}
	};

	/// Derive hourly and daily burner activity from a ring of cumulative readings.
	struct BurnerWindow
	{
		/// One snapshot of both cumulative burner counters.
		struct Sample
		{
			uint32_t at; ///< Snapshot time in milliseconds.
			uint32_t starts; ///< Cumulative ignition count.
			/// Cumulative burner runtime in hours.
			float hours;
		};

		/// Retain a full day of minute samples plus boundary readings.
		static constexpr unsigned capacity = 1442;
		/// Circular storage accessed in reverse time order by ago().
		Sample history[capacity]{};
		unsigned next = 0; ///< Next insertion slot.
		unsigned size = 0; ///< Number of valid snapshots.
		float hour = NAN; ///< Starts in the last hour, or NaN before a full hour.
		float day = NAN; ///< Starts in the last day, or NaN before a full day.
		float minutes = NAN; ///< Mean minutes per start over the last day, or NaN without starts.

		/**
		 * @brief Look up a snapshot relative to the newest one.
		 * @param n Zero-based age in stored samples.
		 * @pre @p n is less than the current window size.
		 * @return A reference into the ring, valid until its slot is overwritten.
		 */
		const Sample& ago(unsigned n) const
		{
			return history[(next + capacity - 1 - n) % capacity];
		}

		/**
		 * @brief Store at most one sample per minute and refresh the rolling statistics.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @param starts Cumulative burner starts.
		 * @param hours Cumulative burner runtime in hours.
		 * @note Counter decreases or gaps over 150 seconds restart the window.
		 */
		void add(uint32_t now, uint32_t starts, float hours)
		{
			if (size && (now - ago(0).at > 150000 || starts < ago(0).starts || hours < ago(0).hours))
				size = 0;
			if (size && now - ago(0).at < 60000)
				return;

			history[next] = {now, starts, hours};
			next = (next + 1) % capacity;

			if (size < capacity)
				++size;

			hour = day = minutes = NAN;

			for (unsigned i = 1; i < size; ++i)
			{
				auto& past = ago(i);

				if (now - past.at >= 3600000 && std::isnan(hour))
					hour = starts - past.starts;
				if (now - past.at >= 86400000)
				{
					day = starts - past.starts;
					if (day > 0)
						minutes = 60.f * (hours - past.hours) / day;
					break;
				}
			}
		}
	};

	/// Compare delivered heat and gas energy over the same observation period.
	struct Efficiency
	{
		bool seen = false; ///< Whether a gas sample has arrived.
		bool measuring = false; ///< Whether a gas increment established the baseline.
		unsigned previous = 0; ///< Most recent gas reading in kWh.
		unsigned base = 0; ///< Gas reading at the baseline in kWh.
		/// Cumulative heat at the baseline in kWh.
		double initial = 0;
		/// Time of the last sample in milliseconds.
		uint32_t last = 0;

		/**
		 * @brief Start measuring at the first gas increment after startup, a reset or a long gap.
		 * @param now Monotonic time in milliseconds, modulo 2^32.
		 * @param gas Daily gas energy in whole kWh.
		 * @param heat Cumulative delivered heat in kWh.
		 * @return Estimated efficiency in percent, or NaN until another 5 kWh of gas accrue.
		 */
		float sample(uint32_t now, unsigned gas, double heat)
		{
			if (!seen || gas < previous || now - last > 150000)
			{
				measuring = false;
			}
			else if (!measuring && gas > previous)
			{
				base = gas;
				initial = heat;
				measuring = true;
			}

			last = now;
			previous = gas;
			seen = true;

			return measuring && gas - base >= 5 ? float(100 * (heat - initial) / (gas - base)) : NAN;
		}
	};
} // namespace vitodens
