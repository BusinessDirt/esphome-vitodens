/**
 * @file
 * @brief Shared controller storage for the ESPHome entities and polling loop.
 */
#include "vitodens.h"

namespace vitodens
{
	/// @details The function-local instance keeps protocol state across polling intervals.
	Reader& controller()
	{
		static Reader instance;
		return instance;
	}
} // namespace vitodens
