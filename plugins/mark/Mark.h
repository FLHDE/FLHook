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

		//! Whether the player has turned on /automark
		bool autoMark = false;
		float autoMarkRadius = 0.0f;
		std::vector<uint> autoMarked;
		std::vector<uint> autoMarkOutOfRange;

		bool ignoreGroupMarks = false;
	};

	// Reflectable config
	struct Config final : Reflectable
	{
		std::string File() override { return "config/mark.json"; }

		//! Radius within which all targets get marked, if autoMark is enabled.
		float AutoMarkRadiusInM = 2000;
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;

		// Other fields
		ReturnCode returncode = ReturnCode::Default;

		std::array<Marks, MaxClientId + 1> marks;
	};
} // namespace Plugins::Mark
