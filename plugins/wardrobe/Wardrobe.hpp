#pragma once
#include <FLHook.hpp>

namespace Plugins::Wardrobe
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/wardrobe.json"; }

		std::map<std::string, std::string> heads = {{"edo", "ku_edo_head"}, {"trent", "benchmark_male_head"}};
		SETTING(heads, "The heads that players can choose. They type the name in the chat, so it can't have spaces.", Pick(GameList::None, GameList::BodyParts),
		    Columns("Name", "Head"));

		std::map<std::string, std::string> bodies = {{"edo", "ku_edo_body"}, {"journeyman", "pl_male1_journeyman_body"}};
		SETTING(bodies, "The bodies that players can choose, in the same way.", Pick(GameList::None, GameList::BodyParts), Columns("Name", "Body"));
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		Config config;

		// The changes of players who have not left the server yet
		OfflineChanges offlineChanges;
	};
} // namespace Plugins::Wardrobe
