#pragma once

#include <FLHook.hpp>

namespace Plugins::AntiJumpDisconnect
{
	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;

		/** @brief What is known about a player. */
		struct WarpInfo
		{
			bool isInWarpGate;
		};

		std::map<uint, WarpInfo> info;
	};
} // namespace Plugins::AntiJumpDisconnect
