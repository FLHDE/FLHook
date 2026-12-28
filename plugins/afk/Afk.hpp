#pragma once

#include <FLHook.hpp>

namespace Plugins::Afk
{
	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;

		std::vector<uint> awayClients;
	};
} // namespace Plugins::Afk
