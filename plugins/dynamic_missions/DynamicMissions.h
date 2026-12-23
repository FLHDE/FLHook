#pragma once

#include <FLHook.hpp>
#include <plugin.h>

namespace Plugins::DynamicMissions
{
	//! The missions of the story, under the names that content.dll has for them.
	enum class StoryMission
	{
		Mission_01a,
		Mission_01b,
		Mission_02,
		Mission_03,
		Mission_04,
		Mission_05,
		Mission_06,
		Mission_07,
		Mission_08,
		Mission_09,
		Mission_10,
		Mission_11,
		Mission_12,
		Mission_13
	};

	enum class MissionEvent
	{
		Accepted = 1,
		Completed = 3
	};

	//! A mission tells this object how it is going. content.dll calls the first virtual function, so there must not be another one before it.
	class MissionListener
	{
	  public:
		virtual void OnMissionEvent(MissionEvent event, int mission, uint controllerId);
	};

	//! What content.dll needs to create a mission of the story.
	struct StoryParams : pub::Controller::CreateParms
	{
		MissionListener* listener;
	};

	//! The start of a mission in content.dll.
	struct Mission
	{
		void* vtable;
		uint controllerId;
	};

	//! The action Act_DebugMsg in content.dll.
	struct DebugMessageAction
	{
		void* vtable;
		Mission* mission;
		uint name;
		uint textLength;
		char text[128];
	};

	struct Config final : Reflectable
	{
		std::string File() override { return "config/dynamic_missions.json"; }

		//! If true, the console and the player see which triggers of the mission are activated.
		bool showTriggers = false;
	};

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		std::unique_ptr<Config> config = nullptr;

		//! The controller of the mission that is running, or 0. The other fields are about that mission.
		uint controllerId = 0;
		uint client = 0;
		std::wstring characterName;
		StoryMission mission {};
		std::map<uint, std::string> triggerNames;
	};
} // namespace Plugins::DynamicMissions
