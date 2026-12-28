#pragma once

#include <FLHook.hpp>

namespace Plugins::Mark
{
	/** @brief The marks and settings of a player. */
	struct Marks
	{
		// Marked objects in the system of the player
		std::vector<uint> objects;
		// Objects in other systems, which get marked when the player comes there
		std::vector<uint> objectsElsewhere;

		bool ignoreGroupMarks = false;
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;

		std::array<Marks, MAX_CLIENT_ID + 1> marks;
		std::set<uint> cloaked; // marked ships that nobody can see now
	};
} // namespace Plugins::Mark
