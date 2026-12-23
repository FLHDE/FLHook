#pragma once

#include <FLHook.hpp>
#include <plugin.h>

namespace Plugins::Mark
{
	//! The marks and settings of a player
	struct Marks
	{
		//! Marked objects in the system of the player
		std::vector<uint> objects;
		//! Objects in other systems, which get marked when the player comes there
		std::vector<uint> objectsElsewhere;

		bool ignoreGroupMarks = false;
	};

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returncode = ReturnCode::Default;

		std::array<Marks, MaxClientId + 1> marks;
	};
} // namespace Plugins::Mark
