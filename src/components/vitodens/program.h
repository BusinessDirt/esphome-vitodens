/**
 * @file
 * @brief Encoding and transaction state for weekly schedules and diagnostic reads.
 */
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace vitodens
{
	/// Represent up to four time windows as eight controller bytes.
	struct DayPlan
	{
		/// Alternating start and end times. Unused trailing pairs contain 0xFF twice.
		uint8_t bytes[8]{};

		/**
		 * @brief Decode five hour bits and three ten-minute bits.
		 * @param b Encoded time of day.
		 * @return Minutes since midnight (0–1440), or -1 for invalid or unused bytes.
		 */
		static int minute(uint8_t b)
		{
			if (b > 192 || (b & 7) > 5)
				return -1;
			return 60 * (b >> 3) + 10 * (b & 7);
		}

		/// @return Whether all windows are ordered, non-overlapping and followed only by unused pairs.
		bool valid() const
		{
			int end = 0;
			bool empty = false;
			for (unsigned i = 0; i < 8; i += 2)
			{
				if (bytes[i] == 255 && bytes[i + 1] == 255)
				{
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

		/**
		 * @brief Replace the schedule with a nonempty draft on the ten-minute grid.
		 * @param s Null-terminated list such as @c 06:00-09:00,16:30-22:00 without spaces.
		 * @return True for one to four valid windows. Discard the modified bytes on failure.
		 */
		bool parse(const char* s)
		{
			memset(bytes, 255, 8);
			const auto len = strlen(s);
			if (!len || len > 47 || (len + 1) % 12)
				return false;
			for (unsigned i = 0; i < len; i += 6)
			{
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

		/**
		 * @brief Format the windows as a comma-separated draft, or two hyphens for an empty day.
		 * @param[out] out Writable character buffer.
		 * @param size Capacity including the terminator. Use 48 bytes for four windows.
		 * @pre The schedule is valid and the buffer has at least one byte.
		 */
		void format(char* out, size_t size) const
		{
			size_t used = 0;
			out[0] = 0;
			for (unsigned i = 0; i < 8 && bytes[i] != 255 && used < size; i++)
			{
				const int m = minute(bytes[i]);
				used += snprintf(out + used, size - used, "%s%02d:%02d",
								 i == 0	 ? ""
								 : i % 2 ? "-"
										 : ",",
								 m / 60, m % 60);
			}
			if (!used)
				snprintf(out, size, "--");
		}
	};

	/// Track one auxiliary transfer and retain a day snapshot for comparison before writing.
	struct Extra
	{
		/// Transaction stages for diagnostic reads and compare, write and verify operations.
		enum class Task
		{
			idle, ///< No block operation pending.
			read, ///< Read a schedule or diagnostic record.
			compare, ///< Compare a fresh reading with the saved snapshot.
			send, ///< Ready to transmit the validated change.
			sent, ///< Write transmitted, awaiting acknowledgement.
			verify ///< Read the register again after acknowledgement.
		};
		/// Current auxiliary operation.
		Task task = Task::idle;
		uint16_t address = 0; ///< Active register address.
		uint16_t snapshot = 0; ///< Address of the last valid schedule snapshot, or zero if absent.
		/// Expected payload size in bytes.
		uint8_t length = 0;
		uint32_t started = 0; ///< Operation start time in milliseconds.
		uint32_t captured = 0; ///< Snapshot time in milliseconds.
		DayPlan before{}; ///< Last valid schedule read from the controller.
		DayPlan desired{}; ///< Proposed replacement schedule.

		/// @return Whether an auxiliary transfer is pending or active.
		bool busy() const
		{
			return task != Task::idle;
		}

		/// @return Whether a schedule update is in progress, including comparison and verification.
		bool writing() const
		{
			return busy() && task != Task::read;
		}

		/// @return Whether the write was sent and must still be verified.
		bool committed() const
		{
			return task == Task::sent || task == Task::verify;
		}

		/**
		 * @brief Locate a daily schedule block.
		 * @param group Circuit index (0 heating, 1 hot water, 2 circulation).
		 * @param day Weekday index from Monday (0) through Sunday (6).
		 * @return The eight-byte block address or zero for an invalid selection.
		 */
		static uint16_t timer(unsigned group, unsigned day)
		{
			return group < 3 && day < 7 ? 0x2000 + group * 256 + day * 8 : 0;
		}
	};
} // namespace vitodens
