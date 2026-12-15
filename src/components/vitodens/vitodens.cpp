#include "vitodens.h"

namespace vitodens
{
	Reader& controller()
	{
		static Reader instance;
		return instance;
	}
} // namespace vitodens
