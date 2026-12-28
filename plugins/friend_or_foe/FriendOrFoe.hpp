#pragma once

#include <FLHook.hpp>

namespace Plugins::FriendOrFoe
{
	/** @brief How a player sees another one. The game uses the same numbers. */
	enum class Attitude
	{
		Hostile = -1,
		Neutral = 0,
		Friendly = 1,
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/friend_or_foe.json"; }

		bool hostileWhenAttacked = true;
		SETTING(hostileWhenAttacked, "Players become hostile to whoever shoots at them or at somebody in their group. This doesn't apply to friends.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::FriendOrFoe
